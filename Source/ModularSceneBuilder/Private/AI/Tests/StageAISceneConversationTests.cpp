// Copyright Epic Games, Inc. All Rights Reserved.

// STATE.md #120 (Docs/ADR/0016 §9): the assistant's conversation is captured for the scene file and replaced when a scene opens,
// and what pointed into the stage before (the open card, what "them" means) does not survive the switch. Scripted executor, no
// files: the file side is StageCraft.Scene.Conversation.
// Run: powershell -File Scripts\Tests\RunAutomation.ps1 -Filter StageCraft.Assistant.SceneConversation -NullRHI

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AI/StageAICommandSubsystem.h"
#include "Algo/AllOf.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Scene/StageSceneTypes.h"

namespace StageAISceneConversationTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;

	/** A game world (subsystems initialized) torn down with the scope. */
	struct FConversationTestWorld
	{
		UWorld* World = nullptr;

		FConversationTestWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld*/ false, TEXT("StageAISceneConversationTestWorld"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			World->GetWorldSettings()->NotifyBeginPlay();
		}

		~FConversationTestWorld()
		{
			World->BeginTearingDown();
			World->EndPlay(EEndPlayReason::Quit);
			World->DestroyWorld(/*bInformEngineOfWorld*/ false);
			GEngine->DestroyWorldContext(World);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageAssistantSceneConversationTest, "StageCraft.Assistant.SceneConversation", StageAISceneConversationTests::Flags)

bool FStageAssistantSceneConversationTest::RunTest(const FString& Parameters)
{
	using namespace StageAISceneConversationTests;

	FConversationTestWorld Scope;
	UStageAICommandSubsystem* Assistant = UWorld::GetSubsystem<UStageAICommandSubsystem>(Scope.World);
	if (!TestNotNull(TEXT("Assistant subsystem"), Assistant))
	{
		return false;
	}

	// Every change "succeeds" on fixtures 7 and 8, as the runner reports the fixtures it acted on.
	TArray<FStageAICommand> Executed;
	const FStageAICommandExecutor Executor = FStageAICommandExecutor::CreateLambda([&Executed](const FStageAICommand& Command)
	{
		Executed.Add(Command);
		FStageAIActionOutcome Outcome = FStageAIActionOutcome::Make(EStageAIOutcome::Succeeded, FText::FromString(TEXT("Done on fixtures 7 and 8.")));
		Outcome.AffectedFixtureIds = { 7, 8 };
		return Outcome;
	});

	AddInfo(TEXT("The stage before: a change remembered, a card waiting for APPLY."));
	TestTrue(TEXT("A change"), Assistant->SubmitPrompt(TEXT("add 2 pars"), Executor));
	TestEqual(TEXT("... remembered: \"them\" is fixtures 7 and 8"), Assistant->GetRememberedFixtureIds(), TArray<int32>({ 7, 8 }));
	FStageAIActionHost AskFirst;
	AskFirst.Execute = Executor;
	AskFirst.bAskBeforeChanges = true;
	TestTrue(TEXT("A change asked first"), Assistant->SubmitPrompt(TEXT("store cue 6"), AskFirst));
	const int32 Card = Assistant->GetOpenProposalId();
	TestTrue(TEXT("... its card is open"), Card != 0 && Assistant->GetMessages().Last().ProposalId == Card);

	AddInfo(TEXT("Capture: what the scene file keeps."));
	TArray<FStageSceneChatLine> Captured = Assistant->CaptureSceneConversation();
	const TArray<FStageAIMessage>& Before = Assistant->GetMessages();
	if (TestEqual(TEXT("Every line captured"), Captured.Num(), Before.Num()) && Captured.Num() >= 4)
	{
		TestTrue(TEXT("... the prompt as the user's"), Captured[0].Role == EStageSceneChatRole::User && Captured[0].Text == TEXT("add 2 pars"));
		TestTrue(TEXT("... the change as done"), Captured[1].Role == EStageSceneChatRole::Done && Captured[1].Text == Before[1].Text.ToString());
		TestTrue(TEXT("... the card as its text (APPLY stays in this session)"), Captured.Last().Role == EStageSceneChatRole::Answer
			&& Captured.Last().Text == Before.Last().Text.ToString());
	}

	AddInfo(TEXT("Restore: a scene opens with its own conversation."));
	FStageSceneChatLine Knowledge;
	Knowledge.Role = EStageSceneChatRole::Answer;
	Knowledge.Text = TEXT("Patch fixtures in the Patch panel.");
	Knowledge.Panel = FGameplayTag::RequestGameplayTag(TEXT("StageCraft.Panel.Patch"));
	Knowledge.Control = TEXT("AutoPatch");
	Knowledge.SourceTitle = TEXT("Patching fixtures");
	Captured.Add(Knowledge);
	FStageSceneChatLine Refusal;
	Refusal.Role = EStageSceneChatRole::Refused;
	Refusal.Text = TEXT("No room on the back truss.");
	Captured.Add(Refusal);
	Assistant->RestoreSceneConversation(Captured);
	const TArray<FStageAIMessage>& After = Assistant->GetMessages();
	if (TestEqual(TEXT("Every saved line shown"), After.Num(), Captured.Num()))
	{
		TestTrue(TEXT("... speakers and outcomes back"), After[0].Speaker == EStageAISpeaker::User && After[1].Outcome == EStageAIOutcome::Succeeded
			&& After.Last().Speaker == EStageAISpeaker::Assistant && After.Last().Outcome == EStageAIOutcome::Refused);
		const FStageAIMessage& Answer = After[After.Num() - 2];
		TestTrue(TEXT("... a knowledge answer keeps OPEN PANEL / SHOW ME"), Answer.Outcome == EStageAIOutcome::Info && Answer.Reference.Panel == Knowledge.Panel
			&& Answer.Reference.Control == Knowledge.Control && Answer.Reference.SourceTitle == Knowledge.SourceTitle);
		TestTrue(TEXT("... no line is a live card"), Algo::AllOf(After, [](const FStageAIMessage& Message) { return Message.ProposalId == 0; }));
	}
	TestEqual(TEXT("The card of the stage before is closed"), Assistant->GetOpenProposalId(), 0);
	TestTrue(TEXT("\"them\" no longer names that stage's fixtures"), Assistant->GetRememberedFixtureIds().IsEmpty());

	const int32 RanBefore = Executed.Num();
	Assistant->SubmitPrompt(TEXT("make them blue"), Executor);
	TestTrue(TEXT("\"make them blue\" does not reach fixtures 7 and 8"), !Executed.ContainsByPredicate([RanBefore, &Executed](const FStageAICommand& Command)
	{
		return &Command - Executed.GetData() >= RanBefore && (Command.FixtureIds.Contains(7) || Command.FixtureIds.Contains(8));
	}));
	const int32 RanBeforeApply = Executed.Num();
	TestTrue(TEXT("APPLY after the switch runs nothing (the old card is gone)"), !Assistant->ApplyProposal(AskFirst) && Executed.Num() == RanBeforeApply);
	TestEqual(TEXT("The saved lines stay marked as saved after new ones"), Assistant->GetRestoredMessageCount(), Captured.Num());
	TestTrue(TEXT("... and the new ones follow them"), Assistant->GetMessages().Num() > Captured.Num());

	AddInfo(TEXT("A stage saved without a conversation, and one with more lines than the panel keeps."));
	Assistant->RestoreSceneConversation({});
	TestTrue(TEXT("No saved conversation: an empty one"), Assistant->GetMessages().IsEmpty());
	TestEqual(TEXT("... with no saved lines"), Assistant->GetRestoredMessageCount(), 0);
	TArray<FStageSceneChatLine> Many;
	for (int32 Index = 0; Index < UStageAICommandSubsystem::MaxMessages + 5; ++Index)
	{
		FStageSceneChatLine& Line = Many.AddDefaulted_GetRef();
		Line.Role = EStageSceneChatRole::User;
		Line.Text = FString::Printf(TEXT("line %d"), Index);
	}
	Assistant->RestoreSceneConversation(Many);
	TestTrue(TEXT("... capped, keeping the newest"), Assistant->GetMessages().Num() == UStageAICommandSubsystem::MaxMessages
		&& Assistant->GetMessages()[0].Text.ToString() == TEXT("line 5"));
	TestEqual(TEXT("... all of them saved lines"), Assistant->GetRestoredMessageCount(), UStageAICommandSubsystem::MaxMessages);
	const int32 SavedBeforePrompt = Assistant->GetRestoredMessageCount();
	Assistant->SubmitPrompt(TEXT("add 2 pars"), Executor);
	TestTrue(TEXT("A new prompt pushes the oldest saved lines out"), Assistant->GetMessages().Num() == UStageAICommandSubsystem::MaxMessages
		&& Assistant->GetMessages()[0].Text.ToString() != TEXT("line 5"));
	const int32 Dropped = Assistant->GetMessages().IndexOfByPredicate([](const FStageAIMessage& Message) { return Message.Text.ToString() == TEXT("add 2 pars"); });
	TestEqual(TEXT("... and the saved count drops with them (the divider stays on the last saved line)"), Assistant->GetRestoredMessageCount(), Dropped);
	TestTrue(TEXT("... the line before the divider is the newest saved one"), Dropped > 0 && Dropped < SavedBeforePrompt
		&& Assistant->GetMessages()[Dropped - 1].Text.ToString() == FString::Printf(TEXT("line %d"), UStageAICommandSubsystem::MaxMessages + 4));

	AddInfo(TEXT("CLEAR starts a new conversation: nothing is a saved line any more."));
	Assistant->ClearConversation();
	TestTrue(TEXT("Cleared"), Assistant->GetMessages().IsEmpty());
	TestEqual(TEXT("... with no saved lines"), Assistant->GetRestoredMessageCount(), 0);
	Assistant->SubmitPrompt(TEXT("add 2 pars"), Executor);
	TestEqual(TEXT("A prompt after CLEAR is not a saved line"), Assistant->GetRestoredMessageCount(), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
