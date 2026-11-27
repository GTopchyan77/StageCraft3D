// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "StageSketchTypes.generated.h"

/** How a stroke was drawn in the Sketch window (Docs/ADR/0015-sketch-to-stage.md §2.3). */
UENUM(BlueprintType)
enum class EStageSketchStrokeKind : uint8
{
	/** Drawn by dragging: closed when it ends near its start (a stage shape), otherwise a curved truss line. */
	Freehand,
	/** A polygon clicked corner by corner: a stage deck. Always closed. */
	Shape,
	/** A polyline clicked point by point: a truss path; closed when finished on its first point. */
	Truss,
	/** One clicked point: a fixture. */
	Fixture,
};

/** What a stroke becomes in 3D. */
UENUM(BlueprintType)
enum class EStageSketchElement : uint8
{
	Deck,
	Truss,
	Fixture,
	Count	UMETA(Hidden),
};

/** The Sketch window's tools: one active at a time. Erase removes the stroke under a click. */
UENUM(BlueprintType)
enum class EStageSketchTool : uint8
{
	Freehand,
	Shape,
	Truss,
	Fixture,
	Erase,
};

/** Who reads an imported photo or scan (Docs/ADR/0017-multilingual-voice-and-photo-import.md §2.6-2.7). */
UENUM(BlueprintType)
enum class EStageSketchReader : uint8
{
	/** The edge pipeline on this computer (StageSketchImageTrace): offline and deterministic. */
	Local,
	/** Claude reading the image (StageSketchVision), with the local reading as the fallback. */
	Claude,
};

/** Whether a photo import traces an image that looks like a photograph rather than a drawing (STATE.md #86). */
UENUM(BlueprintType)
enum class EStageSketchPhotoCheck : uint8
{
	/** Refuse it on this computer, with a pointer to Claude, the Vision Inspector and the colour look (the default). */
	Refuse,
	/** Trace it anyway: the user decided after a refusal (TRACE ANYWAY), e.g. a plan on textured or graph paper. */
	TraceAnyway,
};

/** What a photo import is doing. */
UENUM(BlueprintType)
enum class EStageSketchImportState : uint8
{
	Idle,
	/** The file is being decoded and traced on a worker thread. */
	Reading,
	/** Waiting for the online reading. */
	ReadingOnline,
};

/** Where a generated fixture stands. */
enum class EStageSketchFixtureMount : uint8
{
	Floor,
	/** On top of a generated deck. */
	Deck,
	/** Hung from a generated truss, upside down. */
	Truss,
};

/**
 * One stroke of the sketch, in world plan coordinates: X and Y in cm (the viewport's Top projection: screen up is +X, screen
 * right is +Y). Bounded and sanitized by StageSketchMath::SanitizeStroke when added to the sketch.
 */
USTRUCT(BlueprintType)
struct MODULARSCENEBUILDER_API FStageSketchStroke
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Sketch")
	EStageSketchStrokeKind Kind = EStageSketchStrokeKind::Freehand;

	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Sketch")
	TArray<FVector2D> Points;

	/** The last point connects back to the first (shapes, closed freehand strokes, truss loops). The first point is not repeated. */
	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Sketch")
	bool bClosed = false;

	/** Deck top above the floor in cm, for strokes that become decks: the panel's deck height when the stroke was drawn. */
	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Sketch", meta = (Units = "cm"))
	float DeckHeight = 60.f;

	EStageSketchElement GetElement() const;
};

/** The Sketch window's settings: the height of new shapes, the truss height and the grid. Sanitized by the subsystem. */
USTRUCT(BlueprintType)
struct MODULARSCENEBUILDER_API FStageSketchSettings
{
	GENERATED_BODY()

	/** Height given to new stage shapes, in cm. */
	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Sketch", meta = (Units = "cm"))
	float DeckHeight = 60.f;

	/** Height of the bottom of generated truss, in cm. Fixtures hang from it. */
	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Sketch", meta = (Units = "cm"))
	float TrussHeight = 600.f;

	/** Grid step in cm: canvas grid, and the snap of deck corners and fixtures. */
	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Sketch", meta = (Units = "cm"))
	float GridStep = 50.f;

	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Sketch")
	bool bSnapToGrid = true;

	/** Freehand stabiliser, 0 (raw) to MaxSmoothing: how far each sample trails the cursor. */
	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Sketch")
	float Smoothing = 0.5f;

	/** Real width, in cm, of the next photo or scan imported into the sketch (Docs/ADR/0017 §2.6): it sets the drawing's scale. */
	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Sketch", meta = (Units = "cm"))
	float PhotoWidth = 2000.f;

	bool operator==(const FStageSketchSettings& Other) const
	{
		return DeckHeight == Other.DeckHeight && TrussHeight == Other.TrussHeight && GridStep == Other.GridStep
			&& bSnapToGrid == Other.bSnapToGrid && Smoothing == Other.Smoothing && PhotoWidth == Other.PhotoWidth;
	}
};

/**
 * The sketch as a scene file keeps it (format version 13; Docs/ADR/0015-sketch-to-stage.md §5): the strokes, the settings and the
 * catalog item chosen for each element. Plain values only, so it can be read on a background task. The reference photo is not part
 * of it (a transient texture made from a file the scene does not own).
 */
struct FStageSketchSceneState
{
	TArray<FStageSketchStroke> Strokes;
	FStageSketchSettings Settings;
	/** One entry per EStageSketchElement; an empty path means "the first candidate" (nothing chosen). */
	TArray<FSoftObjectPath> Items;

	/** Nothing drawn, default settings and no item chosen: what a stage without a sketch has, and what older files read as. */
	bool IsEmpty() const
	{
		return Strokes.IsEmpty() && Settings == FStageSketchSettings() && !Items.ContainsByPredicate([](const FSoftObjectPath& Path) { return !Path.IsNull(); });
	}
};

/** One deck to build: a sanitized outline around its origin, which stands on the floor. */
struct FStageSketchDeckPlan
{
	int32 StrokeIndex = INDEX_NONE;
	FTransform Transform = FTransform::Identity;
	TArray<FVector2D> LocalOutline;
	double Height = 0.0;
	double Area = 0.0;
	int32 Panels = 0;
};

/** One truss path to build, already laid out by StageSpanMath as the span actor will normalise it. */
struct FStageSketchTrussPlan
{
	int32 StrokeIndex = INDEX_NONE;
	FTransform Transform = FTransform::Identity;
	TArray<FVector> LocalPoints;
	bool bClosed = false;
	int32 SegmentCount = 0;
};

struct FStageSketchFixturePlan
{
	int32 StrokeIndex = INDEX_NONE;
	FTransform Transform = FTransform::Identity;
	EStageSketchFixtureMount Mount = EStageSketchFixtureMount::Floor;
	/** A hung moving head's home pan and tilt in degrees (StageRigFocus::FocusHungFixture, STATE.md #127); unset: the fixture's own. */
	TOptional<FVector2D> HomePanTilt;
};

/** Any catalog item placed as it is at a transform (props, people, set pieces; STATE.md #76): the starter stages and scripts. */
struct FStageSketchItemPlan
{
	TWeakObjectPtr<class UBaseItemData> Item;
	FTransform Transform = FTransform::Identity;
	/** As FStageSketchFixturePlan::HomePanTilt, for a moving head in the list (Build from Photo); ignored for other items. */
	TOptional<FVector2D> HomePanTilt;
};

/** Stairs to build (the AI assistant's build_shape, Docs/ADR/0018 §5.2); the actor sanitizes the sizes against its item. */
struct FStageSketchStairsPlan
{
	FTransform Transform = FTransform::Identity;
	double Rise = 0.0;
	double Width = 0.0;
	bool bHandrails = true;
};

/** A curved truss to build (Docs/ADR/0018 §5.3): its origin is the arc's apex on the centre line. */
struct FStageSketchArcTrussPlan
{
	FTransform Transform = FTransform::Identity;
	double Radius = 0.0;
	double AngleDegrees = 0.0;
	/** Rental curved sections, as the actor will count them. */
	int32 Sections = 0;
};

/**
 * What a sketch will build (StageSketchGenerator::BuildPlan): plain values plus weak references to the catalog items, so a plan
 * kept while its items stream in never keeps an asset alive or points at a destroyed one.
 */
struct FStageSketchBuildPlan
{
	TWeakObjectPtr<class UStageDeckData> DeckItem;
	TWeakObjectPtr<class UStageSpanData> TrussItem;
	TWeakObjectPtr<class UBaseItemData> FixtureItem;
	TWeakObjectPtr<class UStageStairsData> StairsItem;
	TWeakObjectPtr<class UStageArcTrussData> ArcTrussItem;

	TArray<FStageSketchDeckPlan> Decks;
	TArray<FStageSketchTrussPlan> Trusses;
	TArray<FStageSketchFixturePlan> Fixtures;
	/** Not drawn in the Sketch window; planned by the AI assistant's build_shape. */
	TArray<FStageSketchStairsPlan> Stairs;
	TArray<FStageSketchArcTrussPlan> ArcTrusses;
	/** Not drawn in the Sketch window: other catalog items at their transforms, placed last. */
	TArray<FStageSketchItemPlan> Items;

	/** Strokes skipped or changed, user-facing, in stroke order. */
	TArray<FText> Warnings;

	int32 Num() const { return Decks.Num() + Trusses.Num() + Fixtures.Num() + Stairs.Num() + ArcTrusses.Num() + Items.Num(); }
	bool IsEmpty() const { return Num() == 0; }
	int32 GetPanelCount() const;
	int32 GetSegmentCount() const;
};

/** How a generation request ended, for the Sketch window. */
USTRUCT(BlueprintType)
struct MODULARSCENEBUILDER_API FStageSketchGenerateResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Sketch")
	bool bSucceeded = false;

	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Sketch")
	int32 DeckCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Sketch")
	int32 TrussCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Sketch")
	int32 FixtureCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Sketch")
	int32 StairsCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Sketch")
	int32 ArcTrussCount = 0;

	/** User-facing summary: what was built, or why nothing was. */
	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Sketch")
	FText Message;
};
