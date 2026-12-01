// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Data/BaseItemData.h"

/**
 * How a hung fixed light is focused on the stage, as a rigger clamps it (Docs/ADR/0016 §8, Docs/ADR/0015 §6). One rule for every
 * path that hangs fixtures (the AI assistant on existing truss, the Sketch window on drawn truss), so a par hangs the same way
 * whichever way it was added. Pure, game-thread free.
 */
namespace StageRigFocus
{
	/** How far above the stage deck hung fixed fixtures are focused (cm): a performer's face, where front and back light are aimed. */
	constexpr double FocusHeight = 150.0;

	/**
	 * Hung blinders face the audience (STATE.md #124): aimed AudienceThrow cm downstage (-X, the audience side throughout the
	 * project) of the stage's front edge, at the eye height of a standing audience on the floor (Z 0).
	 */
	constexpr double AudienceThrow = 1000.0;
	constexpr double AudienceEyeHeight = 170.0;

	/**
	 * Whether a rigger focuses Item at the performers when hanging it: fixed front and back lights (LED pars, profiles, fresnels).
	 * Moving heads hang straight because pan / tilt aims them; strobes and bars face wherever the designer turns them, so they keep
	 * the plain hang; blinders face the audience (IsAimedAtAudience). False for null and for items that are not lighting fixtures.
	 */
	MODULARSCENEBUILDER_API bool IsFocusedAtStage(const UBaseItemData* Item);

	/** Whether Item is a fixed blinder, which a rigger points at the audience. False for null and for non-fixtures. */
	MODULARSCENEBUILDER_API bool IsAimedAtAudience(const UBaseItemData* Item);

	/**
	 * Whether Item is a moving head with pan and tilt channels (STATE.md #127). It hangs plain, body square to the truss, and its
	 * home pan / tilt points the beam at the performers, the way a programmer sets a rig's home position. False for null, for
	 * non-fixtures and for fixtures without both channels.
	 */
	MODULARSCENEBUILDER_API bool IsHomedAtStage(const UBaseItemData* Item);

	/** The beam direction (fixture actor space) for Pan and Tilt in degrees, as the fixture's pivots turn it; +Z at rest. */
	MODULARSCENEBUILDER_API FVector BeamDirection(double Pan, double Tilt);

	/**
	 * Pan and tilt (degrees) that point a fixture's beam along LocalDirection (in the fixture's actor space). The beam at rest leaves
	 * along +Z; tilt turns it about Y towards -X, pan turns that about Z. Of the two solutions and the pan's 360-degree repeats, the
	 * one inside the ranges with the smallest movement wins; when none is inside, the nearest is clamped and bClamped is set. A zero
	 * direction gives (0, 0). The inverse of BeamDirection.
	 */
	MODULARSCENEBUILDER_API FVector2D SolvePanTilt(const FVector& LocalDirection, const FVector2D& PanRange, const FVector2D& TiltRange, bool& bClamped);

	/**
	 * Where a blinder hung at Spot points: AudienceThrow downstage of the stage's front edge (the lower of Area.Min.X and Spot.X, so
	 * one hung over the audience still points further out; Spot.X when Area is not valid), Spot's own Y, AudienceEyeHeight.
	 */
	MODULARSCENEBUILDER_API FVector FindAudiencePoint(const FVector& Spot, const FBox& Area);

	/**
	 * Where a fixed fixture hung at Spot is focused: the performance Area's centre in depth (X), Spot's own Y kept within the Area's
	 * width (so a row of them covers the width instead of meeting in one hot spot), FocusHeight above the Area's top (Max.Z). Area
	 * is the stage decks' world box. Unset when Area is not valid or Spot is not above the focus, where there is nothing to aim
	 * down at.
	 */
	MODULARSCENEBUILDER_API TOptional<FVector> FindFocusPoint(const FVector& Spot, const FBox& Area);

	/**
	 * The rotation of a fixture hung at Spot whose beam (the fixture's local +Z) points at Target, tilted from the plain hung
	 * rotation (roll 180) so its local X stays in the vertical plane through world X. The plain hung rotation when Target is not
	 * below Spot.
	 */
	MODULARSCENEBUILDER_API FRotator AimHungFixture(const FVector& Spot, const FVector& Target);

	/** Where a hung fixture ended up pointing, so a reply can say so. */
	enum class EHungAim : uint8
	{
		/** The plain hang, beam straight down. */
		Straight,
		/** At the performers (IsFocusedAtStage). */
		Stage,
		/** At the audience (IsAimedAtAudience). */
		Audience,
	};

	struct FHungFocus
	{
		FRotator Rotation = FRotator(0.0, 0.0, 180.0);
		EHungAim Aim = EHungAim::Straight;
		/** A moving head's home pan and tilt (degrees) at its stage focus; unset for every other fixture and without a deck. */
		TOptional<FVector2D> HomePanTilt;
	};

	/**
	 * How a fixture of Item hung at Spot over Area is turned: a fixed front or back light at its stage focus (none without a deck),
	 * a blinder at the audience (always: the audience side is known even without a deck), a moving head hung plain with a home pan /
	 * tilt at its stage focus (none without a deck), anything else the plain hang.
	 */
	MODULARSCENEBUILDER_API FHungFocus FocusHungFixture(const UBaseItemData* Item, const FVector& Spot, const FBox& Area);

	/**
	 * Pan and tilt (degrees) that turn the beam of a fixture of Item standing at Location with body Rotation from its pivots onto Area's focus
	 * point (FindFocusPoint's point, from below too: a moving head on the floor tilts up), within its ranges: the nearest reachable aim
	 * when the point is out of reach. Unset for a fixture without pan and tilt (or not a fixture), with no deck (an empty Area) and
	 * at the point itself. Hanging (FocusHungFixture) and re-aiming a placed fixture both use it.
	 */
	MODULARSCENEBUILDER_API TOptional<FVector2D> SolveStageAim(const UBaseItemData& Item, const FVector& Location, const FQuat& Rotation, const FBox& Area);

	/** FocusHungFixture's rotation. */
	MODULARSCENEBUILDER_API FRotator HungRotation(const UBaseItemData* Item, const FVector& Spot, const FBox& Area);

	/**
	 * The body rotation that points the beam (local +Z) of a fixture standing at Location at Target, by the smallest turn from Rotation.
	 * The body keeps its turn about the beam as far as it can, so a par hung plain turns in the vertical plane it hangs in, exactly as
	 * hanging it focused would (AimHungFixture). Unset at Target itself.
	 */
	MODULARSCENEBUILDER_API TOptional<FQuat> TurnBeamTowards(const FVector& Location, const FQuat& Rotation, const FVector& Target);

	/** Where a fixture already placed is aimed (STATE.md #129, #130). */
	enum class EPlacedAim : uint8
	{
		/** At the performers: the point FindFocusPoint gives a hung light. */
		Stage,
		/** At the audience: FindAudiencePoint. */
		Audience,
	};

	/** How a placed fixture is re-aimed: a moving head by its home pan / tilt, a fixed light by turning its body. Neither when it does not apply. */
	struct FPlacedAim
	{
		TOptional<FVector2D> HomePanTilt;
		TOptional<FQuat> Rotation;
	};

	/**
	 * Re-aims a fixture of Item already standing at Location with body Rotation over the stage decks' Area.
	 * - Stage: a moving head by its home pan / tilt (SolveStageAim); a fixed front or back light (IsFocusedAtStage) turned onto the same
	 *   focus point, from below too (a par on the floor at FOH). Blinders, strobes and bars keep their turn, as they do when hung.
	 *   Nothing without a deck.
	 * - Audience: a moving head by its home pan / tilt, any other fixture turned, onto FindAudiencePoint (which needs no deck).
	 * Nothing for null or non-fixtures.
	 */
	MODULARSCENEBUILDER_API FPlacedAim AimPlacedFixture(const UBaseItemData* Item, const FVector& Location, const FQuat& Rotation, const FBox& Area, EPlacedAim Aim);
}
