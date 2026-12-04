// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Data/LightingFixtureData.h"

#include "StageLightingRoles.generated.h"

/**
 * The job a fixture does in a look (Docs/ADR/0038 §4, L6a). Moods (L6) set intensity, colour and aim per role, and the show
 * generator (§13, L11) builds its looks from the same roles, so both agree on what a fixture is for.
 */
UENUM(BlueprintType)
enum class EStageLightingRole : uint8
{
	/** The main light on the performers, from the front on the key side. Hard-edged fixtures (spots, beams, hybrids, profiles). */
	Key,
	/** The softer front light from the side opposite the key, filling its shadows. Hard-edged fixtures on the fill side. */
	Fill,
	/** Light from upstage of the performers: separates them from the background. Any fixture kind except the effect kinds. */
	Back,
	/** General coverage: soft fixtures (wash heads, pars, fresnels) at the front and sides, and any fixture nearly overhead. */
	Wash,
	/** Effect fixtures (strobes, lasers, blinders, pixel bars), wherever they hang. Moods use them for hits and audience light. */
	Accent,
};

/**
 * The side of the stage the key light comes from, as the performers see it facing the audience. The audience is downstage, -X,
 * throughout the project (StageRigFocus), so a performer's left is +Y.
 */
UENUM(BlueprintType)
enum class EStageKeySide : uint8
{
	/** The key comes from +Y. */
	StageLeft,
	/** The key comes from -Y. */
	StageRight,
};

/** One fixture to assign: what it is and where it hangs (world space). */
struct FStageRoleFixture
{
	int32 FixtureId = 0;
	EStageFixtureKind Kind = EStageFixtureKind::MovingHeadSpot;
	FVector Location = FVector::ZeroVector;
};

/** What the roles are relative to: the point the light is for (the performers, or a tracked target) and the key's side. */
struct FStageRoleContext
{
	FVector Target = FVector::ZeroVector;
	EStageKeySide KeySide = EStageKeySide::StageLeft;
};

/** A fixture's role, with the angles it was decided from, for display and tests. */
struct FStageRoleAssignment
{
	int32 FixtureId = 0;
	EStageLightingRole Role = EStageLightingRole::Wash;
	/**
	 * Where the fixture is around the target, seen from above, in degrees: 0 straight downstage (front), positive towards +Y, ±180
	 * straight upstage (behind). 0 when the fixture is directly above or below the target.
	 */
	double AzimuthDegrees = 0.0;
	/** How high the fixture is above the target, in degrees: 90 straight above, 0 level, negative below. */
	double ElevationDegrees = 0.0;
};

/**
 * Gives each fixture of a rig a lighting role from its kind and its position around the target (Docs/ADR/0038 §4, L6a). Pure: no
 * UObject, any thread. Deterministic (Rules §54): the result is sorted by fixture ID and does not depend on the input order.
 *
 * The rules, in this order:
 *  1. Effect kinds (Strobe, Laser, Blinder, PixelBar) are Accent.
 *  2. A fixture whose location is not finite is Wash: it has no position to judge, and general coverage is the safe use.
 *  3. A fixture at least OverheadElevationDegrees above the target is Wash (top light).
 *  4. A fixture more than BackAzimuthDegrees round from the front is Back.
 *  5. Soft kinds (MovingHeadWash, LEDPar, Fresnel) at the front and sides are Wash.
 *  6. Hard kinds (spot, beam and hybrid heads, profiles) at the front and sides are Key on the key side and Fill on the other.
 *     A fixture within CentreBandDegrees of straight downstage counts as the key side, so a centre front spot keys.
 * A non-finite target counts as GetStageTarget of an empty stage. Entries with a fixture ID below 1 are left out. Of entries sharing an ID, one is kept: the first after ordering by location,
 * so the choice does not depend on the input order either.
 */
namespace StageLightingRoles
{
	/** Fixtures more than this far round from the front (degrees of azimuth) light from behind. */
	inline constexpr double BackAzimuthDegrees = 110.0;
	/** Fixtures at least this high above the target (degrees of elevation) are top light. */
	inline constexpr double OverheadElevationDegrees = 65.0;
	/** Fixtures within this many degrees of straight downstage count as the key side. */
	inline constexpr double CentreBandDegrees = 15.0;

	/** Strobe, Laser, Blinder and PixelBar: fixtures for effects rather than for lighting the performers. */
	MODULARSCENEBUILDER_API bool IsEffectKind(EStageFixtureKind Kind);

	/** MovingHeadWash, LEDPar and Fresnel: soft-edged beams that cover rather than pick out. */
	MODULARSCENEBUILDER_API bool IsSoftKind(EStageFixtureKind Kind);

	/**
	 * The target the roles are judged from when nothing is tracked: the performers, StageRigFocus::FocusHeight above the centre of
	 * the performance area's top (UStageSessionSubsystem::GetPerformanceArea). (0, 0, FocusHeight) when the area is not valid
	 * (no deck), the stage origin where an empty level's performers stand.
	 */
	MODULARSCENEBUILDER_API FVector GetStageTarget(const FBox& PerformanceArea);

	/** The role of one fixture under the rules above. */
	MODULARSCENEBUILDER_API FStageRoleAssignment AssignOne(const FStageRoleFixture& Fixture, const FStageRoleContext& Context);

	/** The roles of a rig, one per fixture ID, sorted by ID. Empty for an empty rig. */
	MODULARSCENEBUILDER_API TArray<FStageRoleAssignment> Assign(TConstArrayView<FStageRoleFixture> Fixtures, const FStageRoleContext& Context);
}
