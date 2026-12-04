// Copyright Epic Games, Inc. All Rights Reserved.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/Reverse.h"
#include "Misc/AutomationTest.h"
#include "Placement/StageRigFocus.h"
#include "Show/StageLightingRoles.h"

namespace StageLightingRolesTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;

	const FVector Target(0.0, 0.0, 150.0);

	FStageRoleFixture Make(int32 Id, EStageFixtureKind Kind, const FVector& Location)
	{
		FStageRoleFixture Fixture;
		Fixture.FixtureId = Id;
		Fixture.Kind = Kind;
		Fixture.Location = Location;
		return Fixture;
	}

	FVector AtAngles(double AzimuthDegrees, double ElevationDegrees, double Distance = 1000.0)
	{
		const double Azimuth = FMath::DegreesToRadians(AzimuthDegrees);
		const double Elevation = FMath::DegreesToRadians(ElevationDegrees);
		const double Horizontal = Distance * FMath::Cos(Elevation);
		return Target + FVector(-Horizontal * FMath::Cos(Azimuth), Horizontal * FMath::Sin(Azimuth), Distance * FMath::Sin(Elevation));
	}

	TArray<FStageRoleFixture> MakeRig()
	{
		using EKind = EStageFixtureKind;
		const double Inf = TNumericLimits<double>::Max() * 2.0;
		return {
			Make(1, EKind::MovingHeadSpot, FVector(-600.0, 300.0, 750.0)),
			Make(2, EKind::MovingHeadSpot, FVector(-600.0, -300.0, 750.0)),
			Make(3, EKind::Profile, FVector(-600.0, 0.0, 750.0)),
			Make(4, EKind::Profile, FVector(-600.0, -100.0, 750.0)),
			Make(5, EKind::MovingHeadWash, FVector(-600.0, -300.0, 750.0)),
			Make(6, EKind::LEDPar, FVector(-600.0, 300.0, 750.0)),
			Make(7, EKind::MovingHeadSpot, FVector(600.0, 200.0, 750.0)),
			Make(8, EKind::MovingHeadWash, FVector(600.0, -200.0, 750.0)),
			Make(9, EKind::MovingHeadBeam, FVector(50.0, 0.0, 750.0)),
			Make(10, EKind::Strobe, FVector(-600.0, 0.0, 750.0)),
			Make(11, EKind::Blinder, FVector(-600.0, 0.0, 750.0)),
			Make(12, EKind::Laser, FVector(600.0, 0.0, 750.0)),
			Make(13, EKind::PixelBar, FVector(600.0, 0.0, 300.0)),
			Make(14, EKind::MovingHeadHybrid, FVector(0.0, 600.0, 300.0)),
			Make(15, EKind::MovingHeadHybrid, FVector(0.0, -600.0, 300.0)),
			Make(16, EKind::Fresnel, FVector(0.0, 600.0, 300.0)),
			Make(17, EKind::MovingHeadBeam, FVector(Inf, 0.0, 0.0)),
			Make(18, EKind::Strobe, FVector(0.0, Inf, 0.0)),
		};
	}

	FString Describe(const TArray<FStageRoleAssignment>& Roles)
	{
		FString Text;
		for (const FStageRoleAssignment& Role : Roles)
		{
			Text += FString::Printf(TEXT("%d:%s "), Role.FixtureId, *UEnum::GetValueAsString(Role.Role));
		}
		return Text;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageLightingRolesTest, "StageCraft.Show.LightingRoles", StageLightingRolesTests::Flags)

bool FStageLightingRolesTest::RunTest(const FString& Parameters)
{
	using namespace StageLightingRolesTests;
	using ERole = EStageLightingRole;

	FStageRoleContext Context;
	Context.Target = Target;
	const TArray<FStageRoleFixture> Rig = MakeRig();
	const TArray<FStageRoleAssignment> Roles = StageLightingRoles::Assign(Rig, Context);

	const ERole Expected[] = {
		ERole::Key, ERole::Fill, ERole::Key, ERole::Key, ERole::Wash, ERole::Wash, ERole::Back, ERole::Back, ERole::Wash,
		ERole::Accent, ERole::Accent, ERole::Accent, ERole::Accent, ERole::Key, ERole::Fill, ERole::Wash, ERole::Wash, ERole::Accent };
	if (TestEqual(TEXT("One role per fixture"), Roles.Num(), int32(UE_ARRAY_COUNT(Expected))))
	{
		for (int32 Index = 0; Index < Roles.Num(); ++Index)
		{
			TestEqual(FString::Printf(TEXT("Fixture %d ID"), Index + 1), Roles[Index].FixtureId, Index + 1);
			TestTrue(FString::Printf(TEXT("Fixture %d is %s (%s)"), Index + 1, *UEnum::GetValueAsString(Expected[Index]), *Describe(Roles)),
				Roles[Index].Role == Expected[Index]);
		}
		TestEqual(TEXT("Front right spot azimuth"), Roles[0].AzimuthDegrees, FMath::RadiansToDegrees(FMath::Atan2(300.0, 600.0)), 1e-9);
		TestEqual(TEXT("Back spot is behind"), Roles[6].AzimuthDegrees, FMath::RadiansToDegrees(FMath::Atan2(200.0, -600.0)), 1e-9);
		TestEqual(TEXT("Front spot elevation"), Roles[0].ElevationDegrees, FMath::RadiansToDegrees(FMath::Atan2(600.0, FMath::Sqrt(600.0 * 600.0 + 300.0 * 300.0))), 1e-9);
	}

	FStageRoleContext Right = Context;
	Right.KeySide = EStageKeySide::StageRight;
	const TArray<FStageRoleAssignment> Flipped = StageLightingRoles::Assign(Rig, Right);
	if (Flipped.Num() == Roles.Num())
	{
		TestTrue(TEXT("Stage right keys from -Y"), Flipped[0].Role == ERole::Fill && Flipped[1].Role == ERole::Key);
		TestTrue(TEXT("The centre band keys on either side"), Flipped[2].Role == ERole::Key && Flipped[3].Role == ERole::Key);
		TestTrue(TEXT("Side heads swap too"), Flipped[13].Role == ERole::Fill && Flipped[14].Role == ERole::Key);
		TestTrue(TEXT("Other roles do not depend on the key side"), Flipped[6].Role == ERole::Back && Flipped[8].Role == ERole::Wash && Flipped[9].Role == ERole::Accent);
	}

	const auto RoleAt = [&Context](EStageFixtureKind Kind, double Azimuth, double Elevation)
	{
		FStageRoleFixture Fixture;
		Fixture.FixtureId = 1;
		Fixture.Kind = Kind;
		Fixture.Location = AtAngles(Azimuth, Elevation);
		return StageLightingRoles::AssignOne(Fixture, Context).Role;
	};
	TestTrue(TEXT("109 degrees round is still front or side"), RoleAt(EStageFixtureKind::MovingHeadSpot, 109.0, 30.0) == ERole::Key);
	TestTrue(TEXT("111 degrees round is back"), RoleAt(EStageFixtureKind::MovingHeadSpot, 111.0, 30.0) == ERole::Back);
	TestTrue(TEXT("-111 degrees round is back"), RoleAt(EStageFixtureKind::MovingHeadSpot, -111.0, 30.0) == ERole::Back);
	TestTrue(TEXT("64 degrees up is not overhead"), RoleAt(EStageFixtureKind::MovingHeadSpot, -40.0, 64.0) == ERole::Fill);
	TestTrue(TEXT("66 degrees up is overhead"), RoleAt(EStageFixtureKind::MovingHeadSpot, -40.0, 66.0) == ERole::Wash);
	TestTrue(TEXT("Overhead wins over back"), RoleAt(EStageFixtureKind::MovingHeadSpot, 170.0, 70.0) == ERole::Wash);
	TestTrue(TEXT("Back wins over soft"), RoleAt(EStageFixtureKind::LEDPar, 170.0, 30.0) == ERole::Back);
	TestTrue(TEXT("-14 degrees is in the centre band"), RoleAt(EStageFixtureKind::Profile, -14.0, 30.0) == ERole::Key);
	TestTrue(TEXT("-16 degrees is the fill side"), RoleAt(EStageFixtureKind::Profile, -16.0, 30.0) == ERole::Fill);
	TestTrue(TEXT("A floor uplight in front is still front light"), RoleAt(EStageFixtureKind::MovingHeadSpot, 30.0, -10.0) == ERole::Key);
	TestTrue(TEXT("Straight above the target is overhead"), RoleAt(EStageFixtureKind::MovingHeadSpot, 0.0, 90.0) == ERole::Wash);

	TArray<FStageRoleFixture> Reversed = Rig;
	Algo::Reverse(Reversed);
	TArray<FStageRoleFixture> Shuffled;
	for (const int32 Index : { 7, 2, 16, 0, 11, 4, 9, 13, 1, 17, 6, 3, 15, 8, 12, 5, 10, 14 })
	{
		Shuffled.Add(Rig[Index]);
	}
	TestEqual(TEXT("The shuffle keeps every fixture"), Shuffled.Num(), Rig.Num());
	TestEqual(TEXT("The input order does not matter (reversed)"), Describe(StageLightingRoles::Assign(Reversed, Context)), Describe(Roles));
	TestEqual(TEXT("The input order does not matter (shuffled)"), Describe(StageLightingRoles::Assign(Shuffled, Context)), Describe(Roles));

	TArray<FStageRoleFixture> Duplicates = {
		Make(5, EStageFixtureKind::MovingHeadSpot, FVector(-600.0, 300.0, 750.0)),
		Make(5, EStageFixtureKind::MovingHeadSpot, FVector(-600.0, -300.0, 750.0)),
		Make(0, EStageFixtureKind::MovingHeadSpot, FVector(-600.0, 300.0, 750.0)),
		Make(-3, EStageFixtureKind::MovingHeadSpot, FVector(-600.0, 300.0, 750.0)),
	};
	const TArray<FStageRoleAssignment> FromDuplicates = StageLightingRoles::Assign(Duplicates, Context);
	Algo::Reverse(Duplicates);
	const TArray<FStageRoleAssignment> FromReversedDuplicates = StageLightingRoles::Assign(Duplicates, Context);
	TestTrue(TEXT("One entry per ID, IDs below 1 left out"), FromDuplicates.Num() == 1 && FromDuplicates[0].FixtureId == 5);
	TestTrue(TEXT("The kept duplicate does not depend on the input order"), FromDuplicates.Num() == 1 && FromReversedDuplicates.Num() == 1
		&& FromDuplicates[0].Role == ERole::Fill && FromReversedDuplicates[0].Role == ERole::Fill);
	TestEqual(TEXT("An empty rig has no roles"), StageLightingRoles::Assign(TArray<FStageRoleFixture>(), Context).Num(), 0);

	const FBox Area(FVector(-500.0, -800.0, 0.0), FVector(300.0, 400.0, 100.0));
	TestTrue(TEXT("The stage target is above the performance area's centre"),
		StageLightingRoles::GetStageTarget(Area).Equals(FVector(-100.0, -200.0, 100.0 + StageRigFocus::FocusHeight)));
	TestTrue(TEXT("No deck: the stage origin"), StageLightingRoles::GetStageTarget(FBox(ForceInit)).Equals(FVector(0.0, 0.0, StageRigFocus::FocusHeight)));

	FStageRoleContext Broken = Context;
	Broken.Target = FVector(TNumericLimits<double>::Max() * 2.0, 0.0, 0.0);
	TestEqual(TEXT("A non-finite target counts as the empty stage's"), Describe(StageLightingRoles::Assign(Rig, Broken)), Describe(Roles));
	return true;
}

#endif
