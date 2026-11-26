// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Interaction/StageTransformRules.h"
#include "Scene/StageSceneTypes.h"

/** What Parse had to fix or drop while reading a scene file. */
struct FStageSceneParseReport
{
	/** Items dropped because their data was invalid (bad id, path, transform or state). */
	int32 InvalidItems = 0;

	/** Items whose instance id repeated an earlier one in the file; they were given a fresh id. */
	int32 RepairedIds = 0;

	/** Cues, fixtures in cues and cue attributes dropped because they were invalid (format version 3). Logged; the rest loads. */
	int32 InvalidCueEntries = 0;

	/** Programmer entries, groups, palettes, palette references and an active cue dropped because they were invalid (format versions 6, 7). Logged; the rest loads. */
	int32 InvalidShowEntries = 0;

	/** Sketch strokes, settings and chosen items dropped because they were unreadable (format version 13). Logged; the rest loads. */
	int32 InvalidSketchEntries = 0;

	/** Assistant conversation lines dropped because they were unreadable, or beyond MaxChatLines (format version 14). Logged; the rest loads. */
	int32 InvalidChatEntries = 0;
};

/**
 * Reads, writes, validates and versions stage scene files (Docs/ADR/0004-selection-scenes-and-rendering.md §4).
 *
 * Files: <Directory>/<Name>.json, one per scene, written only by an explicit Save. JSON so a scene is readable, diffable
 * and repairable by hand; each item's per-instance settings are its SaveGame properties as tagged (name-keyed) property
 * data in base64, the same bytes undo snapshots hold.
 *
 * A scene file is untrusted input. Parse rejects a file that is not a scene or has an unknown version, caps the item count
 * and per-item state size, and drops items with invalid ids, paths or transforms (non-finite, out of range, degenerate
 * rotation); scale is clamped like every other scale write. Whether an item's catalog entry exists and may be placed is
 * decided later, when the scene is applied, by the catalog and the placement rules. A file that fails to parse is never
 * renamed or deleted: it is the user's data.
 *
 * Pure logic plus file I/O: no world, no UObjects. Every function is safe on any thread, because the store holds only an
 * immutable directory path; saving and loading run on background tasks.
 */
class FStageSceneStore
{
public:
	/**
	 * The version Save writes. Bump it whenever the format changes, and teach Parse to migrate the older versions it still
	 * reads (Docs/ADR/0010-edit-rules-autosave-scene-v2.md §4):
	 *  - 1: items only.
	 *  - 2: adds "environment" (sky, time of day, sun path, weather). A version 1 file loads with the default environment.
	 *  - 3: adds "cues" (Docs/ADR/0011-cue-list-and-patch-sheet-export.md §2.5). Version 1 and 2 files load with no cues.
	 *  - 4: adds "originListingId" when the stage came from the community marketplace (Docs/ADR/0022-dcc-bridge.md §4). Older
	 *    files load as the user's own stage. A present but unreadable id makes the file Corrupt: never read as "own".
	 *  - 5: "environment" names its "lighting" source (Level, OutdoorSky, Studio) instead of "skyEnabled", and adds the camera
	 *    "look" (Docs/ADR/0024 §4). Older files read "skyEnabled" as OutdoorSky or Level, with the default look.
	 *  - 6: adds the "programmer", fixture "groups" and the "activeCue" (Docs/ADR/0025 §7); a fixture state holds its home
	 *    look. Older files load with an empty programmer, no groups and no cue playing.
	 *  - 7: adds "palettes" and, on cue and programmer fixtures, "palettes" references (Docs/ADR/0028 §6). Older files load
	 *    with the starter palettes and no references.
	 *  - 8: cues carry their timing ("delay", "out", "times", "trigger", "wait", "curve") and "block" (Docs/ADR/0026 §5). Older
	 *    cues were full snapshots and load as blocked cues. Adds "playbacks" (each used playback's index, name and cues); older
	 *    files have empty playbacks.
	 *  - 9: adds "programmerEffects", the effects running in the programmer (Docs/ADR/0027 §4). Older files load with none.
	 *  - 10: cues (main list and playbacks) may hold "effects" and "effectStops"; adds "programmerEffectStops" (Docs/ADR/0027 §5).
	 *    Older files load with no cue effects and no stops.
	 *  - 11: an effect that follows the music holds "audio" {mode, band, amount, modulates, beatsPerCycle, response} (Docs/ADR/0029 §4),
	 *    written only when its mode is not Off. Older files, and effects without it, load with audio Off.
	 *  - 12: an item of a device-library fixture type (path under StageFixtureLibrary::PackageRoot) holds "fixtureType" {id,
	 *    manufacturer, name, mode} (Docs/ADR/0033 §7.1), so a PC without that type can name the GDTF file to import. Older files
	 *    have no such items and load unchanged; an unreadable reference is dropped and the item still loads.
	 *  - 13: adds "sketch" {settings, items, strokes}, the Sketch to Stage drawing (Docs/ADR/0015 §5), written only when the sketch is
	 *    not empty. Older files, and files without it, load with an empty sketch and the default settings, replacing the one drawn.
	 *  - 14: adds "conversation" [{role, text, panel?, control?, source?}], the AI assistant's lines (Docs/ADR/0016 §9), written
	 *    only when there are any. Older files load with no conversation, replacing the one in the panel.
	 */
	static constexpr int32 FormatVersion = 14;
	/** The assistant keeps as many lines (UStageAICommandSubsystem::MaxMessages); a longer saved conversation keeps its newest. */
	static constexpr int32 MaxChatLines = 200;
	/** Longer than any line the assistant writes; a longer saved line is cut there. */
	static constexpr int32 MaxChatTextLength = 8000;
	static constexpr int32 MaxGroups = StageFixtureGroupRules::MaxGroups;
	/** The oldest version Parse still migrates. Older or newer files are refused as VersionMismatch and left untouched. */
	static constexpr int32 MinReadableVersion = 1;
	static constexpr int32 MaxItems = 10000;
	static constexpr int32 MaxStateBytes = 64 * 1024;
	static constexpr int32 MaxLabelLength = 256;
	static constexpr int32 MaxCues = 2000;
	static constexpr int32 MaxFixturesPerCue = 4096;
	/** A 64-cell RGBWA fixture with dimmers has 384 cell values plus its own (ADR 0033 G4). */
	static constexpr int32 MaxAttributesPerFixture = 512;
	/** The same limit every transform write uses (StageTransformRules::MaxCoordinate). */
	static constexpr double MaxCoordinate = StageTransformRules::MaxCoordinate;

	explicit FStageSceneStore(FString InDirectory);

	/** Saved/StageCraft/Scenes: the user's scenes (File menu), and where marketplace imports land (ADR 0021 §4). */
	static FString GetDefaultDirectory();

	/** The same rules as workspace layout names: 1-64 letters, digits, space, '-', '_', '(' and ')'; no reserved device names. */
	static bool IsValidSceneName(const FString& Name);

	/** Names of the saved scenes, sorted case-insensitively. Files with names a save would never write are ignored. */
	TArray<FString> ListScenes() const;

	bool SceneExists(const FString& Name) const;

	FString GetScenePath(const FString& Name) const;

	const FString& GetDirectory() const { return Directory; }

	/** Writes Document under Document.Name atomically (temporary file, then move), replacing a scene of the same name. */
	EStageSceneResult Save(const FStageSceneDocument& Document) const;

	/** Reads and validates the scene Name. OutDocument.Name is Name (the file name is authoritative). */
	EStageSceneResult Load(const FString& Name, FStageSceneDocument& OutDocument, FStageSceneParseReport& OutReport) const;

	EStageSceneResult Delete(const FString& Name) const;

	/**
	 * Copies the scene Name to <Name>.json.bak (replacing an older backup), before a save would drop entries the file still
	 * has (damaged items that could not be loaded; Docs/ADR/0013-preferences-key-bindings-and-audit-fixes.md §3.1). False if
	 * there is no such scene or the copy failed. ListScenes never lists backups.
	 */
	bool BackupScene(const FString& Name) const;

	/**
	 * Appends Unplaced (items a load could not place) to Document's items, so the file keeps them. An item whose instance id
	 * is already in Document is not added again: what is on the stage wins.
	 */
	static void AppendUnplacedItems(FStageSceneDocument& Document, TConstArrayView<FStageItemSnapshot> Unplaced);

	static FString Serialize(const FStageSceneDocument& Document);
	static EStageSceneResult Parse(const FString& Contents, FStageSceneDocument& OutDocument, FStageSceneParseReport& OutReport);

private:
	FString Directory;
};
