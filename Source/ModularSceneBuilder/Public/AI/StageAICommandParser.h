// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AI/StageAITypes.h"

/** A lighting fixture the assistant may add, described by plain names so matching needs no assets. */
struct FStageAIFixtureCandidate
{
	/** The catalog display name ("Spot 350"). */
	FString Name;

	/** The fixture type's display name ("Moving Head (Spot)"). */
	FString KindName;
};

/**
 * The assistant's local interpreter (Docs/ADR/0016-ai-assistant.md §2.1, §2.3): a fixed English grammar that turns a request into
 * one FStageAICommand. An Armenian prompt is first rewritten into its words (StageAIArmenian, Docs/ADR/0017 §2.2) and the command
 * then replies in Armenian. Pure and deterministic, works offline, and covered by the StageCraft.AI.Parser tests. Its output is still
 * validated by StageAICommandSchema::Validate before anything runs, like a command from the online model.
 */
namespace StageAICommandParser
{
	/** Most fixtures one command adds. */
	constexpr int32 MaxFixturesPerCommand = 24;

	/** Added fixtures: spacing along the row, gap from the items already placed, and the grid they snap to (cm). */
	constexpr double FixtureRowSpacing = 100.0;
	constexpr double FixtureRowGap = 200.0;
	constexpr double FixtureRowGrid = 50.0;

	/** Longest prompt read; the rest is ignored (the panel also caps what can be typed). */
	constexpr int32 MaxPromptLength = 500;

	/** Most items one delete, move or replace command changes. */
	constexpr int32 MaxEditTargets = 200;

	/** A move without a distance goes one metre; no move goes further than MaxMoveDistanceCm. */
	constexpr double DefaultMoveDistanceCm = 100.0;
	constexpr double MaxMoveDistanceCm = 5000.0;

	/** A SetFixture command sets at most this many controls. */
	constexpr int32 MaxFixtureSettings = 12;

	/** A PatchFixtures command names at most this many fixtures ("patch fixtures 1 to 96"). */
	constexpr int32 MaxPatchFixtures = 256;

	/** Strobe without a rate ("strobe the blinders") flashes this many times a second. */
	constexpr double DefaultStrobeHz = 10.0;

	/** Spin without a speed ("spin the gobo") turns this many times a minute. */
	constexpr double DefaultSpinRpm = 10.0;

	/**
	 * The linear colour a colour name stands for ("red", "deep blue", "warm white", "uv"), or unset. Saturated named colours are
	 * targets for colour mixing; the fixture reaches them as closely as its emitters or filters allow.
	 */
	MODULARSCENEBUILDER_API TOptional<FLinearColor> FindColorName(const FString& Name);

	/** The command Text asks for, or unset when the grammar does not understand it. */
	MODULARSCENEBUILDER_API TOptional<FStageAICommand> Parse(const FString& Text);

	/** Most clauses one prompt is split into (a plan holds at most StageAIToolCatalogue::MaxPlanSteps). */
	constexpr int32 MaxPlanClauses = 48;

	/**
	 * Several changes in one prompt ("add 4 pars and store cue 1", «ավելացրու 4 փար և պահիր կյու 1»; Docs/ADR/0030 §6), as the steps
	 * of one plan in order, each in the prompt's language. The prompt is split at "and", "then", commas, semicolons and full stops
	 * (Armenian և, ու, հետո, ապա, իսկ, ։), never inside quotes; a part that is not a change on its own joins its neighbour, and a
	 * fixture control without a target of its own joins the control before it ("set the spots to red and zoom wide" is one step). A
	 * later step that acts on fixtures without naming any continues on the fixtures of the step before it (EStageAITarget::Recent).
	 * Empty unless at least two changes that may share a plan (StageAIToolCatalogue plannable) were found; Parse reads the rest.
	 */
	MODULARSCENEBUILDER_API TArray<FStageAICommand> ParsePlan(const FString& Text);

	/** What a name or number found in a pool (palettes, groups, effects). */
	struct FStageAINameMatch
	{
		/** Index into the names, or INDEX_NONE. */
		int32 Index = INDEX_NONE;
		/** Several names matched (their indices); Index is then INDEX_NONE. */
		TArray<int32> Ambiguous;
	};

	/**
	 * The entry of Names that Query means: the whole name (any case), else the one name holding every word of Query (singular, number
	 * words as digits, "color" as "colour"), else a number as its 1-based place in Names ("palette 3"). bFirstOfSeveral takes the
	 * first of several word matches instead of reporting them ("chase" is the Dimmer Chase before the Beat Chase).
	 */
	MODULARSCENEBUILDER_API FStageAINameMatch ResolveName(TConstArrayView<FString> Names, const FString& Query, bool bFirstOfSeveral = false);

	/**
	 * The candidate Query names: the one whose name or fixture type shares the most words with it (plurals and generic words such as
	 * "lights" and "fixtures" ignored). A query of only generic words picks the first candidate. INDEX_NONE when none match.
	 */
	MODULARSCENEBUILDER_API int32 MatchFixture(TConstArrayView<FStageAIFixtureCandidate> Candidates, const FString& Query);

	/** Query has no words, or only generic fixture words ("lights", "fixtures"): it names "a light", not a particular item. */
	MODULARSCENEBUILDER_API bool IsGenericFixtureQuery(const FString& Query);

	/**
	 * A placed item's catalog name answers Query (a Named target, CountMatching): every word of Query, singular and lowercase, is a
	 * word of Name, except generic fixture words, which match any item with bIsFixture ("the lights" names every fixture). False
	 * for an empty query.
	 */
	MODULARSCENEBUILDER_API bool MatchesItemName(const FString& Name, const FString& Query, bool bIsFixture = false);

	/** How a prompt answers a pending purchase offer (Docs/ADR/0021 §13.3). */
	enum class EStageAIConfirmation : uint8
	{
		/** Not an answer: the offer is dropped and the prompt read as a new request. */
		None,
		Yes,
		No,
	};

	/**
	 * Reads a short yes or no ("yes", "buy it", "ok", "no", "cancel", «այո», «ոչ») in English or Armenian. A longer request, or one
	 * with words beyond a confirmation, is None. Any refusal word makes it No. Local only: the online model never decides this.
	 */
	MODULARSCENEBUILDER_API EStageAIConfirmation ParseConfirmation(const FString& Text);

	/** What a listing reference found in the current results. */
	struct FStageAIListingMatch
	{
		/** Index into the results, or INDEX_NONE. */
		int32 Index = INDEX_NONE;
		/** A title matched several listings (their indices); Index is then INDEX_NONE. */
		TArray<int32> Ambiguous;
	};

	/**
	 * The listing Ref names in Listings: by number (1-based), by title (every word of Ref.Title is a word of the title, or the whole
	 * title equals it), or the last one talked about (LastListing). A reference to the last listing when there is none, but only one
	 * result, means that result.
	 */
	MODULARSCENEBUILDER_API FStageAIListingMatch ResolveListing(TConstArrayView<FStageAISceneView::FListing> Listings, const FStageAIListingRef& Ref, const FGuid& LastListing);

	/**
	 * Plan positions (X, Y in cm) for Count added fixtures: a row along Y, FixtureRowSpacing apart and centred on Y = 0, at X = 0
	 * on an empty stage or FixtureRowGap beyond (towards -X) the lowest X of the items already placed, snapped to FixtureRowGrid.
	 * Count is clamped to 1..MaxFixturesPerCommand.
	 */
	MODULARSCENEBUILDER_API TArray<FVector2D> LayoutFixtureRow(int32 Count, TOptional<double> LowestPlacedX);

	/** Fixtures hung by the assistant: spots every TrussSlotSpacing cm along a run, none within TrussClearance cm of a fixture there. */
	constexpr double TrussSlotSpacing = 50.0;
	constexpr double TrussClearance = 60.0;

	/** A fixture this far (cm) above or below a run's chord is not on that run, so it does not take its spots. */
	constexpr double TrussClearanceHeight = 150.0;

	/**
	 * The spots on a truss run where a fixture can hang (Docs/ADR/0016 §8): every TrussSlotSpacing cm along Run's bottom chord (a
	 * world polyline in cm; Closed joins the last point to the first), from its start, leaving out those within TrussClearance cm
	 * (horizontally, and TrussClearanceHeight vertically) of an Occupied fixture. In order along the run. Empty for a run of
	 * fewer than two points.
	 */
	MODULARSCENEBUILDER_API TArray<FVector> FindFreeTrussSpots(TConstArrayView<FVector> Run, bool bClosed, TConstArrayView<FVector> Occupied);

	/**
	 * Count of the Free spots spread evenly over them (the centre of each of Count equal shares, in order). Empty when Count is
	 * less than 1 or more than Free holds.
	 */
	MODULARSCENEBUILDER_API TArray<FVector> SpreadOverSpots(TConstArrayView<FVector> Free, int32 Count);

	/** How far above the stage deck hung fixed fixtures are focused (cm): a performer's face, where a rigger aims front and back light. */
	constexpr double FocusHeight = 150.0;

	/**
	 * Where a fixed fixture (one without pan / tilt) hung at Spot is focused (Docs/ADR/0016 §8): the performance Area's centre in
	 * depth (X), Spot's own Y kept within the Area's width (so a row of them covers the width instead of meeting in one hot spot),
	 * FocusHeight above the Area's top (Max.Z). Area is the stage decks' world box. Unset when Area is not valid or Spot is not
	 * above the focus, where there is nothing to aim down at.
	 */
	MODULARSCENEBUILDER_API TOptional<FVector> FindFocusPoint(const FVector& Spot, const FBox& Area);

	/**
	 * The rotation of a fixture hung at Spot whose beam (the fixture's local +Z) points at Target, tilted from the plain hung
	 * rotation (roll 180) so its local X stays in the vertical plane through world X. The plain hung rotation when Target is not
	 * below Spot.
	 */
	MODULARSCENEBUILDER_API FRotator AimHungFixture(const FVector& Spot, const FVector& Target);
}

/** The assistant's words (Docs/ADR/0016-ai-assistant.md §2.3): help, answers to questions and explanations. Pure. */
namespace StageAIAnswers
{
	/** What the assistant can do, with examples, in Language. */
	MODULARSCENEBUILDER_API FText DescribeHelp(EStageAILanguage Language = EStageAILanguage::English);

	/** The reply to a prompt the grammar did not understand, in the prompt's language. */
	MODULARSCENEBUILDER_API FText DescribeNotUnderstood(const FString& Prompt);

	/** Why an Unsupported command is not run and where to find it instead, in Language. */
	MODULARSCENEBUILDER_API FText DescribeUnsupported(const FString& Operation, EStageAILanguage Language = EStageAILanguage::English);

	/** The answer to a question command (FStageAICommand::IsQuestion) about Scene, in the command's Language. */
	MODULARSCENEBUILDER_API FText AnswerQuestion(const FStageAICommand& Command, const FStageAISceneView& Scene);

	/** "14:30" for 14.5 hours. */
	MODULARSCENEBUILDER_API FString FormatHour(float Hour);

	/** The weather preset's lowercase name ("rain") in Language. */
	MODULARSCENEBUILDER_API FText DescribeWeather(EStageWeatherPreset Preset, EStageAILanguage Language = EStageAILanguage::English);

	// The community marketplace (Docs/ADR/0021 §13), in StageAIMarketplaceAnswers.cpp.

	/** Most results a search answer lists; the Marketplace window shows the whole page. */
	constexpr int32 MaxListedListings = 8;

	/** The answer to a search: how many match, then the first MaxListedListings by number with their price or ownership. */
	MODULARSCENEBUILDER_API FText DescribeMarketplaceResults(const FStageAISceneView& Scene, EStageAILanguage Language);

	/** One listing: title, author, kind, category, contents, downloads, size, price or ownership, and its description. */
	MODULARSCENEBUILDER_API FText DescribeListingDetails(const FStageAISceneView::FListing& Listing, int32 Number, EStageAILanguage Language);

	/** "Buy "X" by Y for N credits? You have M. Say yes to buy it or no to cancel." */
	MODULARSCENEBUILDER_API FText DescribePurchaseOffer(const FStageMarketplaceListing& Listing, int64 Credits, EStageAILanguage Language);

	/** Why a listing reference found nothing (no results yet, no such number, no title match, several matches). */
	MODULARSCENEBUILDER_API FText DescribeListingNotFound(const FStageAISceneView& Scene, const FStageAIListingRef& Ref, const StageAICommandParser::FStageAIListingMatch& Match,
		EStageAILanguage Language);

	/** The listing's kind ("stage design") and category ("festival") in Language. */
	MODULARSCENEBUILDER_API FText DescribeListingKind(EStagePackageKind Kind, EStageAILanguage Language);
	MODULARSCENEBUILDER_API FText DescribeListingCategory(const FGameplayTag& Category, EStageAILanguage Language);
}
