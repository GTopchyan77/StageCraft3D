// Copyright Epic Games, Inc. All Rights Reserved.

// A new home aim that does not show yet (STATE.md #131, Docs/ADR/0016-ai-assistant.md §8): when focus_stage / focus_audience give
// moving heads a home pan / tilt while the programmer or a cue holds their pan or tilt, the reply says what holds them and when
// they will move. The hold is read from the real output mix of a game world.
// Run: UnrealEditor-Cmd <project> -ExecCmds="Automation RunTests StageCraft.AI.HomeAimHold; Quit" -unattended -nullrhi

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Actors/LightingFixtureActor.h"
#include "AI/StageAICommandRunner.h"
#include "Data/LightingFixtureData.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Show/ShowControlTypes.h"
#include "Subsystems/ShowControlSubsystem.h"
#include "Subsystems/StageProgrammerSubsystem.h"

namespace StageAIHomeAimHoldTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;

	/** A game world that has begun play, so fixtures register with the show; destroyed with the scope. */
	struct FScopedWorld
	{
		UWorld* World = nullptr;

		FScopedWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld*/ false, TEXT("StageAIHomeAimHoldTestWorld"));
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageAIHomeAimHoldTest, "StageCraft.AI.HomeAimHold", StageAIHomeAimHoldTests::Flags)

bool FStageAIHomeAimHoldTest::RunTest(const FString& Parameters)
{
	using namespace StageAIHomeAimHoldTests;
	const FGameplayTag Pan = StageCraftTags::Attribute_Pan;
	const FGameplayTag Tilt = StageCraftTags::Attribute_Tilt;
	const FGameplayTag Dimmer = StageCraftTags::Attribute_Dimmer;
	const auto Describe = [](const FStageHomeAimHold& Hold, EStageAILanguage Language)
	{
		return StageAICommandRunner::DescribeHomeAimHold(Hold, Language).ToString();
	};

	// 1. The note alone: what holds, and what lets go.
	{
		TestTrue(TEXT("Nothing holds: no note"), Describe(FStageHomeAimHold(), EStageAILanguage::English).IsEmpty());
		FStageHomeAimHold Programmer;
		Programmer.bProgrammer = true;
		const FString ProgrammerNote = Describe(Programmer, EStageAILanguage::English);
		TestTrue(TEXT("Programmer: named, CLEAR lets go"), ProgrammerNote.Contains(TEXT("programmer")) && ProgrammerNote.Contains(TEXT("after CLEAR")));
		TestFalse(TEXT("Programmer: no cue"), ProgrammerNote.Contains(TEXT("cue")));
		FStageHomeAimHold Cue;
		Cue.bCue = true;
		const FString CueNote = Describe(Cue, EStageAILanguage::English);
		TestTrue(TEXT("Cue: named, it lets go"), CueNote.Contains(TEXT("cue or playback")) && CueNote.Contains(TEXT("lets go")));
		TestFalse(TEXT("Cue: CLEAR does not help"), CueNote.Contains(TEXT("CLEAR")));
		FStageHomeAimHold Both;
		Both.bProgrammer = Both.bCue = true;
		const FString BothNote = Describe(Both, EStageAILanguage::English);
		TestTrue(TEXT("Both: both named, both let go"), BothNote.Contains(TEXT("programmer and a cue")) && BothNote.Contains(TEXT("after CLEAR and once the cue lets go")));
		TestTrue(TEXT("Armenian programmer note"), Describe(Programmer, EStageAILanguage::Armenian).Contains(TEXT("Պրոգրամերը")) && Describe(Programmer, EStageAILanguage::Armenian).Contains(TEXT("CLEAR")));
		TestTrue(TEXT("Armenian cue note"), Describe(Cue, EStageAILanguage::Armenian).StartsWith(TEXT("Կյուն")) && !Describe(Cue, EStageAILanguage::Armenian).Contains(TEXT("CLEAR")));
	}

	// 2. Read from the real mix of a world.
	FScopedWorld Scope;
	ALightingFixtureActor* A = Scope.SpawnMover();
	ALightingFixtureActor* B = Scope.SpawnMover();
	UShowControlSubsystem* Show = Scope.World->GetSubsystem<UShowControlSubsystem>();
	UStageProgrammerSubsystem* Programmer = Scope.World->GetSubsystem<UStageProgrammerSubsystem>();
	if (!TestNotNull(TEXT("A"), A) || !TestNotNull(TEXT("B"), B) || !TestNotNull(TEXT("Show"), Show) || !TestNotNull(TEXT("Programmer"), Programmer))
	{
		return false;
	}
	const int32 IdA = A->GetFixtureId();
	const int32 IdB = B->GetFixtureId();
	const auto Hold = [Show](TArray<ALightingFixtureActor*> Fixtures) { return StageAICommandRunner::FindHomeAimHold(*Show, Fixtures); };
	const auto IsHold = [](const FStageHomeAimHold& Hold, bool bProgrammer, bool bCue) { return Hold.bProgrammer == bProgrammer && Hold.bCue == bCue; };

	TestTrue(TEXT("Home look only: nothing holds"), IsHold(Hold({ A, B }), false, false));
	TestTrue(TEXT("No fixtures, or a gone one: nothing holds"), IsHold(Hold({}), false, false) && IsHold(Hold({ nullptr }), false, false));

	Programmer->SetValues(IdA, { { Dimmer, 0.5f } });
	TestTrue(TEXT("The programmer holding the dimmer does not hold the aim"), IsHold(Hold({ A }), false, false));
	Programmer->SetValues(IdA, { { Pan, 30.f } });
	TestTrue(TEXT("The programmer holds A's pan"), IsHold(Hold({ A }), true, false));
	TestTrue(TEXT("... not B's"), IsHold(Hold({ B }), false, false));
	TestTrue(TEXT("... and counts among several"), IsHold(Hold({ B, A }), true, false));
	Programmer->ClearAll();
	TestTrue(TEXT("After CLEAR nothing holds"), IsHold(Hold({ A, B }), false, false));

	FShowCue Cue1;
	Cue1.Number = 1.f;
	Cue1.FadeTime = 0.f;
	Cue1.Fixtures = { Entry(IdB, Tilt, 20.f) };
	Show->SetCues({ Cue1 });
	TestTrue(TEXT("Go to cue 1"), Show->GoToCue(1.f));
	Show->FinishFade();
	TestTrue(TEXT("The playing cue holds B's tilt"), IsHold(Hold({ B }), false, true));
	TestTrue(TEXT("... not A's"), IsHold(Hold({ A }), false, false));

	Programmer->SetValues(IdB, { { Tilt, -10.f } });
	TestTrue(TEXT("The programmer over the cue: both hold (the cue still holds after CLEAR)"), IsHold(Hold({ B }), true, true));
	Programmer->SetValues(IdA, { { Tilt, -10.f } });
	TestTrue(TEXT("The programmer alone on A, the cue does not set A"), IsHold(Hold({ A }), true, false));
	Programmer->ClearAll();
	TestTrue(TEXT("After CLEAR the cue still holds B"), IsHold(Hold({ A, B }), false, true));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
