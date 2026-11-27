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
	 * Whether a rigger focuses Item at the performers when hanging it: fixed front and back lights (LED pars, profiles, fresnels).
	 * Moving heads hang straight because pan / tilt aims them; blinders, strobes and bars face wherever the designer turns them
	 * (blinders usually the audience), so they keep the plain hang. False for null and for items that are not lighting fixtures.
	 */
	MODULARSCENEBUILDER_API bool IsFocusedAtStage(const UBaseItemData* Item);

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

	/** The rotation for a fixture of Item hung at Spot over Area: aimed at its focus when IsFocusedAtStage and there is one, else the plain hang. */
	MODULARSCENEBUILDER_API FRotator HungRotation(const UBaseItemData* Item, const FVector& Spot, const FBox& Area);
}
