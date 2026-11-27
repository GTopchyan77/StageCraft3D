// Copyright Epic Games, Inc. All Rights Reserved.

// Tests for the cue timeline (StageCueTimeline, the Cue panel's TIMELINE view; Docs/ADR/0026 §2): the pure layout (sequences,
// Follow, Wait, a Wait cutting the cue before it, longest times) and, on real fixtures, that the start times it shows are the ones
// UShowControlSubsystem plays. The panel itself is checked in the scripted -game run (STATE.md #128).
// Run: Scripts/Tests/RunAutomation.ps1 -Filter StageCraft.Show.CueTimeline -NullRHI

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Actors/LightingFixtureActor.h"
#include "Data/LightingFixtureData.h"
#include "Data/StageParameterTypes.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Show/StageCueTimeline.h"
#include "Subsystems/ShowControlSubsystem.h"

namespace StageCueTimelineTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;

	FShowCue MakeCue(float Number, float In, EStageCueTrigger Trigger = EStageCueTrigger::Go, float Wait = 0.f, float Delay = 0.f)
	{
		FShowCue Cue;
		Cue.Number = Number;
		Cue.FadeTime = In;
		Cue.Timing.Trigger = Trigger;
		Cue.Timing.WaitTime = Wait;
		Cue.Timing.Delay = Delay;
		return Cue;
	}

	/** A game world that has begun play, destroyed with the scope. Fixtures register with its show control on BeginPlay. */
	struct FScopedWorld
	{
		UWorld* World = nullptr;

		FScopedWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld*/ false, TEXT("StageCueTimelineTestWorld"));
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
			World->DestroyWorld(/*bInformEngineOfWorld*/ false);
			GEngine->DestroyWorldContext(World);
		}

		ALightingFixtureActor* SpawnMover() const
		{
			ULightingFixtureData* Data = NewObject<ULightingFixtureData>(GetTransientPackage());
			Data->ColorSystem = EStageFixtureColorSystem::RGBW;
			Data->bHasPanTilt = true;
			ALightingFixtureActor* Fixture = World->SpawnActorDeferred<ALightingFixtureActor>(ALightingFixtureActor::StaticClass(), FTransform::Identity);
			Fixture->InitializeFromItemData(Data);
			Fixture->FinishSpawning(FTransform::Identity);
			return Fixture;
		}
	};

	FShowCueFixtureState Entry(int32 FixtureId, const FGameplayTag& Attribute, float Value)
	{
		FShowCueFixtureState State;
		State.FixtureId = FixtureId;
		State.Attributes.Add(Attribute, Value);
		return State;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageShowCueTimelineTest, "StageCraft.Show.CueTimeline.Layout", StageCueTimelineTests::Flags)

bool FStageShowCueTimelineTest::RunTest(const FString& Parameters)
{
	using namespace StageCueTimelineTests;

	// Nothing to lay out.
	const FStageCueTimeline Empty = StageCueTimeline::Build({});
	TestTrue(TEXT("Empty list: no entries and no sequences"), Empty.Entries.IsEmpty() && Empty.Sequences.IsEmpty());
	TestEqual(TEXT("Empty list: no length"), Empty.LongestSequence, 0.f);

	// The longest time: In, Out only when set, feature times; never negative or NaN.
	FShowCue Timed = MakeCue(1.f, 2.f);
	TestEqual(TEXT("In time only"), StageCueTimeline::GetLongestTime(Timed), 2.f);
	Timed.Timing.OutTime = 9.f;
	TestEqual(TEXT("An Out time that is not switched on does not count"), StageCueTimeline::GetLongestTime(Timed), 2.f);
	Timed.Timing.bHasOutTime = true;
	TestEqual(TEXT("A longer Out time counts"), StageCueTimeline::GetLongestTime(Timed), 9.f);
	Timed.Timing.FeatureTimes.Add(EStagePaletteKind::Position, 12.f);
	TestEqual(TEXT("A longer feature time counts"), StageCueTimeline::GetLongestTime(Timed), 12.f);
	FShowCue Broken = MakeCue(1.f, -3.f);
	Broken.Timing.FeatureTimes.Add(EStagePaletteKind::Color, NAN);
	TestEqual(TEXT("Negative and NaN times count as 0"), StageCueTimeline::GetLongestTime(Broken), 0.f);

	// 1 GO (delay 1, In 2): 0-3. 2 FOLLOW (In 4): 3-7, cut by 3. 3 WAIT 1 (In 2): 4-6. 4 WAIT 3 (In 1): 7-8, after 3 ended.
	// 5 GO (instant), 6 FOLLOW (instant): a second sequence of length 0.
	const TArray<FShowCue> Cues = {
		MakeCue(1.f, 2.f, EStageCueTrigger::Go, 0.f, /*Delay*/ 1.f),
		MakeCue(2.f, 4.f, EStageCueTrigger::Follow),
		MakeCue(3.f, 2.f, EStageCueTrigger::Wait, 1.f),
		MakeCue(4.f, 1.f, EStageCueTrigger::Wait, 3.f),
		MakeCue(5.f, 0.f),
		MakeCue(6.f, 0.f, EStageCueTrigger::Follow) };
	const FStageCueTimeline Timeline = StageCueTimeline::Build(Cues);
	if (!TestEqual(TEXT("One entry per cue"), Timeline.Entries.Num(), 6) || !TestEqual(TEXT("Two GOs, two sequences"), Timeline.Sequences.Num(), 2))
	{
		return false;
	}
	const FStageCueTimelineEntry* E = Timeline.Entries.GetData();
	TestEqual(TEXT("1 starts on the GO"), E[0].Start, 0.f);
	TestEqual(TEXT("1 delay"), E[0].Delay, 1.f);
	TestEqual(TEXT("1 ends after delay and In"), E[0].GetEnd(), 3.f);
	TestEqual(TEXT("2 (Follow) starts when 1 ends, delay included"), E[1].Start, 3.f);
	TestTrue(TEXT("2 is cut by 3"), E[1].bCut);
	TestEqual(TEXT("2 runs until 3 takes over"), E[1].Runs, 1.f);
	TestEqual(TEXT("2 still shows its full fade"), E[1].Fade, 4.f);
	TestEqual(TEXT("3 (Wait 1) starts 1 s after 2 started"), E[2].Start, 4.f);
	TestFalse(TEXT("3 is not cut: 4 waits until after it"), E[2].bCut);
	TestEqual(TEXT("3 ends"), E[2].GetEnd(), 6.f);
	TestEqual(TEXT("4 (Wait 3) starts 3 s after 3 started"), E[3].Start, 7.f);
	TestEqual(TEXT("4 ends"), E[3].GetEnd(), 8.f);
	TestEqual(TEXT("5 (GO) starts its own sequence at 0"), E[4].Start, 0.f);
	TestEqual(TEXT("5 is in the second sequence"), E[4].Sequence, 1);
	TestEqual(TEXT("6 follows an instant cue at once"), E[5].Start, 0.f);
	TestEqual(TEXT("First sequence: cues 1-4"), Timeline.Sequences[0].NumEntries, 4);
	TestEqual(TEXT("First sequence lasts until 4 ends"), Timeline.Sequences[0].Length, 8.f);
	TestEqual(TEXT("Second sequence starts at entry 4"), Timeline.Sequences[1].FirstEntry, 4);
	TestEqual(TEXT("Second sequence: cues 5-6"), Timeline.Sequences[1].NumEntries, 2);
	TestEqual(TEXT("Second sequence is instant"), Timeline.Sequences[1].Length, 0.f);
	TestEqual(TEXT("One scale: the longest sequence"), Timeline.LongestSequence, 8.f);

	// The first cue has nothing to follow: it starts a sequence whatever its trigger.
	const FStageCueTimeline Leading = StageCueTimeline::Build({ MakeCue(1.f, 2.f, EStageCueTrigger::Follow), MakeCue(2.f, 1.f, EStageCueTrigger::Wait, 5.f) });
	TestEqual(TEXT("A leading Follow still makes one sequence"), Leading.Sequences.Num(), 1);
	TestEqual(TEXT("It starts at 0"), Leading.Entries[0].Start, 0.f);
	TestEqual(TEXT("A Wait past the end leaves a gap"), Leading.Entries[1].Start, 5.f);
	TestFalse(TEXT("and cuts nothing"), Leading.Entries[0].bCut);
	TestEqual(TEXT("The gap counts in the length"), Leading.Sequences[0].Length, 6.f);

	// A Wait that lands exactly on the end cuts nothing; one inside the delay cuts before anything moved.
	const FStageCueTimeline Exact = StageCueTimeline::Build({ MakeCue(1.f, 2.f), MakeCue(2.f, 1.f, EStageCueTrigger::Wait, 2.f) });
	TestFalse(TEXT("Wait on the end: no cut"), Exact.Entries[0].bCut);
	const FStageCueTimeline InDelay = StageCueTimeline::Build({ MakeCue(1.f, 2.f, EStageCueTrigger::Go, 0.f, /*Delay*/ 2.f), MakeCue(2.f, 1.f, EStageCueTrigger::Wait, 1.f) });
	TestTrue(TEXT("Wait inside the delay: cut"), InDelay.Entries[0].bCut);
	TestEqual(TEXT("It ran only part of its delay"), InDelay.Entries[0].Runs, 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageShowCueTimelinePlaybackTest, "StageCraft.Show.CueTimeline.Playback", StageCueTimelineTests::Flags)

bool FStageShowCueTimelinePlaybackTest::RunTest(const FString& Parameters)
{
	using namespace StageCueTimelineTests;
	const FGameplayTag Dimmer = StageCraftTags::Attribute_Dimmer;
	const FGameplayTag Pan = StageCraftTags::Attribute_Pan;

	FScopedWorld Scope;
	ALightingFixtureActor* A = Scope.SpawnMover();
	ALightingFixtureActor* B = Scope.SpawnMover();
	UShowControlSubsystem* Show = Scope.World->GetSubsystem<UShowControlSubsystem>();
	if (!TestNotNull(TEXT("A"), A) || !TestNotNull(TEXT("B"), B) || !TestNotNull(TEXT("Show"), Show))
	{
		return false;
	}

	// Every cue moves something for its whole time, so playback runs the configured times the timeline shows:
	// 1 GO, A to 40 % over 1 s. 2 FOLLOW, B to 60 % after a 0.5 s delay over 2 s. 3 WAIT 1, A pans over 1 s, cutting 2. 4 FOLLOW, B pans over 1 s.
	FShowCue Cue1 = MakeCue(1.f, 1.f);
	Cue1.Fixtures = { Entry(A->GetFixtureId(), Dimmer, 0.4f) };
	FShowCue Cue2 = MakeCue(2.f, 2.f, EStageCueTrigger::Follow, 0.f, /*Delay*/ 0.5f);
	Cue2.Fixtures = { Entry(B->GetFixtureId(), Dimmer, 0.6f) };
	FShowCue Cue3 = MakeCue(3.f, 1.f, EStageCueTrigger::Wait, 1.f);
	Cue3.Fixtures = { Entry(A->GetFixtureId(), Pan, 90.f) };
	FShowCue Cue4 = MakeCue(4.f, 1.f, EStageCueTrigger::Follow);
	Cue4.Fixtures = { Entry(B->GetFixtureId(), Pan, 45.f) };
	Show->SetCues({ Cue1, Cue2, Cue3, Cue4 });

	const FStageCueTimeline Timeline = StageCueTimeline::Build(Show->GetCues());
	if (!TestEqual(TEXT("One sequence of four"), Timeline.Entries.Num(), 4) || !TestEqual(TEXT("One GO"), Timeline.Sequences.Num(), 1))
	{
		return false;
	}

	// Play it from its GO in 50 ms frames, noting when each cue becomes the active one.
	constexpr float Frame = 0.05f;
	TMap<float, float> Started;
	float Elapsed = 0.f;
	TestTrue(TEXT("GO cue 1"), Show->GoToCue(1.f));
	Started.Add(1.f, 0.f);
	float LastActive = Show->GetActiveCueNumber();
	while (Elapsed < 6.f && (Show->IsFading() || Show->IsAutoGoArmed()))
	{
		Show->Tick(Frame);
		Elapsed += Frame;
		if (!FMath::IsNearlyEqual(Show->GetActiveCueNumber(), LastActive))
		{
			LastActive = Show->GetActiveCueNumber();
			Started.Add(LastActive, Elapsed);
		}
	}
	TestTrue(TEXT("The chain stopped by itself"), !Show->IsFading() && !Show->IsAutoGoArmed());
	for (const FStageCueTimelineEntry& Planned : Timeline.Entries)
	{
		const float Number = Show->GetCues()[Planned.CueIndex].Number;
		const float* Played = Started.Find(Number);
		// A frame late at most: playback notices a start on the frame it happens in.
		TestTrue(FString::Printf(TEXT("Cue %g started in playback"), Number), Played != nullptr);
		if (Played)
		{
			AddInfo(FString::Printf(TEXT("Cue %g: played at %.2f s, timeline %.2f s"), Number, *Played, Planned.Start));
			TestEqual(FString::Printf(TEXT("Cue %g starts where the timeline shows it (%.2f s)"), Number, Planned.Start), *Played, Planned.Start, Frame + 1e-3f);
		}
	}
	TestTrue(TEXT("The timeline marks cue 2 as cut by the Wait"), Timeline.Entries[1].bCut);
	TestEqual(TEXT("The run ends where the timeline says"), Elapsed, Timeline.Sequences[0].Length, Frame + 1e-3f);
	TestEqual(TEXT("B's dimmer still arrived (carried on in cue 3's timing)"), B->GetAttribute(Dimmer), 0.6f, 1e-3f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
