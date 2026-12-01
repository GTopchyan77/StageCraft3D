// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AI/StageAILanguage.h"
#include "Economy/StageEconomyTypes.h"
#include "Environment/StageEnvironmentTypes.h"
#include "GameplayTagContainer.h"
#include "Marketplace/StageMarketplaceTypes.h"
#include "Report/StageBillOfMaterials.h"
#include "Show/ShowControlTypes.h"
#include "StageAITypes.generated.h"

/**
 * Everything the AI assistant can do (Docs/ADR/0016-ai-assistant.md §2.3). A closed set: text from the user or from a language
 * model only ever becomes one of these, and StageAICommandSchema::Validate checks its parameters before it runs.
 */
enum class EStageAIIntent : uint8
{
	Help,

	// Questions (read-only).
	StageSummary,
	ItemCount,
	TotalWeight,
	PowerDraw,
	FixtureCount,
	/** Placed items whose name matches ItemQuery. */
	CountMatching,
	ListCues,
	EnvironmentStatus,
	/** "Why is fixture 12 dark?": the signal chain of FixtureId, or of the selected fixture when unset (Docs/ADR/0030 §5). */
	ExplainFixture,
	/** "Any problems?": the show's diagnostics, worst first (Docs/ADR/0030 §5). */
	ListProblems,
	/**
	 * "What is on the bill of materials?", "what do I need to rent?": the production report's lines by discipline with the totals
	 * (STATE.md #114). The rental units of matching items also answer CountMatching ("how many truss sections").
	 */
	BillOfMaterials,

	// Actions (through the controller's requests).
	AddFixtures,
	StoreCue,
	/** A stored cue's label and / or fade (CueNumber, Label, FadeSeconds). */
	UpdateCue,
	/** Deletes the stored cue CueNumber. */
	DeleteCue,
	/** Patches fixtures (FixtureIds, or the selected fixtures) one after another from Universe.Address (Docs/ADR/0030 §6). */
	PatchFixtures,
	GoToCue,
	CueGo,
	CueBack,
	SetWeather,
	SetTimeOfDay,
	SetSky,
	Export,
	Undo,
	Redo,

	// Targeted edits of placed items (Docs/ADR/0018 §6): the selection, or the placed items whose name matches ItemQuery.
	DeleteItems,
	MoveItems,
	/** Each target becomes one Replacement item at its place. */
	ReplaceItems,
	/** A procedural stage shape (Shape and its sizes). */
	BuildShape,
	/** Fixture controls (FixtureSettings) on the targeted fixtures (Docs/ADR/0020 §7). */
	SetFixture,

	// Selection, palettes, groups and effects (Docs/ADR/0030 §6). Tools that act on "the selection" select their target first
	// when it is not the selection (fixtures by ID, a group, by name, "them").
	/** Selects the targeted fixtures. */
	SelectFixtures,
	/** Puts the palette named Palette into the programmer for the targeted fixtures. */
	ApplyPalette,
	/** Records the targeted fixtures' look as a new palette of PaletteKind, named Label (the next free name when empty). */
	RecordPalette,
	/** Deletes the palette named Palette (its references become plain values). */
	DeletePalette,
	/** Records the targeted fixtures as a new group named Label. */
	RecordGroup,
	/** Deletes the group named Group. */
	DeleteGroup,
	/** Starts the quick effect named Effect on the targeted fixtures (RateHz, EffectSize override its own). */
	StartEffect,
	/** Changes the rate and / or size of the programmer's running effects named Effect (all of them when empty). */
	UpdateEffect,
	/** Stops the running effects named Effect (every one when empty). */
	StopEffect,
	/**
	 * "Do it again (on group 2)": the conversation's last change, on a new target when one is given. Local only: the subsystem
	 * replaces it with that change before validation, so it never runs and the online model never sends it.
	 */
	Repeat,

	// The community marketplace (Docs/ADR/0021 §13). Listings are named by Listing, against the marketplace's current results.
	/** Browses the marketplace (MarketplaceQuery); the answer lists the results by number. */
	SearchMarketplace,
	/** A question: one listing's details. */
	ListingDetails,
	/** The read-only 3D preview of a listing, in the Marketplace window. */
	PreviewListing,
	/** Gets a listing: imports it as a saved scene; a paid one is bought after a confirmation turn. */
	AcquireListing,

	/** A stage operation the assistant deliberately does not run (clearing the whole stage, open, save): it answers where to find it. */
	Unsupported,

	Count,
};

/** Which production report an Export command writes. */
enum class EStageAIReport : uint8
{
	BillOfMaterials,
	PatchSheet,
	CableSchedule,
	All,
};

/** Which placed items a targeted edit (DeleteItems, MoveItems, ReplaceItems) applies to. */
enum class EStageAITarget : uint8
{
	/** The asking player's selected items. */
	Selection,
	/** Placed items whose catalog name contains every word of ItemQuery (at most Count of them, the latest placed first). */
	Named,
	/** The fixtures FixtureIds ("fixtures 1 to 4"). Fixture tools only. */
	Fixtures,
	/** The fixtures of the group named Group ("group 2", "group front wash"). Fixture tools only. */
	Group,
	/**
	 * "Them": the fixtures the conversation last changed (Docs/ADR/0030 §6), unless the player selected others since. Resolved by
	 * UStageAICommandSubsystem into Fixtures or Selection before the command runs. Fixture tools only.
	 */
	Recent,
};

/** A MoveItems direction, as seen from the camera and snapped to the nearest stage axis (Up and Down are vertical). */
enum class EStageAIDirection : uint8
{
	Left,
	Right,
	Forward,
	Back,
	Up,
	Down,
};

/** Where AddFixtures puts the new fixtures (Docs/ADR/0016-ai-assistant.md §8). Front is downstage (-X), towards the audience. */
enum class EStageAIFixtureMount : uint8
{
	/** In a row on the floor, in front of everything placed. */
	Floor,
	/** Hung on the most downstage truss run with room for all of them, else the next one upstage. */
	Truss,
	/** Hung on the most downstage truss run. */
	FrontTruss,
	/** Hung on the most upstage truss run. */
	BackTruss,
	/** Hung on the centre run of an odd number of runs (the only run when there is one); with an even number no run is the middle one. */
	MiddleTruss,
	/** Hung on run FStageAICommand::TrussRun, counted from the most downstage (1). */
	NumberedTruss,
};

/** A BuildShape shape. */
enum class EStageAIShape : uint8
{
	/** A round deck (Radius, Height). */
	RoundRiser,
	/** A curved deck ring in front of the stage (Radius to its outer edge, Width deep, Angle wide, Height). */
	ArcRiser,
	/** Stairs (Height = rise, Width). */
	Stairs,
	/** Curved truss (Radius, Angle; 360 is a circle; Height = hang height). */
	ArcTruss,
};

/** A control a SetFixture command sets on fixtures. */
enum class EStageAIFixtureControl : uint8
{
	Dimmer,
	Color,
	Gel,
	Zoom,
	Frost,
	Iris,
	CTO,
	Prism,
	PrismSpin,
	Gobo,
	GoboSpin,
	Strobe,
	Pan,
	Tilt,
	/**
	 * Aims fixtures already placed at the performers (StageRigFocus::AimPlacedFixture, STATE.md #129, #130): moving heads by their home
	 * pan / tilt, fixed front and back lights by turning them. No value.
	 */
	FocusStage,
	/** The same at the audience (blinders, or any light named): moving heads by their home pan / tilt, the rest turned (STATE.md #130). No value. */
	FocusAudience,
	Count,
};

/** One control of a SetFixture command. */
struct MODULARSCENEBUILDER_API FStageAIFixtureSetting
{
	EStageAIFixtureControl Control = EStageAIFixtureControl::Dimmer;

	/**
	 * Dimmer, Frost, Iris, CTO: 0..1. Zoom, Pan, Tilt: degrees. GoboSpin, PrismSpin: rpm. Strobe: flashes per second (0 = off).
	 * Prism, Gobo: a slot (0 = out / open). Unset for a Gel, a Color, a named Gobo and a Zoom given as "narrow" / "wide".
	 */
	TOptional<double> Value;

	/** Gel: the gel ("lee 106", "primary red"). Gobo: a gobo name ("star"). Zoom: "narrow" or "wide". Color: the colour's name. */
	FString Name;

	/** Color: the target colour, linear. */
	FLinearColor Color = FLinearColor::White;
};

/** Which listing of the marketplace's current results a command means (Docs/ADR/0021 §13.2). */
struct MODULARSCENEBUILDER_API FStageAIListingRef
{
	/** 1-based position in the results ("number 2", "the second one"); 0 = not given. */
	int32 Number = 0;

	/** Words of its title ("festival rig"). */
	FString Title;

	/** Neither given ("buy it", "preview this"): the listing the conversation last talked about. */
	bool bLast = false;

	/**
	 * The resolved listing. Set only by UStageAICommandSubsystem after validation (StageAICommandSchema::Validate clears it), so no
	 * interpreter can name a listing that is not in the results.
	 */
	FGuid Id;
};

/**
 * One interpreted request. Only the fields of its intent are meaningful; an unset optional means "the default" (one fixture,
 * the next free cue number, the default fade, the item's default size).
 */
struct MODULARSCENEBUILDER_API FStageAICommand
{
	EStageAIIntent Intent = EStageAIIntent::Help;

	/** AddFixtures: how many. DeleteItems, MoveItems, ReplaceItems with a Named target: at most how many (unset: all that match). */
	TOptional<int32> Count;

	/**
	 * AddFixtures: words naming the fixture ("moving head"). CountMatching and a Named target: words naming the placed item.
	 * Unsupported: the operation.
	 */
	FString ItemQuery;

	/** AddFixtures: on the floor, or hung on a truss run already on the stage. */
	EStageAIFixtureMount Mount = EStageAIFixtureMount::Floor;

	/** AddFixtures with Mount NumberedTruss: the run, 1 for the most downstage (StageAICommandParser::MaxTrussRunNumber at most). */
	int32 TrussRun = 0;

	/** DeleteItems, MoveItems, ReplaceItems. */
	EStageAITarget Target = EStageAITarget::Selection;

	/** ReplaceItems: words naming the catalog item to put in place ("wash"). */
	FString Replacement;

	/** MoveItems. */
	EStageAIDirection Direction = EStageAIDirection::Forward;

	/** MoveItems, in cm (unset: one metre). */
	TOptional<double> DistanceCm;

	/** BuildShape. */
	EStageAIShape Shape = EStageAIShape::RoundRiser;

	/** BuildShape sizes in cm and degrees; unset takes the item's default (see EStageAIShape for which apply). */
	TOptional<double> RadiusCm;
	TOptional<double> WidthCm;
	TOptional<double> HeightCm;
	TOptional<double> AngleDegrees;

	/** BuildShape Stairs. */
	bool bHandrails = true;

	/** SetFixture: what to set, in the order asked (at most StageAICommandParser::MaxFixtureSettings). */
	TArray<FStageAIFixtureSetting> FixtureSettings;

	/** StoreCue (unset: the next whole number after the last cue), GoToCue. */
	TOptional<float> CueNumber;

	/** ExplainFixture: the fixture ID (unset: the asking player's selected fixture). */
	TOptional<int32> FixtureId;

	/**
	 * PatchFixtures: the fixture IDs, in the order to patch them (empty: the asking player's selected fixtures, by ID). Fixture tools
	 * with Target Fixtures: the fixtures they act on.
	 */
	TArray<int32> FixtureIds;

	/** Target Group, DeleteGroup: the group's name, or its number in the group pool ("2"). */
	FString Group;

	/** ApplyPalette, DeletePalette: the palette's name, or its number in the palette pool. */
	FString Palette;

	/** RecordPalette: which attributes it records. */
	EStagePaletteKind PaletteKind = EStagePaletteKind::All;

	/** StartEffect: the quick effect ("circle", "rainbow"). UpdateEffect, StopEffect: the running effects named so (empty: all). */
	FString Effect;

	/** StartEffect, UpdateEffect: cycles per second (unset: the effect's own). */
	TOptional<float> RateHz;

	/** StartEffect, UpdateEffect: position effects' size in degrees, else the wave's span above its bottom, 0..1 (unset: the effect's own). */
	TOptional<float> EffectSize;

	/** PatchFixtures: the DMX universe (unset: 1) and the first address (unset: 1). */
	TOptional<int32> Universe;
	TOptional<int32> Address;

	/** StoreCue, UpdateCue (unset or empty there: unchanged). */
	FString Label;

	/** StoreCue, UpdateCue (unset there: unchanged), in seconds. */
	TOptional<float> FadeSeconds;

	/** SetWeather. Never Custom. */
	EStageWeatherPreset Weather = EStageWeatherPreset::Clear;

	/** SetTimeOfDay, in hours [0, 24). */
	float Hour = 12.f;

	/** SetSky. */
	bool bSkyOn = true;

	/** Export. */
	EStageAIReport Report = EStageAIReport::All;

	/** SearchMarketplace: what to browse (sanitized by Validate; always the first page). */
	FStageMarketplaceQuery MarketplaceQuery;

	/** ListingDetails, PreviewListing, AcquireListing. */
	FStageAIListingRef Listing;

	/**
	 * AcquireListing: the credits price the user agreed to in a confirmation turn. Set only by UStageAICommandSubsystem when it reads
	 * a "yes" (Validate clears it): no interpreter can confirm a purchase.
	 */
	TOptional<int64> ConfirmedCredits;

	/** The language the reply is written in: the prompt's (StageAILanguage::Detect), or the online model's reply_language. */
	EStageAILanguage Language = EStageAILanguage::English;

	bool IsQuestion() const;
	bool IsAction() const;
};

/** Who wrote a conversation line. */
UENUM(BlueprintType)
enum class EStageAISpeaker : uint8
{
	User,
	Assistant,
};

/** How an assistant line should read: a plain answer, something done, or something refused or failed. */
UENUM(BlueprintType)
enum class EStageAIOutcome : uint8
{
	Info,
	Succeeded,
	Refused,
	/** Started; a later line reports how it ended (placing fixtures waits for their assets). */
	Pending,
};

/**
 * What a knowledge reply points at (Docs/ADR/0030 §7): the panel OPEN PANEL opens, the anchored control SHOW ME pulses in it
 * (None: the panel only), and the title of the entry or help article the answer came from.
 */
USTRUCT(BlueprintType)
struct MODULARSCENEBUILDER_API FStageAIReference
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Assistant")
	FGameplayTag Panel;

	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Assistant")
	FName Control;

	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Assistant")
	FString SourceTitle;

	bool HasPanel() const { return Panel.IsValid(); }
};

/** One line of the conversation. */
USTRUCT(BlueprintType)
struct MODULARSCENEBUILDER_API FStageAIMessage
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Assistant")
	EStageAISpeaker Speaker = EStageAISpeaker::Assistant;

	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Assistant")
	EStageAIOutcome Outcome = EStageAIOutcome::Info;

	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Assistant")
	FText Text;

	/** A reply from the knowledge (Docs/ADR/0030 §3, §7): what it points at and cites. Empty on every other line. */
	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Assistant")
	FStageAIReference Reference;

	/**
	 * A proposal card (Docs/ADR/0030 §6): the id of the plan this line proposes, 0 on every other line. APPLY and CANCEL show while
	 * it is UStageAICommandSubsystem::GetOpenProposalId().
	 */
	UPROPERTY(BlueprintReadOnly, Category = "StageCraft|Assistant")
	int32 ProposalId = 0;
};

/**
 * Changes the assistant makes for one prompt (Docs/ADR/0030 §6): validated action commands run in order, through the controller's
 * requests, as ONE undo step. A refused step stops the plan and the steps before it are rolled back. At most
 * StageAIToolCatalogue::MaxPlanSteps steps; a plan of several steps holds only tools the catalogue marks plannable.
 */
struct FStageAIPlan
{
	TArray<FStageAICommand> Steps;
	EStageAILanguage Language = EStageAILanguage::English;
	/** The online model proposed it (it waits for APPLY unless every step may apply without asking). */
	bool bFromOnlineModel = false;
};

/** What a prompt was understood as: a command to run, or a reply to show as it is. */
struct FStageAIInterpretation
{
	enum class EKind : uint8
	{
		Command,
		Reply,
	};

	EKind Kind = EKind::Reply;
	FStageAICommand Command;

	/** Kind == Command: further commands of the same answer (the online model may call the tool several times), in order. */
	TArray<FStageAICommand> MoreCommands;

	/** The online model produced it. */
	bool bFromOnlineModel = false;

	/** Kind == Reply: the answer. */
	FText Reply;
	EStageAIOutcome ReplyOutcome = EStageAIOutcome::Info;

	/** Shown after the result, e.g. that the online model was unavailable and the local parser was used. May be empty. */
	FText Note;

	/** Kind == Reply from the knowledge: what it points at. */
	FStageAIReference Reference;

	static FStageAIInterpretation MakeCommand(const FStageAICommand& InCommand);
	static FStageAIInterpretation MakeReply(const FText& InReply, EStageAIOutcome InOutcome = EStageAIOutcome::Info);
};

/** A paid listing the assistant offered to buy; the user's next prompt confirms or declines it (Docs/ADR/0021 §13.3). */
struct FStageAIPurchaseOffer
{
	FGuid ListingId;
	int64 Credits = 0;
	FString Title;
	EStageAILanguage Language = EStageAILanguage::English;
};

/** How running one action ended, as the conversation reports it. */
struct FStageAIActionOutcome
{
	EStageAIOutcome Outcome = EStageAIOutcome::Refused;
	FText Message;

	/** AcquireListing of a paid listing: the offer the reply asks the user to confirm. Nothing was bought. */
	TOptional<FStageAIPurchaseOffer> PurchaseOffer;

	/**
	 * The fixtures a succeeded change acted on (added, set, selected, patched, given a palette or effect), by ID: what "them" means
	 * next (Docs/ADR/0030 §6). Empty when it acted on no fixture.
	 */
	TArray<int32> AffectedFixtureIds;

	/**
	 * Export: the reports whose export started (never All). The files are written later, on a worker; UStageAICommandSubsystem
	 * reports each one in the conversation when its subsystem's OnExportFinished arrives (Docs/ADR/0016 §7).
	 */
	TArray<EStageAIReport> StartedExports;

	static FStageAIActionOutcome Make(EStageAIOutcome InOutcome, const FText& InMessage)
	{
		FStageAIActionOutcome Result;
		Result.Outcome = InOutcome;
		Result.Message = InMessage;
		return Result;
	}
};

/**
 * A read-only snapshot of the stage for answering questions and for the online model's context (StageAICommandParser::
 * AnswerQuestion, StageAICommandSchema::DescribeScene). Plain values, so answers are testable without a world.
 */
struct FStageAISceneView
{
	int32 PlacedItems = 0;
	float TotalPowerWatts = 0.f;
	float TotalWeightKg = 0.f;

	/** Session limits; 0 = unlimited. */
	int32 MaxPlacedItems = 0;
	float MaxPowerWatts = 0.f;
	float MaxWeightKg = 0.f;

	/** Placed item names (the catalog display name), one entry per placed item. */
	TArray<FString> ItemNames;

	/** The asking player's selected items (catalog display names). */
	TArray<FString> SelectedItemNames;

	/** Fixture count per fixture name, in first-seen order. */
	TArray<TPair<FString, int32>> FixturesByName;

	/** The bill of materials as the report shows it (UStageBillOfMaterialsSubsystem): rental units per catalog item, by discipline. */
	FStageBillOfMaterials BillOfMaterials;

	struct FCue
	{
		float Number = 0.f;
		FString Label;
		float FadeSeconds = 0.f;
	};
	TArray<FCue> Cues;
	/** The cue on stage, or 0 for none. */
	float ActiveCue = 0.f;

	bool bHasEnvironment = false;
	bool bSkyAvailable = false;
	FStageEnvironmentSettings Environment;

	/** The marketplace's current results (the panel's cards), with the player's ownership of each (Docs/ADR/0021 §13.2). */
	struct FListing
	{
		FStageMarketplaceListing Listing;
		EStageOwnershipState Ownership = EStageOwnershipState::Locked;
	};
	TArray<FListing> Listings;
	/** Matches of that query before paging. */
	int32 ListingMatches = 0;
	/** The listing the conversation last talked about ("buy it"); invalid for none. */
	FGuid LastListing;
	/** The player's credits. */
	int64 Credits = 0;

	int32 GetFixtureCount() const;
};
