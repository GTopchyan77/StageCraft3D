// Copyright Epic Games, Inc. All Rights Reserved.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Actors/LightingFixtureActor.h"
#include "Data/LightingFixtureData.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Data/StageParameterTypes.h"
#include "Subsystems/StageFixtureMotionSubsystem.h"

namespace StageFixtureMotionWorldTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;

	struct FScopedWorld
	{
		UWorld* World = nullptr;

		FScopedWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("StageFixtureMotionTestWorld"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			World->GetWorldSettings()->NotifyBeginPlay();
		}

		~FScopedWorld()
		{
			World->BeginTearingDown();
			World->EndPlay(EEndPlayReason::Quit);
			World->DestroyWorld(false);
			GEngine->DestroyWorldContext(World);
		}

		ALightingFixtureActor* Spawn(ULightingFixtureData* Data) const
		{
			ALightingFixtureActor* Fixture = World->SpawnActorDeferred<ALightingFixtureActor>(ALightingFixtureActor::StaticClass(), FTransform::Identity);
			Fixture->InitializeFromItemData(Data);
			Fixture->FinishSpawning(FTransform::Identity);
			return Fixture;
		}
	};

	ULightingFixtureData* MakeMover(float Speed = -1.f)
	{
		ULightingFixtureData* Data = NewObject<ULightingFixtureData>(GetTransientPackage());
		Data->bHasPanTilt = true;
		Data->FixtureKind = EStageFixtureKind::MovingHeadSpot;
		Data->PanSpeedDegPerSec = Speed;
		Data->TiltSpeedDegPerSec = Speed;
		return Data;
	}

	void Run(UStageFixtureMotionSubsystem& Motion, double Seconds, float Step = 1.f / 60.f)
	{
		for (double Time = 0.0; Time < Seconds && Motion.GetTravellingCount() > 0; Time += Step)
		{
			Motion.Tick(Step);
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageFixtureMotionWorldTest, "StageCraft.Show.FixtureMotion", StageFixtureMotionWorldTests::Flags)

bool FStageFixtureMotionWorldTest::RunTest(const FString& Parameters)
{
	using namespace StageFixtureMotionWorldTests;
	const FGameplayTag Pan = StageCraftTags::Attribute_Pan;
	const FGameplayTag Tilt = StageCraftTags::Attribute_Tilt;

	FScopedWorld Scope;
	UStageFixtureMotionSubsystem* Motion = Scope.World->GetSubsystem<UStageFixtureMotionSubsystem>();
	ALightingFixtureActor* Mover = Scope.Spawn(MakeMover());
	if (!TestNotNull(TEXT("Motion subsystem"), Motion) || !TestNotNull(TEXT("Mover"), Mover))
	{
		return false;
	}

	TestEqual(TEXT("BeginPlay registers the head"), Motion->GetHeadCount(), 1);
	TestFalse(TEXT("At rest after spawn"), Mover->IsHeadTravelling());
	const FVector2D Start = Mover->GetPhysicalPanTilt();
	TestTrue(TEXT("Spawned head sits on its attributes"), Start.Equals(FVector2D(Mover->GetAttribute(Pan), Mover->GetAttribute(Tilt))));

	const float PanTarget = float(Start.X) + 90.f;
	const float TiltTarget = float(Start.Y) + 30.f;
	TestTrue(TEXT("Set pan"), Mover->SetAttribute(Pan, PanTarget));
	TestTrue(TEXT("Set tilt"), Mover->SetAttribute(Tilt, TiltTarget));
	TestEqual(TEXT("The attribute is the commanded value at once"), Mover->GetAttribute(Pan), PanTarget);
	TestTrue(TEXT("The physical head has not moved yet"), Mover->GetPhysicalPanTilt().Equals(Start));
	TestTrue(TEXT("The head travels"), Mover->IsHeadTravelling() && Motion->GetTravellingCount() == 1);

	Motion->Tick(0.1f);
	const FVector2D Mid = Mover->GetPhysicalPanTilt();
	TestTrue(TEXT("One tick moves the head part of the way"), Mid.X > Start.X && Mid.X < PanTarget && Mid.Y > Start.Y && Mid.Y < TiltTarget);

	Run(*Motion, 5.0);
	TestFalse(TEXT("The head settles"), Mover->IsHeadTravelling());
	TestEqual(TEXT("The subsystem is idle"), Motion->GetTravellingCount(), 0);
	TestTrue(TEXT("The head arrives on its commanded angles"), Mover->GetPhysicalPanTilt().Equals(FVector2D(PanTarget, TiltTarget), 1e-6));

	TestTrue(TEXT("Command back"), Mover->SetAttribute(Pan, float(Start.X)));
	TestTrue(TEXT("Travelling again"), Mover->IsHeadTravelling());
	Mover->InitializeFromItemData(Mover->GetFixtureData());
	TestFalse(TEXT("Re-applying item data snaps the head"), Mover->IsHeadTravelling());
	TestTrue(TEXT("... onto its commanded angles"), Mover->GetPhysicalPanTilt().Equals(FVector2D(Mover->GetAttribute(Pan), Mover->GetAttribute(Tilt))));

	ALightingFixtureActor* Instant = Scope.Spawn(MakeMover(0.f));
	if (TestNotNull(TEXT("Instant"), Instant))
	{
		TestEqual(TEXT("Both heads registered"), Motion->GetHeadCount(), 2);
		const float InstantTarget = Instant->GetAttribute(Pan) + 45.f;
		Instant->SetAttribute(Pan, InstantTarget);
		TestFalse(TEXT("Speed 0 does not travel"), Instant->IsHeadTravelling());
		TestEqual(TEXT("Speed 0 snaps the pivots"), Instant->GetPhysicalPanTilt().X, double(InstantTarget));

		ULightingFixtureData* Par = NewObject<ULightingFixtureData>(GetTransientPackage());
		Par->bHasPanTilt = false;
		Instant->InitializeFromItemData(Par);
		TestEqual(TEXT("A model without pan and tilt leaves the motion subsystem"), Motion->GetHeadCount(), 1);
	}

	Mover->SetAttribute(Pan, Mover->GetAttribute(Pan) + 60.f);
	TestTrue(TEXT("Travelling before destroy"), Motion->GetTravellingCount() == 1);
	Mover->Destroy();
	TestEqual(TEXT("EndPlay unregisters the head"), Motion->GetHeadCount(), 0);
	TestEqual(TEXT("... and stops its travel"), Motion->GetTravellingCount(), 0);
	return true;
}

#endif
