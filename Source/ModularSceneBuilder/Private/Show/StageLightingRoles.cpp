// Copyright Epic Games, Inc. All Rights Reserved.

#include "Show/StageLightingRoles.h"

#include "Algo/StableSort.h"
#include "Placement/StageRigFocus.h"

namespace StageLightingRolesPrivate
{
	bool IsFiniteVector(const FVector& Vector)
	{
		return FMath::IsFinite(Vector.X) && FMath::IsFinite(Vector.Y) && FMath::IsFinite(Vector.Z);
	}

	bool PrecedesInOrder(const FStageRoleFixture& A, const FStageRoleFixture& B)
	{
		if (A.FixtureId != B.FixtureId)
		{
			return A.FixtureId < B.FixtureId;
		}
		const bool bFiniteA = IsFiniteVector(A.Location);
		const bool bFiniteB = IsFiniteVector(B.Location);
		if (bFiniteA != bFiniteB)
		{
			return bFiniteA;
		}
		if (!bFiniteA)
		{
			return false;
		}
		if (A.Location.X != B.Location.X)
		{
			return A.Location.X < B.Location.X;
		}
		if (A.Location.Y != B.Location.Y)
		{
			return A.Location.Y < B.Location.Y;
		}
		return A.Location.Z < B.Location.Z;
	}
}

bool StageLightingRoles::IsEffectKind(EStageFixtureKind Kind)
{
	return Kind == EStageFixtureKind::Strobe || Kind == EStageFixtureKind::Laser || Kind == EStageFixtureKind::Blinder
		|| Kind == EStageFixtureKind::PixelBar;
}

bool StageLightingRoles::IsSoftKind(EStageFixtureKind Kind)
{
	return Kind == EStageFixtureKind::MovingHeadWash || Kind == EStageFixtureKind::LEDPar || Kind == EStageFixtureKind::Fresnel;
}

FVector StageLightingRoles::GetStageTarget(const FBox& PerformanceArea)
{
	if (!PerformanceArea.IsValid || !StageLightingRolesPrivate::IsFiniteVector(PerformanceArea.Min) || !StageLightingRolesPrivate::IsFiniteVector(PerformanceArea.Max))
	{
		return FVector(0.0, 0.0, StageRigFocus::FocusHeight);
	}
	const FVector Centre = PerformanceArea.GetCenter();
	return FVector(Centre.X, Centre.Y, PerformanceArea.Max.Z + StageRigFocus::FocusHeight);
}

FStageRoleAssignment StageLightingRoles::AssignOne(const FStageRoleFixture& Fixture, const FStageRoleContext& Context)
{
	using namespace StageLightingRolesPrivate;
	FStageRoleAssignment Result;
	Result.FixtureId = Fixture.FixtureId;

	if (!IsFiniteVector(Fixture.Location))
	{
		Result.Role = IsEffectKind(Fixture.Kind) ? EStageLightingRole::Accent : EStageLightingRole::Wash;
		return Result;
	}

	const FVector Target = IsFiniteVector(Context.Target) ? Context.Target : GetStageTarget(FBox(ForceInit));
	const FVector Offset = Fixture.Location - Target;
	const double Horizontal = FMath::Sqrt(Offset.X * Offset.X + Offset.Y * Offset.Y);
	Result.AzimuthDegrees = Horizontal > UE_DOUBLE_KINDA_SMALL_NUMBER ? FMath::RadiansToDegrees(FMath::Atan2(Offset.Y, -Offset.X)) : 0.0;
	Result.ElevationDegrees = FMath::RadiansToDegrees(FMath::Atan2(Offset.Z, Horizontal));

	if (IsEffectKind(Fixture.Kind))
	{
		Result.Role = EStageLightingRole::Accent;
		return Result;
	}
	if (Result.ElevationDegrees >= OverheadElevationDegrees)
	{
		Result.Role = EStageLightingRole::Wash;
		return Result;
	}
	if (FMath::Abs(Result.AzimuthDegrees) > BackAzimuthDegrees)
	{
		Result.Role = EStageLightingRole::Back;
		return Result;
	}
	if (IsSoftKind(Fixture.Kind))
	{
		Result.Role = EStageLightingRole::Wash;
		return Result;
	}
	const double KeySign = Context.KeySide == EStageKeySide::StageLeft ? 1.0 : -1.0;
	Result.Role = Result.AzimuthDegrees * KeySign >= -CentreBandDegrees ? EStageLightingRole::Key : EStageLightingRole::Fill;
	return Result;
}

TArray<FStageRoleAssignment> StageLightingRoles::Assign(TConstArrayView<FStageRoleFixture> Fixtures, const FStageRoleContext& Context)
{
	TArray<FStageRoleFixture> Ordered;
	Ordered.Reserve(Fixtures.Num());
	for (const FStageRoleFixture& Fixture : Fixtures)
	{
		if (Fixture.FixtureId >= 1)
		{
			Ordered.Add(Fixture);
		}
	}
	Algo::StableSort(Ordered, &StageLightingRolesPrivate::PrecedesInOrder);

	TArray<FStageRoleAssignment> Result;
	Result.Reserve(Ordered.Num());
	for (const FStageRoleFixture& Fixture : Ordered)
	{
		if (Result.Num() > 0 && Result.Last().FixtureId == Fixture.FixtureId)
		{
			continue;
		}
		Result.Add(AssignOne(Fixture, Context));
	}
	return Result;
}
