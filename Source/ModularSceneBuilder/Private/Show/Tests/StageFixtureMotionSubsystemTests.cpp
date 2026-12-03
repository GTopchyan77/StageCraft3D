#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Subsystems/StageFixtureMotionSubsystem.h"

#include <limits>

namespace StageFixtureMotionSubsystemTests
{
	struct FTestWorld
	{
		UWorld* World = nullptr;

		void Create()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("StageFixtureMotionTestWorld"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			World->GetWorldSettings()->NotifyBeginPlay();
		}

		void Destroy()
		{
			if (World)
			{
				World->BeginTearingDown();
				World->EndPlay(EEndPlayReason::Quit);
				World->DestroyWorld(false);
				GEngine->DestroyWorldContext(World);
				World = nullptr;
			}
		}

		AActor* Spawn() const
		{
			return World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
		}
	};

	FStageHeadLimits MakeLimits(double Speed = 180.0, double Accel = 360.0)
	{
		FStageHeadLimits Limits;
		Limits.Pan = { -270.0, 270.0, Speed, Accel };
		Limits.Tilt = { -135.0, 135.0, Speed, Accel };
		return Limits;
	}

	int32 TickUntilIdle(UStageFixtureMotionSubsystem& Motion, int32 MaxTicks = 10000)
	{
		int32 Ticks = 0;
		while (Motion.GetTravellingCount() > 0 && Ticks < MaxTicks)
		{
			Motion.Tick(1.f / 60.f);
			++Ticks;
		}
		return Ticks;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageFixtureMotionSubsystemTest, "StageCraft.Show.MotionSubsystem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FStageFixtureMotionSubsystemTest::RunTest(const FString& Parameters)
{
	using namespace StageFixtureMotionSubsystemTests;

	AddExpectedError(TEXT("FixtureMotion: refused to register"), EAutomationExpectedErrorFlags::Contains, 2);

	FTestWorld Test;
	Test.Create();
	ON_SCOPE_EXIT { Test.Destroy(); };

	UStageFixtureMotionSubsystem* Motion = Test.World->GetSubsystem<UStageFixtureMotionSubsystem>();
	if (!TestNotNull(TEXT("the subsystem exists in a game world"), Motion))
	{
		return false;
	}
	const auto IsIdle = [Motion]() { return Motion->GetTickableTickType() == ETickableTickType::Never; };

	TestTrue(TEXT("fresh: not in the tick list"), IsIdle());
	TestEqual(TEXT("fresh: no heads"), Motion->GetHeadCount(), 0);

	AActor* A = Test.Spawn();
	AActor* B = Test.Spawn();
	AActor* C = Test.Spawn();
	const FStageHeadLimits Limits = MakeLimits();
	TestTrue(TEXT("register A"), Motion->RegisterHead(*A, Limits, 0.0, 0.0));
	TestTrue(TEXT("register B"), Motion->RegisterHead(*B, Limits, 90.0, 45.0));
	TestTrue(TEXT("register C without a motor"), Motion->RegisterHead(*C, MakeLimits(0.0, 0.0), 0.0, 0.0));
	TestEqual(TEXT("three heads"), Motion->GetHeadCount(), 3);
	TestTrue(TEXT("registered heads rest: still not in the tick list"), IsIdle());
	TestFalse(TEXT("non-finite pose refused"), Motion->RegisterHead(*Test.Spawn(), Limits, std::numeric_limits<double>::quiet_NaN(), 0.0));
	TestEqual(TEXT("refused head not stored"), Motion->GetHeadCount(), 3);

	TestTrue(TEXT("command to the angles it rests on"), Motion->CommandHead(*B, 90.0, 45.0));
	TestTrue(TEXT("same angles: idle"), IsIdle() && Motion->GetTravellingCount() == 0);

	TestTrue(TEXT("command C"), Motion->CommandHead(*C, 120.0, -60.0));
	TestTrue(TEXT("a head without a motor snaps: idle"), IsIdle() && !Motion->IsHeadTravelling(*C));
	TestTrue(TEXT("... and is on its command"), Motion->FindHead(*C)->Pan == 120.0 && Motion->FindHead(*C)->Tilt == -60.0);

	TArray<TObjectKey<AActor>> MovedKeys;
	int32 Broadcasts = 0;
	const FDelegateHandle Handle = Motion->OnHeadsMoved.AddLambda([&MovedKeys, &Broadcasts](TConstArrayView<TObjectKey<AActor>> Moved)
	{
		++Broadcasts;
		for (const TObjectKey<AActor>& Key : Moved)
		{
			MovedKeys.AddUnique(Key);
		}
	});

	TestTrue(TEXT("command A"), Motion->CommandHead(*A, 180.0, 90.0));
	TestTrue(TEXT("travel wakes the subsystem"), Motion->GetTickableTickType() == ETickableTickType::Always);
	TestEqual(TEXT("one head travelling"), Motion->GetTravellingCount(), 1);
	TestTrue(TEXT("A travels"), Motion->IsHeadTravelling(*A));
	TestEqual(TEXT("the command does not move the head"), Motion->FindHead(*A)->Pan, 0.0);
	TestEqual(TEXT("the commanded angle is stored"), Motion->FindHead(*A)->CommandedPan, 180.0);

	Motion->Tick(1.f / 60.f);
	TestTrue(TEXT("a tick moves the travelling head"), Motion->FindHead(*A)->Pan > 0.0);
	TestEqual(TEXT("one broadcast per tick"), Broadcasts, 1);
	TestTrue(TEXT("the broadcast names A only"), MovedKeys.Num() == 1 && MovedKeys[0] == TObjectKey<AActor>(A));
	TestEqual(TEXT("B does not move"), Motion->FindHead(*B)->Pan, 90.0);

	const int32 Ticks = TickUntilIdle(*Motion);
	TestTrue(TEXT("A arrives"), Ticks > 0 && Ticks < 10000);
	TestTrue(TEXT("A on its command"), Motion->FindHead(*A)->Pan == 180.0 && Motion->FindHead(*A)->Tilt == 90.0);
	TestTrue(TEXT("settled: the subsystem leaves the tick list"), IsIdle());
	TestEqual(TEXT("settled: nothing travelling"), Motion->GetTravellingCount(), 0);
	const int32 BroadcastsAtRest = Broadcasts;
	Motion->Tick(1.f / 60.f);
	TestEqual(TEXT("an idle tick broadcasts nothing"), Broadcasts, BroadcastsAtRest);

	Motion->CommandHead(*A, -180.0, 0.0);
	Motion->CommandHead(*B, -90.0, 0.0);
	TestEqual(TEXT("two travelling"), Motion->GetTravellingCount(), 2);
	Motion->Tick(1.f / 60.f);
	TestTrue(TEXT("snap mid-travel"), Motion->SnapHead(*A, 10.0, 10.0));
	TestTrue(TEXT("a snapped head rests on the new angles"), !Motion->IsHeadTravelling(*A) && Motion->FindHead(*A)->Pan == 10.0);
	TestEqual(TEXT("the other head keeps travelling"), Motion->GetTravellingCount(), 1);
	TestFalse(TEXT("still in the tick list"), IsIdle());
	Motion->UnregisterHead(*B);
	TestTrue(TEXT("unregistering the last traveller idles the subsystem"), IsIdle());
	TestNull(TEXT("an unregistered head is gone"), Motion->FindHead(*B));
	Motion->UnregisterHead(*B);
	TestEqual(TEXT("unregister is idempotent"), Motion->GetHeadCount(), 2);
	TestFalse(TEXT("commanding an unknown head fails"), Motion->CommandHead(*B, 0.0, 0.0));
	TestFalse(TEXT("snapping an unknown head fails"), Motion->SnapHead(*B, 0.0, 0.0));
	TestFalse(TEXT("new limits for an unknown head fail"), Motion->SetHeadLimits(*B, Limits));

	Motion->CommandHead(*A, 200.0, 0.0);
	for (int32 Frame = 0; Frame < 30; ++Frame)
	{
		Motion->Tick(1.f / 60.f);
	}
	FStageHeadLimits Narrow = Limits;
	Narrow.Pan.MinDegrees = -45.0;
	Narrow.Pan.MaxDegrees = 45.0;
	TestTrue(TEXT("new limits"), Motion->SetHeadLimits(*A, Narrow));
	TestTrue(TEXT("new limits clamp the travelling head"), Motion->FindHead(*A)->Pan <= 45.0 && Motion->FindHead(*A)->CommandedPan == 45.0);
	TickUntilIdle(*Motion);
	TestTrue(TEXT("new limits: settles inside them"), IsIdle() && Motion->FindHead(*A)->Pan == 45.0);

	TestTrue(TEXT("re-register A"), Motion->RegisterHead(*A, Limits, -100.0, 20.0));
	TestEqual(TEXT("re-registering does not add a head"), Motion->GetHeadCount(), 2);
	TestTrue(TEXT("re-registering rests on the new angles"), Motion->FindHead(*A)->Pan == -100.0 && IsIdle());

	AActor* D = Test.Spawn();
	Motion->RegisterHead(*D, Limits, 0.0, 0.0);
	Motion->CommandHead(*D, 100.0, 0.0);
	TestFalse(TEXT("destroyed owner: travelling first"), IsIdle());
	D->Destroy();
	Motion->Tick(1.f / 60.f);
	TestEqual(TEXT("destroyed owner: dropped on the next tick"), Motion->GetHeadCount(), 2);
	TestTrue(TEXT("destroyed owner: idle again"), IsIdle());

	Motion->OnHeadsMoved.Remove(Handle);
	bool bListenerRan = false;
	const FDelegateHandle Reentrant = Motion->OnHeadsMoved.AddLambda([Motion, A, C, &bListenerRan](TConstArrayView<TObjectKey<AActor>> Moved)
	{
		if (!bListenerRan)
		{
			bListenerRan = true;
			Motion->UnregisterHead(*A);
			Motion->RegisterHead(*C, MakeLimits(), 0.0, 0.0);
			Motion->CommandHead(*C, 50.0, 0.0);
		}
	});
	Motion->CommandHead(*A, 100.0, 0.0);
	Motion->Tick(1.f / 60.f);
	TestTrue(TEXT("re-entrant listener ran"), bListenerRan);
	TestNull(TEXT("re-entrant: the listener unregistered A"), Motion->FindHead(*A));
	TestTrue(TEXT("re-entrant: the head it commanded travels"), Motion->IsHeadTravelling(*C) && Motion->GetTravellingCount() == 1);
	TickUntilIdle(*Motion);
	TestTrue(TEXT("re-entrant: settles"), IsIdle() && Motion->FindHead(*C)->Pan == 50.0);
	Motion->OnHeadsMoved.Remove(Reentrant);

	{
		const int32 Before = Motion->GetHeadCount();
		TArray<AActor*> Many;
		for (int32 Index = Before; Index < UStageFixtureMotionSubsystem::MaxHeads; ++Index)
		{
			AActor* Actor = Test.Spawn();
			Many.Add(Actor);
			Motion->RegisterHead(*Actor, Limits, 0.0, 0.0);
		}
		TestEqual(TEXT("bound: filled to MaxHeads"), Motion->GetHeadCount(), UStageFixtureMotionSubsystem::MaxHeads);
		TestFalse(TEXT("bound: one more is refused"), Motion->RegisterHead(*Test.Spawn(), Limits, 0.0, 0.0));
		TestEqual(TEXT("bound: still MaxHeads"), Motion->GetHeadCount(), UStageFixtureMotionSubsystem::MaxHeads);
		for (AActor* Actor : Many)
		{
			Motion->UnregisterHead(*Actor);
			Actor->Destroy();
		}
	}

	Motion->CommandHead(*C, -50.0, 0.0);
	TestFalse(TEXT("teardown: travelling before"), IsIdle());
	const TWeakObjectPtr<UStageFixtureMotionSubsystem> WeakMotion(Motion);
	Test.Destroy();
	TestTrue(TEXT("teardown: no heads and out of the tick list"),
		!WeakMotion.IsValid() || (WeakMotion->GetHeadCount() == 0 && WeakMotion->GetTravellingCount() == 0 && WeakMotion->GetTickableTickType() == ETickableTickType::Never));

	return true;
}

#endif
