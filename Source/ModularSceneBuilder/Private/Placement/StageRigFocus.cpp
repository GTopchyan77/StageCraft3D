// Copyright Epic Games, Inc. All Rights Reserved.

#include "Placement/StageRigFocus.h"

#include "Data/LightingFixtureData.h"
#include "Data/StageParameterTypes.h"
#include "Math/RotationMatrix.h"

namespace StageRigFocus
{
	namespace
	{
		/** A fixture hung with no aim: upside down, beam straight down. */
		const FRotator PlainHang(0.0, 0.0, 180.0);

		/** The performers' point for Spot over a valid Area (FindFocusPoint's rule without its "only from above"). */
		FVector MakeFocusPoint(const FVector& Spot, const FBox& Area)
		{
			return FVector(Area.GetCenter().X, FMath::Clamp(Spot.Y, Area.Min.Y, Area.Max.Y), Area.Max.Z + FocusHeight);
		}

		/** The pivot a moving head's beam leaves from: where it aims from, not the body's origin. */
		FVector GetBeamPivot(const ULightingFixtureData& Fixture, const FVector& Location, const FQuat& Rotation)
		{
			return Location + Rotation.RotateVector(Fixture.PanPivotOffset + Fixture.TiltPivotOffset);
		}

		/** Pan and tilt within Fixture's ranges that point its beam from Pivot at Target (the nearest reachable aim); unset at Target itself. */
		TOptional<FVector2D> SolvePanTiltOnto(const ULightingFixtureData& Fixture, const FVector& Pivot, const FQuat& Rotation, const FVector& Target)
		{
			if ((Target - Pivot).IsNearlyZero(1.0))
			{
				return {};
			}
			float PanMin = 0.f;
			float PanMax = 0.f;
			float TiltMin = 0.f;
			float TiltMax = 0.f;
			Fixture.GetAttributeRange(StageCraftTags::Attribute_Pan, PanMin, PanMax);
			Fixture.GetAttributeRange(StageCraftTags::Attribute_Tilt, TiltMin, TiltMax);
			bool bClamped = false;
			return SolvePanTilt(Rotation.UnrotateVector(Target - Pivot), FVector2D(PanMin, PanMax), FVector2D(TiltMin, TiltMax), bClamped);
		}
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

	bool IsHomedAtStage(const UBaseItemData* Item)
	{
		const ULightingFixtureData* Fixture = Cast<ULightingFixtureData>(Item);
		float Min = 0.f;
		float Max = 0.f;
		return Fixture && Fixture->bHasPanTilt && Fixture->GetAttributeRange(StageCraftTags::Attribute_Pan, Min, Max)
			&& Fixture->GetAttributeRange(StageCraftTags::Attribute_Tilt, Min, Max);
	}

	FVector BeamDirection(double Pan, double Tilt)
	{
		return FRotator(0.0, Pan, 0.0).RotateVector(FRotator(Tilt, 0.0, 0.0).RotateVector(FVector::UpVector));
	}

	FVector2D SolvePanTilt(const FVector& LocalDirection, const FVector2D& PanRange, const FVector2D& TiltRange, bool& bClamped)
	{
		bClamped = false;
		const FVector Direction = LocalDirection.GetSafeNormal();
		if (Direction.IsNearlyZero())
		{
			return FVector2D::ZeroVector;
		}
		// BeamDirection = (-sin T cos P, -sin T sin P, cos T).
		const double Tilt = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Direction.Z, -1.0, 1.0)));
		const double Pan = FVector2D(Direction.X, Direction.Y).IsNearlyZero(1e-9) ? 0.0 : FMath::RadiansToDegrees(FMath::Atan2(-Direction.Y, -Direction.X));

		const auto Outside = [](double Value, const FVector2D& Range)
		{
			return Value < Range.X ? Range.X - Value : (Value > Range.Y ? Value - Range.Y : 0.0);
		};
		FVector2D Best = FVector2D::ZeroVector;
		double BestOutside = TNumericLimits<double>::Max();
		double BestMovement = TNumericLimits<double>::Max();
		const double Solutions[2][2] = { { Pan, Tilt }, { Pan + 180.0, -Tilt } };
		for (const double (&Solution)[2] : Solutions)
		{
			for (int32 Turn = -3; Turn <= 3; ++Turn)
			{
				const FVector2D Candidate(Solution[0] + 360.0 * Turn, Solution[1]);
				const double Out = Outside(Candidate.X, PanRange) + Outside(Candidate.Y, TiltRange);
				const double Movement = FMath::Abs(Candidate.X) + FMath::Abs(Candidate.Y);
				if (Out < BestOutside - 1e-9 || (FMath::IsNearlyEqual(Out, BestOutside, 1e-9) && Movement < BestMovement))
				{
					Best = Candidate;
					BestOutside = Out;
					BestMovement = Movement;
				}
			}
		}
		if (BestOutside > 1e-6)
		{
			bClamped = true;
			Best.X = FMath::Clamp(Best.X, PanRange.X, PanRange.Y);
			Best.Y = FMath::Clamp(Best.Y, TiltRange.X, TiltRange.Y);
		}
		return Best;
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
		const FVector Focus = MakeFocusPoint(Spot, Area);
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

	TOptional<FVector2D> SolveStageAim(const UBaseItemData& Item, const FVector& Location, const FQuat& Rotation, const FBox& Area)
	{
		const ULightingFixtureData* Data = Cast<ULightingFixtureData>(&Item);
		if (!Data || !Data->bHasPanTilt)
		{
			return {};
		}
		const ULightingFixtureData& Fixture = *Data;
		// From where the beam leaves the head (the pivots), not the body's origin: on a 30 cm head that is the difference between
		// lighting the singer and the floor in front of them.
		const FVector Pivot = GetBeamPivot(Fixture, Location, Rotation);
		if (!Area.IsValid)
		{
			return {};
		}
		// Unlike a fixed light, a moving head may aim up: one on the floor in front of the stage lights the performers too.
		return SolvePanTiltOnto(Fixture, Pivot, Rotation, MakeFocusPoint(Pivot, Area));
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
		else if (IsHomedAtStage(Item))
		{
			// The body stays square to the truss, as a moving head is clamped; pan and tilt aim the beam.
			Result.HomePanTilt = SolveStageAim(*Item, Spot, PlainHang.Quaternion(), Area);
			Result.Aim = Result.HomePanTilt.IsSet() ? EHungAim::Stage : EHungAim::Straight;
			return Result;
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

	TOptional<FQuat> TurnBeamTowards(const FVector& Location, const FQuat& Rotation, const FVector& Target)
	{
		const FVector Wanted = (Target - Location).GetSafeNormal();
		if (Wanted.IsNearlyZero())
		{
			return {};
		}
		// The smallest turn keeps whatever the body was turned to about its beam (a par on a side truss stays square to that truss).
		const FVector Beam = Rotation.RotateVector(FVector::UpVector);
		return (FQuat::FindBetweenNormals(Beam, Wanted) * Rotation).GetNormalized();
	}

	FPlacedAim AimPlacedFixture(const UBaseItemData* Item, const FVector& Location, const FQuat& Rotation, const FBox& Area, EPlacedAim Aim)
	{
		FPlacedAim Result;
		const ULightingFixtureData* Fixture = Cast<ULightingFixtureData>(Item);
		if (!Fixture)
		{
			return Result;
		}
		if (Aim == EPlacedAim::Stage)
		{
			if (IsHomedAtStage(Fixture))
			{
				Result.HomePanTilt = SolveStageAim(*Fixture, Location, Rotation, Area);
			}
			else if (IsFocusedAtStage(Fixture) && Area.IsValid)
			{
				// From below too: unlike hanging (FindFocusPoint), a par someone stood on the floor at FOH is asked to light the stage.
				Result.Rotation = TurnBeamTowards(Location, Rotation, MakeFocusPoint(Location, Area));
			}
			return Result;
		}
		if (IsHomedAtStage(Fixture))
		{
			const FVector Pivot = GetBeamPivot(*Fixture, Location, Rotation);
			Result.HomePanTilt = SolvePanTiltOnto(*Fixture, Pivot, Rotation, FindAudiencePoint(Pivot, Area));
		}
		else
		{
			Result.Rotation = TurnBeamTowards(Location, Rotation, FindAudiencePoint(Location, Area));
		}
		return Result;
	}
}
