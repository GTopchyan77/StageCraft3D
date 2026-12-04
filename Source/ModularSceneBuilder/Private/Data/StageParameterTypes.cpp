// Copyright Epic Games, Inc. All Rights Reserved.

#include "Data/StageParameterTypes.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(StageParameterTypes)

FStageParameterValue FStageParameterValue::MakeFloat(double InValue)
{
	FStageParameterValue Result;
	Result.Type = EStageParameterType::Float;
	Result.Float = InValue;
	return Result;
}

FStageParameterValue FStageParameterValue::MakeInteger(int32 InValue)
{
	FStageParameterValue Result;
	Result.Type = EStageParameterType::Integer;
	Result.Integer = InValue;
	return Result;
}

FStageParameterValue FStageParameterValue::MakeBool(bool bInValue)
{
	FStageParameterValue Result;
	Result.Type = EStageParameterType::Bool;
	Result.bBool = bInValue;
	return Result;
}

FStageParameterValue FStageParameterValue::MakeColor(const FLinearColor& InValue)
{
	FStageParameterValue Result;
	Result.Type = EStageParameterType::Color;
	Result.Color = InValue;
	return Result;
}

FStageParameterValue FStageParameterValue::MakeVector(const FVector& InValue)
{
	FStageParameterValue Result;
	Result.Type = EStageParameterType::Vector;
	Result.Vector = InValue;
	return Result;
}

FStageParameterValue FStageParameterValue::MakeRotator(const FRotator& InValue)
{
	FStageParameterValue Result;
	Result.Type = EStageParameterType::Rotator;
	Result.Rotator = InValue;
	return Result;
}

FStageParameterValue FStageParameterValue::MakeText(const FText& InValue)
{
	FStageParameterValue Result;
	Result.Type = EStageParameterType::Text;
	Result.Text = InValue;
	return Result;
}

FStageParameterValue FStageParameterValue::MakeEnum(int32 InOptionIndex)
{
	FStageParameterValue Result;
	Result.Type = EStageParameterType::Enum;
	Result.Integer = InOptionIndex;
	return Result;
}

FStageParameterDescriptor& FStageParameterSection::Add(const FGameplayTag& InId, const FText& InName, const FStageParameterValue& InValue)
{
	FStageParameterDescriptor& Descriptor = Parameters.AddDefaulted_GetRef();
	Descriptor.Id = InId;
	Descriptor.DisplayName = InName;
	Descriptor.Value = InValue;
	return Descriptor;
}

namespace StageCraftTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FeatureGroup,				"StageCraft.FeatureGroup",				"Root of inspector feature groups.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FeatureGroup_Info,			"StageCraft.FeatureGroup.Info",			"Name, model and physical specs.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FeatureGroup_Transform,		"StageCraft.FeatureGroup.Transform",	"World position and rotation.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FeatureGroup_Patch,			"StageCraft.FeatureGroup.Patch",		"Fixture ID and DMX patch.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FeatureGroup_Dimmer,			"StageCraft.FeatureGroup.Dimmer",		"Intensity and shutter.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FeatureGroup_Position,		"StageCraft.FeatureGroup.Position",		"Pan and tilt.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FeatureGroup_Color,			"StageCraft.FeatureGroup.Color",		"Color mixing.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FeatureGroup_Beam,			"StageCraft.FeatureGroup.Beam",			"Zoom, focus and beam shaping.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FeatureGroup_Audio,			"StageCraft.FeatureGroup.Audio",		"Speaker and system settings.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FeatureGroup_Rigging,		"StageCraft.FeatureGroup.Rigging",		"Truss and hoist specs.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FeatureGroup_Span,			"StageCraft.FeatureGroup.Span",			"Length and segments of a linear run (truss, railing, cable).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FeatureGroup_Deck,			"StageCraft.FeatureGroup.Deck",			"Height and footprint of a stage deck or riser.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FeatureGroup_Audience,		"StageCraft.FeatureGroup.Audience",		"Size, density and mood of an audience area.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FeatureGroup_Stairs,		"StageCraft.FeatureGroup.Stairs",		"Rise, width, steps and handrails of stage stairs.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FeatureGroup_ArcTruss,		"StageCraft.FeatureGroup.ArcTruss",		"Radius, angle and sections of a curved truss.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FeatureGroup_Shapers,		"StageCraft.FeatureGroup.Shapers",		"Framing shutters (blades) of a profile fixture.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FeatureGroup_Photometrics,	"StageCraft.FeatureGroup.Photometrics",	"Beam intensity, throw and illuminance (read-only).");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Info_Label,			"StageCraft.Param.Info.Label",			"User label of the placed instance.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Info_Model,			"StageCraft.Param.Info.Model",			"Catalog model name (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Info_Type,			"StageCraft.Param.Info.Type",			"Catalog item of the instance; changing it swaps the model in place.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Info_Weight,			"StageCraft.Param.Info.Weight",			"Total weight in kg: catalog spec x quantity, e.g. per span segment (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Info_Power,			"StageCraft.Param.Info.Power",			"Total power draw in W: catalog spec x quantity (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Info_Visible,			"StageCraft.Param.Info.Visible",		"Shown on stage. Hidden items still count in the bill of materials.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Info_Locked,			"StageCraft.Param.Info.Locked",			"Transform and span length locked against edits.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Transform_Location,	"StageCraft.Param.Transform.Location",	"World location in cm.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Transform_Rotation,	"StageCraft.Param.Transform.Rotation",	"World rotation in degrees.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Transform_Scale,		"StageCraft.Param.Transform.Scale",		"Per-axis scale, clamped to StageTransformRules limits.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Patch_FixtureId,		"StageCraft.Param.Patch.FixtureId",		"Console fixture ID.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Patch_Universe,		"StageCraft.Param.Patch.Universe",		"DMX universe (0 = unpatched).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Patch_Address,			"StageCraft.Param.Patch.Address",		"DMX start address 1..512.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Patch_Footprint,		"StageCraft.Param.Patch.Footprint",		"Channel count of the DMX mode (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Patch_Mode,			"StageCraft.Param.Patch.Mode",			"Name of the fixture's DMX mode (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Patch_Manufacturer,	"StageCraft.Param.Patch.Manufacturer",	"Manufacturer of a fixture imported from GDTF (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Patch_Source,		"StageCraft.Param.Patch.Source",		"Where an imported fixture type comes from, e.g. its GDTF file (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Patch_InvertPan,		"StageCraft.Param.Patch.InvertPan",		"The pan channel runs the other way on the wire (DMX only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Patch_InvertTilt,		"StageCraft.Param.Patch.InvertTilt",	"The tilt channel runs the other way on the wire (DMX only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Patch_SwapPanTilt,		"StageCraft.Param.Patch.SwapPanTilt",	"The pan and tilt channels carry each other's value (DMX only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Audio_Gain,			"StageCraft.Param.Audio.Gain",			"Output gain in dB.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Audio_Mute,			"StageCraft.Param.Audio.Mute",			"Muted.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Audio_Delay,			"StageCraft.Param.Audio.Delay",			"Alignment delay in ms.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Audio_Polarity,		"StageCraft.Param.Audio.Polarity",		"Polarity inverted.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Audio_Splay,			"StageCraft.Param.Audio.Splay",			"Line array inter-cabinet splay angle.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Audio_Coverage,		"StageCraft.Param.Audio.Coverage",		"Nominal H x V coverage (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Audio_Channels,		"StageCraft.Param.Audio.Channels",		"Console inputs or amplifier outputs (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Rigging_Length,		"StageCraft.Param.Rigging.Length",		"Truss length in cm (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Rigging_Profile,		"StageCraft.Param.Rigging.Profile",		"Truss profile (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Rigging_MaxPointLoad,	"StageCraft.Param.Rigging.MaxPointLoad","Max centre point load in kg (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Rigging_Points,		"StageCraft.Param.Rigging.Points",		"Number of rigging points (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Span_Length,			"StageCraft.Param.Span.Length",			"Run length in cm; the segment count follows from it.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Span_Segments,			"StageCraft.Param.Span.Segments",		"Number of segments in the run (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Span_SegmentLength,	"StageCraft.Param.Span.SegmentLength",	"Length of one segment in cm (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Span_Fit,				"StageCraft.Param.Span.Fit",			"How the run fills its length (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Span_Legs,			"StageCraft.Param.Span.Legs",			"Straight legs of a drawn path (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Span_Sag,				"StageCraft.Param.Span.Sag",			"Mid-span sag of a hanging run (cables) in cm.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Deck_Height,			"StageCraft.Param.Deck.Height",			"Deck top above its base in cm.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Deck_Area,			"StageCraft.Param.Deck.Area",			"Deck top area in square metres (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Deck_Panels,			"StageCraft.Param.Deck.Panels",			"Rental deck panels needed to cover the footprint (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Deck_Corners,			"StageCraft.Param.Deck.Corners",		"Corners of the deck outline (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Audience_Width,		"StageCraft.Param.Audience.Width",		"Width of an audience area in cm (across the stage).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Audience_Depth,		"StageCraft.Param.Audience.Depth",		"Depth of an audience area in cm (away from the stage).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Audience_Density,	"StageCraft.Param.Audience.Density",	"People per square metre in an audience area.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Audience_Mood,		"StageCraft.Param.Audience.Mood",		"What the audience does: calm, dancing or cheering.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Audience_People,		"StageCraft.Param.Audience.People",		"People shown in an audience area (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Stairs_Rise,			"StageCraft.Param.Stairs.Rise",			"Height the stairs climb, in cm (the deck they lead to).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Stairs_Width,			"StageCraft.Param.Stairs.Width",		"Stair width in cm.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Stairs_Handrails,		"StageCraft.Param.Stairs.Handrails",	"Handrails on both sides.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Stairs_Steps,			"StageCraft.Param.Stairs.Steps",		"Number of steps (read-only, from the rise).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Stairs_StepRise,		"StageCraft.Param.Stairs.StepRise",		"Rise of one step in cm (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Arc_Radius,			"StageCraft.Param.Arc.Radius",			"Radius of a curved truss to its centre line, in cm.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Arc_Angle,				"StageCraft.Param.Arc.Angle",			"Angle a curved truss spans, in degrees (360 = a full circle).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Arc_Length,			"StageCraft.Param.Arc.Length",			"Length along the curve in cm (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Arc_Sections,			"StageCraft.Param.Arc.Sections",		"Rental curved sections in the arc (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Photo_BeamAngle,		"StageCraft.Param.Photo.BeamAngle",		"Effective full beam angle after zoom and iris, in degrees (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Photo_Intensity,		"StageCraft.Param.Photo.Intensity",		"Approximate peak intensity in candela (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Photo_Throw,			"StageCraft.Param.Photo.Throw",			"Distance to the first surface along the beam, as text in metres, or \"No surface\" (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Photo_Illuminance,	"StageCraft.Param.Photo.Illuminance",	"Approximate illuminance at the throw distance, as text in lux, or \"No surface\" (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Photo_BeamDiameter,	"StageCraft.Param.Photo.BeamDiameter",	"Beam diameter at the throw distance, as text in metres, or \"No surface\" (read-only).");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute,					"StageCraft.Attribute",					"Root of fixture attributes (cue-recordable, DMX-addressable).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_Dimmer,			"StageCraft.Attribute.Dimmer",			"Intensity 0..1.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_Pan,				"StageCraft.Attribute.Pan",				"Pan in degrees.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_Tilt,				"StageCraft.Attribute.Tilt",			"Tilt in degrees.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_Zoom,				"StageCraft.Attribute.Zoom",			"Full beam angle in degrees.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_Shutter,			"StageCraft.Attribute.Shutter",			"0 = open, above 0 = strobe rate.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_ColorR,			"StageCraft.Attribute.ColorR",			"Red 0..1.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_ColorG,			"StageCraft.Attribute.ColorG",			"Green 0..1.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_ColorB,			"StageCraft.Attribute.ColorB",			"Blue 0..1.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_ColorW,			"StageCraft.Attribute.ColorW",			"White 0..1.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_ColorRGB,			"StageCraft.Attribute.ColorRGB",		"Composite inspector row over R/G/B.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_ColorC,			"StageCraft.Attribute.ColorC",			"Cyan DMX channel (1 - R).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_ColorM,			"StageCraft.Attribute.ColorM",			"Magenta DMX channel (1 - G).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_ColorY,			"StageCraft.Attribute.ColorY",			"Yellow DMX channel (1 - B).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_ColorTemp,		"StageCraft.Attribute.ColorTemp",		"Colour temperature correction in Kelvin.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_Gobo,				"StageCraft.Attribute.Gobo",			"Gobo wheel slot, 0 = open (stepped).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_GoboRotation,		"StageCraft.Attribute.GoboRotation",	"Gobo index angle in degrees.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_Iris,				"StageCraft.Attribute.Iris",			"Iris 0 = open .. 1 = closed.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_BladeA,			"StageCraft.Attribute.BladeA",			"Top framing blade insertion 0..1.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_BladeB,			"StageCraft.Attribute.BladeB",			"Right framing blade insertion 0..1.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_BladeC,			"StageCraft.Attribute.BladeC",			"Bottom framing blade insertion 0..1.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_BladeD,			"StageCraft.Attribute.BladeD",			"Left framing blade insertion 0..1.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_BladeRotation,	"StageCraft.Attribute.BladeRotation",	"Framing shutter assembly rotation in degrees.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_ColorA,			"StageCraft.Attribute.ColorA",			"Amber 0..1.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_CTO,				"StageCraft.Attribute.CTO",				"Colour temperature orange filter 0..1 (1 = full CTO).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_ColorWheel,		"StageCraft.Attribute.ColorWheel",		"Colour wheel slot, 0 = open (stepped).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_Gobo2,			"StageCraft.Attribute.Gobo2",			"Static gobo wheel slot, 0 = open (stepped).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_GoboSpin,			"StageCraft.Attribute.GoboSpin",		"Rotating gobo speed in rpm, signed.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_Prism,			"StageCraft.Attribute.Prism",			"Prism slot, 0 = out (stepped).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_PrismRotation,	"StageCraft.Attribute.PrismRotation",	"Prism rotation speed in rpm, signed.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_Frost,			"StageCraft.Attribute.Frost",			"Frost 0 = clear .. 1 = full.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FeatureGroup_Cells,			"StageCraft.FeatureGroup.Cells",		"Per-cell colour of pixel bars and blinders.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FeatureGroup_Fixture,		"StageCraft.FeatureGroup.Fixture",		"Catalog specs of a fixture model (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Fixture_Gel,			"StageCraft.Param.Fixture.Gel",			"Gel picker over the gel library (sets the colour attributes).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Fixture_AllCells,		"StageCraft.Param.Fixture.AllCells",	"Sets every cell's colour at once.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Fixture_HomePan,		"StageCraft.Param.Fixture.HomePan",		"Pan of the home look in degrees: where the fixture points with no cue or programmer value.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Fixture_HomeTilt,		"StageCraft.Param.Fixture.HomeTilt",	"Tilt of the home look in degrees: where the fixture points with no cue or programmer value.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Fixture_Kind,			"StageCraft.Param.Fixture.Kind",		"Fixture type (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Fixture_Dimensions,	"StageCraft.Param.Fixture.Dimensions",	"Width x depth x height in cm (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Fixture_Flux,			"StageCraft.Param.Fixture.Flux",		"Rated luminous flux in lumens (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Photo_FieldAngle,		"StageCraft.Param.Photo.FieldAngle",	"Full field angle (10 % of peak) after zoom, frost and prism, in degrees (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Attribute_MovementSpeed,	"StageCraft.Attribute.MovementSpeed",	"Pan/tilt movement speed 0 = full motor speed .. 1 = slowest (MSpeed).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FeatureGroup_Motion,		"StageCraft.FeatureGroup.Motion",		"Pan/tilt motor speeds and movement speed.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Motion_PanSpeed,		"StageCraft.Param.Motion.PanSpeed",		"Top pan speed of the motor in degrees per second (read-only).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_Motion_TiltSpeed,		"StageCraft.Param.Motion.TiltSpeed",	"Top tilt speed of the motor in degrees per second (read-only).");

	bool IsMotorSpecParameter(const FGameplayTag& ParameterId)
	{
		return ParameterId == Param_Motion_PanSpeed || ParameterId == Param_Motion_TiltSpeed;
	}

	bool IsTransformParameter(const FGameplayTag& ParameterId)
	{
		return ParameterId == Param_Transform_Location || ParameterId == Param_Transform_Rotation || ParameterId == Param_Transform_Scale;
	}

	bool IsQuantityParameter(const FGameplayTag& ParameterId)
	{
		// An arc's radius and angle change how many curved sections it takes.
		return ParameterId == Param_Span_Length || ParameterId == Param_Arc_Radius || ParameterId == Param_Arc_Angle;
	}

	bool IsShapeParameter(const FGameplayTag& ParameterId)
	{
		return IsQuantityParameter(ParameterId) || ParameterId == Param_Span_Sag || ParameterId == Param_Deck_Height
			|| ParameterId == Param_Stairs_Rise || ParameterId == Param_Stairs_Width || ParameterId == Param_Stairs_Handrails
			|| ParameterId == Param_Audience_Width || ParameterId == Param_Audience_Depth || ParameterId == Param_Audience_Density
			|| ParameterId == Param_Audience_Mood;
	}

	bool IsFixtureLookParameter(const FGameplayTag& ParameterId)
	{
		return (ParameterId.MatchesTag(Attribute) && ParameterId != Attribute) || ParameterId == Param_Fixture_Gel || ParameterId == Param_Fixture_AllCells;
	}

	bool IsPatchParameter(const FGameplayTag& ParameterId)
	{
		return ParameterId == Param_Patch_FixtureId || ParameterId == Param_Patch_Universe || ParameterId == Param_Patch_Address
			|| ParameterId == Param_Patch_InvertPan || ParameterId == Param_Patch_InvertTilt || ParameterId == Param_Patch_SwapPanTilt;
	}

	bool IsPhotometricParameter(const FGameplayTag& ParameterId)
	{
		return ParameterId == Param_Photo_BeamAngle || ParameterId == Param_Photo_Intensity || ParameterId == Param_Photo_Throw
			|| ParameterId == Param_Photo_Illuminance || ParameterId == Param_Photo_BeamDiameter || ParameterId == Param_Photo_FieldAngle;
	}

	bool IsListingParameter(const FGameplayTag& ParameterId)
	{
		return ParameterId == Param_Info_Label || ParameterId == Param_Info_Visible || ParameterId == Param_Info_Locked || IsQuantityParameter(ParameterId);
	}

	bool IsUndoableItemParameter(const FGameplayTag& ParameterId)
	{
		return ParameterId.IsValid() && !IsTransformParameter(ParameterId) && ParameterId != Param_Info_Type && !IsFixtureLookParameter(ParameterId);
	}
}
