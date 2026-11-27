// Copyright Epic Games, Inc. All Rights Reserved.

#include "Placement/StageRigFocus.h"

#include "Data/LightingFixtureData.h"
#include "Math/RotationMatrix.h"

namespace StageRigFocus
{
	namespace
	{
		/** A fixture hung with no aim: upside down, beam straight down. */
		const FRotator PlainHang(0.0, 0.0, 180.0);
	}

	bool IsFocusedAtStage(const UBaseItemData* Item)
	{
		const ULightingFixtureData* Fixture = Cast<ULightingFixtureData>(Item);
		if (!Fixture || Fixture->bHasPanTilt)
		{
			return false;
		}
		switch (Fixture->FixtureKind)
		{
		case EStageFixtureKind::LEDPar:
		case EStageFixtureKind::Profile:
		case EStageFixtureKind::Fresnel:
			return true;
		default:
			return false;
		}
	}

	bool IsAimedAtAudience(const UBaseItemData* Item)
	{
		const ULightingFixtureData* Fixture = Cast<ULightingFixtureData>(Item);
		return Fixture && !Fixture->bHasPanTilt && Fixture->FixtureKind == EStageFixtureKind::Blinder;
	}

	FVector FindAudiencePoint(const FVector& Spot, const FBox& Area)
	{
		const double FrontEdge = Area.IsValid ? FMath::Min(Area.Min.X, Spot.X) : Spot.X;
		return FVector(FrontEdge - AudienceThrow, Spot.Y, AudienceEyeHeight);
	}

	TOptional<FVector> FindFocusPoint(const FVector& Spot, const FBox& Area)
	{
		if (!Area.IsValid)
		{
			return {};
		}
		const FVector Focus(Area.GetCenter().X, FMath::Clamp(Spot.Y, Area.Min.Y, Area.Max.Y), Area.Max.Z + FocusHeight);
		if (Spot.Z <= Focus.Z)
		{
			return {};
		}
		return Focus;
	}

	FRotator AimHungFixture(const FVector& Spot, const FVector& Target)
	{
		const FVector Beam = (Target - Spot).GetSafeNormal();
		// Only aims downwards: level or upward beams would make world X a poor reference, and a hung fixture never points up.
		if (Beam.Z >= -UE_KINDA_SMALL_NUMBER)
		{
			return PlainHang;
		}
		// Z along the beam, X as close to world X as the beam allows: straight down gives exactly the plain hung axes.
		return FRotationMatrix::MakeFromZX(Beam, FVector::ForwardVector).Rotator();
	}

	FHungFocus FocusHungFixture(const UBaseItemData* Item, const FVector& Spot, const FBox& Area)
	{
		FHungFocus Result;
		Result.Rotation = PlainHang;
		TOptional<FVector> Target;
		EHungAim Aim = EHungAim::Straight;
		if (IsFocusedAtStage(Item))
		{
			Target = FindFocusPoint(Spot, Area);
			Aim = EHungAim::Stage;
		}
		else if (IsAimedAtAudience(Item))
		{
			Target = FindAudiencePoint(Spot, Area);
			Aim = EHungAim::Audience;
		}
		// AimHungFixture never aims up; a fixture hung below its target keeps the plain hang and says so.
		if (Target.IsSet() && Target->Z < Spot.Z)
		{
			Result.Rotation = AimHungFixture(Spot, *Target);
			Result.Aim = Aim;
		}
		return Result;
	}

	FRotator HungRotation(const UBaseItemData* Item, const FVector& Spot, const FBox& Area)
	{
		return FocusHungFixture(Item, Spot, Area).Rotation;
	}
}
