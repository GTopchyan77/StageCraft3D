// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "NativeGameplayTags.h"
#include "StageParameterTypes.generated.h"

/**
 * Generic, self-describing parameter model shared by every placed item, the inspector UI, the
 * show control system and (later) save files.
 *
 * Items describe their editable state as sections of descriptors (IStageParameterInterface), so
 * the inspector never needs per-equipment widgets: a truss, a moving head and a line array are
 * all "a list of typed rows". Parameters are identified by GameplayTags, never by strings.
 * Tags under StageCraft.Attribute are fixture control channels: they are what cues record and
 * what DMX drives. Everything else (transform, patch, audio settings) is edit-only.
 */
UENUM(BlueprintType)
enum class EStageParameterType : uint8
{
	Float,
	Integer,
	Bool,
	Color,
	Vector,
	Rotator,
	Text,
	/** One of FStageParameterDescriptor::Options, stored as an index in FStageParameterValue::Integer. Appended last to keep serialized values stable. */
	Enum,
};

/** Tagged union of every value a parameter can hold. Only the member matching Type is meaningful. */
USTRUCT(BlueprintType)
struct MODULARSCENEBUILDER_API FStageParameterValue
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Parameter")
	EStageParameterType Type = EStageParameterType::Float;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Parameter")
	double Float = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Parameter")
	int32 Integer = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Parameter")
	bool bBool = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Parameter")
	FLinearColor Color = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Parameter")
	FVector Vector = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Parameter")
	FRotator Rotator = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Parameter")
	FText Text;

	static FStageParameterValue MakeFloat(double InValue);
	static FStageParameterValue MakeInteger(int32 InValue);
	static FStageParameterValue MakeBool(bool bInValue);
	static FStageParameterValue MakeColor(const FLinearColor& InValue);
	static FStageParameterValue MakeVector(const FVector& InValue);
	static FStageParameterValue MakeRotator(const FRotator& InValue);
	static FStageParameterValue MakeText(const FText& InValue);
	static FStageParameterValue MakeEnum(int32 InOptionIndex);
};

/** One inspector row: identity, type, current value and how to present/limit it. */
USTRUCT(BlueprintType)
struct MODULARSCENEBUILDER_API FStageParameterDescriptor
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parameter", meta = (Categories = "StageCraft"))
	FGameplayTag Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parameter")
	FText DisplayName;

	/** Optional abbreviation for narrow controls (fader and encoder strips), console style: "CTC", "Gobo Rot". Empty: DisplayName. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parameter")
	FText ShortName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parameter")
	FStageParameterValue Value;

	/** Numeric limits in stored units. Min >= Max means unbounded. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parameter")
	double Min = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parameter")
	double Max = 0.0;

	/** Multiplier from stored units to displayed units (e.g. dimmer is stored 0..1, shown as 0..100 %). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parameter")
	double DisplayScale = 1.0;

	/** Suggested drag step in displayed units. Zero lets the widget decide. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parameter")
	double Step = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parameter")
	FText Units;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parameter")
	bool bReadOnly = false;

	/** Read-only because the player does not own it (set by AModularPlayerController::DecorateParameterSections). UI can show a lock / "Unlock" button. */
	UPROPERTY(BlueprintReadOnly, Category = "Parameter")
	bool bLocked = false;

	/** Choices of an Enum parameter, in index order (the inspector shows them as a dropdown). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parameter")
	TArray<FText> Options;

	/** Value a quick reset (double-click on an encoder) returns to. Only meaningful when bHasDefault. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parameter")
	FStageParameterValue DefaultValue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parameter")
	bool bHasDefault = false;

	EStageParameterType GetType() const { return Value.Type; }
	bool HasRange() const { return Min < Max; }
	const FText& GetShortName() const { return ShortName.IsEmpty() ? DisplayName : ShortName; }

	FStageParameterDescriptor& Abbreviated(const FText& InShortName) { ShortName = InShortName; return *this; }

	FStageParameterDescriptor& Range(double InMin, double InMax) { Min = InMin; Max = InMax; return *this; }
	FStageParameterDescriptor& Display(double InScale, const FText& InUnits, double InStep = 0.0) { DisplayScale = InScale; Units = InUnits; Step = InStep; return *this; }
	FStageParameterDescriptor& ReadOnly() { bReadOnly = true; return *this; }
	FStageParameterDescriptor& WithOptions(TArray<FText> InOptions) { Options = MoveTemp(InOptions); return *this; }
	FStageParameterDescriptor& WithDefault(const FStageParameterValue& InDefault) { DefaultValue = InDefault; bHasDefault = true; return *this; }
};

/** A titled group of rows. FeatureGroup drives the section color strip (GrandMA-style feature groups). */
USTRUCT(BlueprintType)
struct MODULARSCENEBUILDER_API FStageParameterSection
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parameter", meta = (Categories = "StageCraft.FeatureGroup"))
	FGameplayTag FeatureGroup;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parameter")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parameter")
	TArray<FStageParameterDescriptor> Parameters;

	FStageParameterSection() = default;
	FStageParameterSection(const FGameplayTag& InGroup, const FText& InTitle) : FeatureGroup(InGroup), Title(InTitle) {}

	/** Appends a row and returns it for chained Range/Display/ReadOnly calls. */
	FStageParameterDescriptor& Add(const FGameplayTag& InId, const FText& InName, const FStageParameterValue& InValue);
};

namespace StageCraftTags
{
	// Feature groups: inspector sections and their colors.
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(FeatureGroup);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(FeatureGroup_Info);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(FeatureGroup_Transform);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(FeatureGroup_Patch);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(FeatureGroup_Dimmer);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(FeatureGroup_Position);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(FeatureGroup_Color);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(FeatureGroup_Beam);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(FeatureGroup_Audio);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(FeatureGroup_Rigging);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(FeatureGroup_Span);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(FeatureGroup_Deck);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(FeatureGroup_Audience);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(FeatureGroup_Stairs);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(FeatureGroup_ArcTruss);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(FeatureGroup_Shapers);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(FeatureGroup_Photometrics);

	// Edit-only parameters.
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Info_Label);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Info_Model);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Info_Type);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Info_Weight);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Info_Power);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Info_Visible);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Info_Locked);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Transform_Location);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Transform_Rotation);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Transform_Scale);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Patch_FixtureId);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Patch_Universe);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Patch_Address);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Patch_Footprint);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Patch_Mode);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Patch_Manufacturer);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Patch_Source);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Patch_InvertPan);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Patch_InvertTilt);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Patch_SwapPanTilt);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Audio_Gain);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Audio_Mute);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Audio_Delay);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Audio_Polarity);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Audio_Splay);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Audio_Coverage);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Audio_Channels);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Rigging_Length);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Rigging_Profile);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Rigging_MaxPointLoad);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Rigging_Points);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Span_Length);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Span_Segments);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Span_SegmentLength);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Span_Fit);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Span_Legs);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Span_Sag);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Deck_Height);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Deck_Area);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Deck_Panels);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Deck_Corners);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Audience_Width);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Audience_Depth);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Audience_Density);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Audience_Mood);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Audience_People);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Stairs_Rise);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Stairs_Width);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Stairs_Handrails);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Stairs_Steps);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Stairs_StepRise);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Arc_Radius);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Arc_Angle);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Arc_Length);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Arc_Sections);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Photo_BeamAngle);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Photo_Intensity);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Photo_Throw);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Photo_Illuminance);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Photo_BeamDiameter);

	/** Location, Rotation or Scale: the parameters that make up an item's world transform. */
	MODULARSCENEBUILDER_API bool IsTransformParameter(const FGameplayTag& ParameterId);

	/** Parameters that change how many catalog units an item consists of (AModularBaseActor::GetQuantity), and so its weight and power. */
	MODULARSCENEBUILDER_API bool IsQuantityParameter(const FGameplayTag& ParameterId);

	/** Parameters that reshape an item (a span's length or sag, a deck's height): undoable steps, refused while the item is locked. Includes the quantity parameters. */
	MODULARSCENEBUILDER_API bool IsShapeParameter(const FGameplayTag& ParameterId);

	/** A fixture's writable patch: fixture ID, universe and address. Undoable steps (Docs/ADR/0019 §2.3). */
	MODULARSCENEBUILDER_API bool IsPatchParameter(const FGameplayTag& ParameterId);

	/** Parameters that change how an item is listed (outliner, bill of materials): label, visibility, lock and quantity. */
	MODULARSCENEBUILDER_API bool IsListingParameter(const FGameplayTag& ParameterId);

	/**
	 * Whether an accepted edit of this item parameter is recorded as its own undo step (FStageParameterItemCommand): every
	 * parameter except those another history path records, the transform (FStageTransformItemCommand, group moves), the item
	 * type (RecordItemTypeChange: a re-spawn) and a fixture's look (the programmer's step, Docs/ADR/0025 §4). Read-only
	 * parameters never change, so they never become a step (STATE.md #112).
	 */
	MODULARSCENEBUILDER_API bool IsUndoableItemParameter(const FGameplayTag& ParameterId);

	// Fixture attributes: recordable in cues and addressable over DMX. Stored as floats in physical units.
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_Dimmer);		// 0..1
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_Pan);			// degrees, within fixture pan limits
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_Tilt);			// degrees, within fixture tilt limits
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_Zoom);			// full beam angle in degrees
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_Shutter);		// 0 = open, 0..1 = strobe rate
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_ColorR);		// 0..1
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_ColorG);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_ColorB);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_ColorW);
	/** Composite inspector row over ColorR/G/B. Never stored or recorded itself. */
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_ColorRGB);
	/** Subtractive DMX channels, derived from RGB (C = 1 - R). Used only in DMX channel layouts of CMY fixtures. */
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_ColorC);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_ColorM);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_ColorY);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_ColorTemp);	// Kelvin, within the fixture's CTC range
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_Gobo);			// gobo wheel slot, 0 = open (stepped)
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_GoboRotation);	// degrees
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_Iris);			// 0 = open .. 1 = closed
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_BladeA);		// framing blade insertion 0..1, top
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_BladeB);		// right
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_BladeC);		// bottom
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_BladeD);		// left
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_BladeRotation);	// degrees
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_ColorA);		// amber emitter 0..1
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_CTO);			// colour temperature orange filter 0..1 (1 = full CTO)
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_ColorWheel);	// colour wheel slot, 0 = open (stepped)
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_Gobo2);		// static gobo wheel slot, 0 = open (stepped)
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_GoboSpin);		// rotating gobo speed in rpm, signed
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_Prism);		// prism slot, 0 = out (stepped)
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_PrismRotation);	// prism speed in rpm, signed
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_Frost);		// 0 = clear .. 1 = full frost

	// Fixture rows that are not attributes.
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(FeatureGroup_Cells);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(FeatureGroup_Fixture);
	/** Gel picker (enum over the gel library, 0 = none). Writing it sets the colour attributes; it is not recorded itself. */
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Fixture_Gel);
	/** Composite row that sets every cell's colour at once. */
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Fixture_AllCells);
	/**
	 * The home look's pan and tilt (Docs/ADR/0025 §2): where a moving head points when no cue or programmer value holds it. Saved with
	 * the fixture, edited as an item parameter (undoable), never recorded into cues. "Focus on the stage" writes them (STATE.md #129).
	 */
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Fixture_HomePan);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Fixture_HomeTilt);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Fixture_Kind);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Fixture_Dimensions);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Fixture_Flux);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Photo_FieldAngle);

	/**
	 * Movement speed of pan and tilt (GDTF PositionMSpeed; Docs/ADR/0038 §2.3), an ordinary attribute 0..1 that cues, the programmer
	 * and DMX drive. 0 (the default) is the motor's full speed and 1 the slowest (StageHeadMotion::ScaleForMovementSpeed), the
	 * direction most fixtures' MSpeed channels use, so DMX 0 is fast. Only fixtures with bHasMovementSpeed have it.
	 */
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Attribute_MovementSpeed);
	/** Inspector section of a moving head's motor: its speeds (read-only) and its movement-speed attribute. */
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(FeatureGroup_Motion);
	/** The motor's top pan and tilt speeds in degrees per second, as GetHeadLimits resolves them (read-only catalog data). */
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Motion_PanSpeed);
	MODULARSCENEBUILDER_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Param_Motion_TiltSpeed);

	/** Read-only beam results derived from the fixture's attributes and position (StagePhotometry). */
	MODULARSCENEBUILDER_API bool IsPhotometricParameter(const FGameplayTag& ParameterId);

	/** Read-only motor speeds (Param_Motion_PanSpeed, Param_Motion_TiltSpeed): catalog data, never written. */
	MODULARSCENEBUILDER_API bool IsMotorSpecParameter(const FGameplayTag& ParameterId);

	/**
	 * A fixture's look: its attributes (StageCraft.Attribute.*, composite colour rows included) and the gel and all-cells rows that
	 * set them. Edits of these go into the programmer and spread over the selected fixtures (Docs/ADR/0025-programmer-and-output-mix.md §4).
	 */
	MODULARSCENEBUILDER_API bool IsFixtureLookParameter(const FGameplayTag& ParameterId);
}
