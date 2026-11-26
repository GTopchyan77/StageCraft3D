// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Environment/StageEnvironmentTypes.h"
#include "GameplayTagContainer.h"
#include "History/StageItemSnapshot.h"
#include "Show/ShowControlTypes.h"
#include "Sketch/StageSketchTypes.h"
#include "StageSceneTypes.generated.h"

/** Outcome of a scene file operation (Docs/ADR/0004-selection-scenes-and-rendering.md §4). */
UENUM(BlueprintType)
enum class EStageSceneResult : uint8
{
	Success,
	/** Empty, too long, or contains characters that are not allowed in a file name. */
	InvalidName,
	NotFound,
	/** The file is not a scene this build can read (bad JSON or missing fields). It is left untouched on disk. */
	Corrupt,
	/** The file was written by an incompatible version. It is left untouched on disk. */
	VersionMismatch,
	WriteFailed,
	/** Another save or load is still running; scene operations run one at a time. */
	Busy,
	/** The item Library has not finished loading, so the items in a scene cannot be checked yet. */
	CatalogNotReady,
	/** No stage session in this world (no session subsystem, spawn system or world). */
	Unavailable,
	/** Imported models or device-library fixture types are still being loaded, so the items made from them cannot be placed yet. */
	ImportsPending,
};

UENUM(BlueprintType)
enum class EStageSceneOperation : uint8
{
	Save,
	Load,
	Delete,
	/** A starter stage was opened as a new untitled stage (Docs/ADR/0024 §6). */
	OpenTemplate,
};

/** Reported once per finished scene operation, for the status bar and menus. */
USTRUCT(BlueprintType)
struct MODULARSCENEBUILDER_API FStageSceneOperationResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Scene")
	EStageSceneOperation Operation = EStageSceneOperation::Save;

	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Scene")
	EStageSceneResult Result = EStageSceneResult::Success;

	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Scene")
	FString SceneName;

	/** Items written (save) or placed (load). */
	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Scene")
	int32 ItemCount = 0;

	/** Load only: items in the file that were not placed (unknown catalog item, invalid data, refused by the rules). */
	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Scene")
	int32 SkippedCount = 0;

	/** Load: skipped items kept with the stage, so a save writes them back unchanged (unknown or refused, not damaged). Save: how many were written back. */
	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Scene")
	int32 KeptCount = 0;

	/** Load only: saved values that were invalid and were repaired (non-finite, out of range, unreadable). */
	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Scene")
	int32 RepairedCount = 0;

	/** User-facing summary, e.g. "Loaded My Show: 24 items (2 skipped: locked)". */
	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Scene")
	FText Message;

	bool IsSuccess() const { return Result == EStageSceneResult::Success; }
};

/** Who wrote a saved assistant line and how it read (format version 14): the user, or an answer, a change done or one refused. */
enum class EStageSceneChatRole : uint8
{
	User,
	Answer,
	Done,
	Refused,
};

/**
 * One line of the AI assistant's conversation as saved with the scene (format version 14; Docs/ADR/0016-ai-assistant.md §9). Text
 * to show again, nothing more: it is never run, and a line read from a file is display text, not something the assistant said
 * in this session. The scene keeps its own copy so the file format does not depend on the assistant's types.
 */
struct FStageSceneChatLine
{
	EStageSceneChatRole Role = EStageSceneChatRole::Answer;
	FString Text;
	/** A knowledge answer's OPEN PANEL / SHOW ME target and cited title (Docs/ADR/0030 §7); empty on other lines. */
	FGameplayTag Panel;
	FName Control;
	FString SourceTitle;
};

/**
 * A stage as written to and read from a scene file: every placed item with its catalog entry, transform, stable instance
 * id and per-instance settings (the SaveGame properties of FStageItemSnapshot), and the outdoor environment. Plain value type: safe to build on the game
 * thread and hand to a background task for writing, or to build on a background task while reading.
 */
struct FStageSceneDocument
{
	/** User-facing name; also the file name. */
	FString Name;

	/** The level the scene was built in (informational; loading into another level is allowed and logged). */
	FString LevelName;

	FDateTime SavedAtUtc;

	TArray<FStageItemSnapshot> Items;

	/** Sky, time of day, sun path and weather (format version 2). A version 1 file reads as the default environment. Sanitized. */
	FStageEnvironmentSettings Environment;

	/** The show's cue list (format version 3). Version 1 and 2 files read as no cues. Sanitized (StageCueRules). */
	TArray<FShowCue> Cues;

	/**
	 * The community marketplace listing this stage was acquired as (format version 4; Docs/ADR/0022-dcc-bridge.md §4). Set when a
	 * listing is imported and kept by every later save of the stage, Save As included, so a bought stage stays inside the app:
	 * scene export and publishing refuse it. Invalid (the default, and every older file) means the user's own stage.
	 */
	FGuid OriginListingId;

	bool IsFromMarketplace() const { return OriginListingId.IsValid(); }

	/**
	 * The programmer values per fixture ID (format version 6; Docs/ADR/0025-programmer-and-output-mix.md §7). Older files read as
	 * an empty programmer, and their fixtures take their saved output as their home look, so they look as they did.
	 */
	TArray<FShowCueFixtureState> Programmer;

	/** The effects running in the programmer (format version 9; Docs/ADR/0027 §4). Sanitized. Older files read as none. */
	TArray<FStageEffectEntry> ProgrammerEffects;

	/** Ids of cue or playback effects the programmer stops (format version 10; Docs/ADR/0027 §5). Sanitized. Older files read as none. */
	TArray<FGuid> ProgrammerEffectStops;

	/** The show fixture groups (format version 6). Sanitized (StageFixtureGroupRules). Older files read as no groups. */
	TArray<FStageFixtureGroup> Groups;

	/** The cue that was playing when the stage was saved (format version 6), so loading resumes the show there. Unset: none. */
	TOptional<float> ActiveCueNumber;

	/**
	 * The show palettes (format version 7; Docs/ADR/0028-palettes-and-references.md §6). Sanitized (StagePaletteRules). Older files
	 * read as the starter palettes, so every stage made before palettes existed has them.
	 */
	TArray<FStagePalette> Palettes;

	/** The playback faders' recorded content (format version 8; Docs/ADR/0026 §6), StagePlaybackRules::Count of them. Older files: empty. */
	TArray<FStagePlayback> Playbacks;

	/**
	 * The Sketch to Stage drawing (format version 13; Docs/ADR/0015-sketch-to-stage.md §5): strokes, settings and chosen items.
	 * Sanitized (StageSketchMath). Older files, and files without one, read as an empty sketch with the default settings.
	 */
	FStageSketchSceneState Sketch;

	/**
	 * The AI assistant's conversation (format version 14; Docs/ADR/0016-ai-assistant.md §9), oldest first, at most
	 * FStageSceneStore::MaxChatLines. Sanitized. Older files, files without one, and marketplace packages (never published,
	 * never read from one) have none.
	 */
	TArray<FStageSceneChatLine> Conversation;
};
