// Copyright Epic Games, Inc. All Rights Reserved.

// Integration tests for undo/redo against a real game world (Docs/ADR/0010-edit-rules-autosave-scene-v2.md §2): the rules
// decide every undone or redone transform (a locked item stays put, a group step is all-or-nothing), damaged steps are
// dropped, and a continuous edit inside a transaction becomes exactly one step. History.Cues covers cue edits (ADR 0011 §2), History.Environment environment steps (ADR 0016 §2.4), History.EnvironmentDrag an Environment panel slider drag (ADR 0009 §9).
// Run: UnrealEditor-Cmd <project> -ExecCmds="Automation RunTests StageCraft.History; Quit" -unattended -nullrhi

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Actors/LightingFixtureActor.h"
#include "Actors/ModularBaseActor.h"
#include "Components/SelectionComponent.h"
#include "Data/BaseItemData.h"
#include "Components/SpawnSystemComponent.h"
#include "Data/LightingFixtureData.h"
#include "Data/StageParameterTypes.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Environment/StageEnvironmentSubsystem.h"
#include "Game/StageCraftGameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "History/StageEditHistoryComponent.h"
#include "History/StageEditHistorySubsystem.h"
#include "Interaction/StageParameterInterface.h"
#include "HAL/FileManager.h"
#include "Interaction/StageTransformRules.h"
#include "IO/StageCraftPaths.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Scene/StageSceneComponent.h"
#include "Scene/StageSceneStore.h"
#include "Subsystems/ShowControlSubsystem.h"
#include "Subsystems/StageSessionSubsystem.h"
#include "Subsystems/StageProgrammerSubsystem.h"

#include <limits>

namespace StageHistoryWorldTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;

	/**
	 * A game world that has begun play, with the pieces the history works against: the GameMode (rules authority), a player,
	 * and an actor carrying the spawn, selection and history components, its TransformValidator bound to the GameMode exactly
	 * as AModularPlayerController binds it. Destroyed with the scope.
	 */
	struct FScopedStage
	{
		UWorld* World = nullptr;
		AStageCraftGameModeBase* GameMode = nullptr;
		APlayerController* Player = nullptr;
		UStageEditHistoryComponent* EditHistory = nullptr;
		UStageEditHistorySubsystem* History = nullptr;

		FScopedStage()
		{
			World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld*/ false, TEXT("StageHistoryTestWorld"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			World->GetWorldSettings()->NotifyBeginPlay();

			// A sandbox session: this test world has no game instance, so no economy to ask about ownership. SessionRules is a
			// protected, defaults-only property; a test may set it through reflection, game code never does.
			GameMode = World->SpawnActor<AStageCraftGameModeBase>();
			if (const FStructProperty* RulesProperty = FindFProperty<FStructProperty>(AStageCraftGameModeBase::StaticClass(), TEXT("SessionRules")))
			{
				RulesProperty->ContainerPtrToValuePtr<FStageSessionRules>(GameMode)->bEnforceEntitlements = false;
			}
			Player = World->SpawnActor<APlayerController>();

			AActor* Owner = World->SpawnActor<AActor>();
			// Registered after the owner began play, so each component begins play on registration, in this order (the history
			// component finds the other two in its BeginPlay).
			for (UClass* ComponentClass : { USpawnSystemComponent::StaticClass(), USelectionComponent::StaticClass(), UStageEditHistoryComponent::StaticClass() })
			{
				UActorComponent* Component = NewObject<UActorComponent>(Owner, ComponentClass);
				Component->RegisterComponent();
			}
			EditHistory = Owner->FindComponentByClass<UStageEditHistoryComponent>();
			EditHistory->TransformValidator.BindLambda([this](const AModularBaseActor& Item, const FTransform& Transform)
			{
				return GameMode->EvaluateTransformChange(Player, Item, Transform).IsSuccess();
			});
			History = UWorld::GetSubsystem<UStageEditHistorySubsystem>(World);
		}

		~FScopedStage()
		{
			EditHistory->TransformValidator.Unbind();
			World->BeginTearingDown();
			World->EndPlay(EEndPlayReason::Quit);
			World->DestroyWorld(/*bInformEngineOfWorld*/ false);
			GEngine->DestroyWorldContext(World);
		}

		AModularBaseActor* SpawnItem(const FVector& Location) const
		{
			return World->SpawnActor<AModularBaseActor>(Location, FRotator::ZeroRotator);
		}

		static void SetLocked(AModularBaseActor& Item, bool bLocked)
		{
			IStageParameterInterface::Execute_SetParameterValue(&Item, StageCraftTags::Param_Info_Locked, FStageParameterValue::MakeBool(bLocked));
		}

		/** Moves Item to Location the way a finished gizmo drag does: write, then record the change as one step. */
		void MoveAndRecord(AModularBaseActor& Item, const FVector& Location) const
		{
			const FTransform Before = Item.GetActorTransform();
			Item.SetActorLocation(Location);
			EditHistory->RecordTransformChange(&Item, Before);
		}
	};

	FString Str(EStageCommandResult Result) { return UEnum::GetValueAsString(Result); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageHistoryRulesTest, "StageCraft.History.Rules", StageHistoryWorldTests::Flags)

bool FStageHistoryRulesTest::RunTest(const FString& Parameters)
{
	using namespace StageHistoryWorldTests;

	FScopedStage Stage;
	if (!TestNotNull(TEXT("History component"), Stage.EditHistory) || !TestNotNull(TEXT("History subsystem"), Stage.History) || !TestNotNull(TEXT("Game mode"), Stage.GameMode))
	{
		return false;
	}

	const FVector Start(0.0, 0.0, 0.0);
	const FVector Moved(100.0, 0.0, 0.0);
	AModularBaseActor* Item = Stage.SpawnItem(Start);
	if (!TestNotNull(TEXT("Item"), Item))
	{
		return false;
	}

	// The GameMode judges a whole transform: unchanged parts are not judged, any changed part of a locked item is refused.
	{
		FScopedStage::SetLocked(*Item, true);
		TestTrue(TEXT("Rules: putting a locked item where it already is is allowed"), Stage.GameMode->EvaluateTransformChange(Stage.Player, *Item, Item->GetActorTransform()).IsSuccess());
		TestFalse(TEXT("Rules: moving a locked item is refused"), Stage.GameMode->EvaluateTransformChange(Stage.Player, *Item, FTransform(Moved)).IsSuccess());
		FTransform Turned = Item->GetActorTransform();
		Turned.SetRotation(FRotator(0.0, 90.0, 0.0).Quaternion());
		TestFalse(TEXT("Rules: turning a locked item is refused"), Stage.GameMode->EvaluateTransformChange(Stage.Player, *Item, Turned).IsSuccess());
		FScopedStage::SetLocked(*Item, false);
		TestTrue(TEXT("Rules: moving an unlocked item is allowed"), Stage.GameMode->EvaluateTransformChange(Stage.Player, *Item, FTransform(Moved)).IsSuccess());
		TestFalse(TEXT("Rules: a position 20 km away is refused"), Stage.GameMode->EvaluateTransformChange(Stage.Player, *Item, FTransform(FVector(2.0e6, 0.0, 0.0))).IsSuccess());
		FTransform NaN = FTransform::Identity;
		NaN.SetLocation(FVector(std::numeric_limits<double>::quiet_NaN(), 0.0, 0.0));
		TestFalse(TEXT("Rules: a NaN position is refused"), Stage.GameMode->EvaluateTransformChange(Stage.Player, *Item, NaN).IsSuccess());
	}

	// Undo of a move on a locked item is refused and changes nothing; once unlocked, it applies.
	Stage.MoveAndRecord(*Item, Moved);
	TestEqual(TEXT("One step recorded"), Stage.History->GetUndoCount(), 1);
	FScopedStage::SetLocked(*Item, true);
	TestEqual(TEXT("Undo of a locked item is refused"), Str(Stage.EditHistory->Undo()), Str(EStageCommandResult::Refused));
	TestTrue(TEXT("... the item did not move"), Item->GetActorLocation().Equals(Moved));
	TestEqual(TEXT("... the step is still there to retry"), Stage.History->GetUndoCount(), 1);
	FScopedStage::SetLocked(*Item, false);
	TestEqual(TEXT("Undo once unlocked"), Str(Stage.EditHistory->Undo()), Str(EStageCommandResult::Succeeded));
	TestTrue(TEXT("... back at the start"), Item->GetActorLocation().Equals(Start));

	// Redo obeys the same rules.
	FScopedStage::SetLocked(*Item, true);
	TestEqual(TEXT("Redo of a locked item is refused"), Str(Stage.EditHistory->Redo()), Str(EStageCommandResult::Refused));
	TestTrue(TEXT("... the item did not move"), Item->GetActorLocation().Equals(Start));
	FScopedStage::SetLocked(*Item, false);
	TestEqual(TEXT("Redo once unlocked"), Str(Stage.EditHistory->Redo()), Str(EStageCommandResult::Succeeded));
	TestTrue(TEXT("... moved again"), Item->GetActorLocation().Equals(Moved));

	// A group step checks every item: one locked item refuses the whole step, and the items already undone are put back.
	AModularBaseActor* Other = Stage.SpawnItem(FVector(0.0, 200.0, 0.0));
	if (!TestNotNull(TEXT("Second item"), Other))
	{
		return false;
	}
	const FTransform ItemBefore = Item->GetActorTransform();
	const FTransform OtherBefore = Other->GetActorTransform();
	Item->SetActorLocation(Moved + FVector(0.0, 50.0, 0.0));
	Other->SetActorLocation(FVector(0.0, 250.0, 0.0));
	const FStageTransformChange GroupChanges[] = { { Item, ItemBefore }, { Other, OtherBefore } };
	const int32 StepsBeforeGroup = Stage.History->GetUndoCount();
	Stage.EditHistory->RecordTransformChanges(GroupChanges);
	TestEqual(TEXT("A group move is one step"), Stage.History->GetUndoCount(), StepsBeforeGroup + 1);

	// Undo walks a group step newest first, so Other is undone before Item refuses: Other must be rolled back.
	FScopedStage::SetLocked(*Item, true);
	TestEqual(TEXT("Group undo with one locked item is refused"), Str(Stage.EditHistory->Undo()), Str(EStageCommandResult::Refused));
	TestTrue(TEXT("... the item undone first was rolled back"), Other->GetActorLocation().Equals(FVector(0.0, 250.0, 0.0)));
	TestTrue(TEXT("... the locked item did not move"), Item->GetActorLocation().Equals(Moved + FVector(0.0, 50.0, 0.0)));
	FScopedStage::SetLocked(*Item, false);
	TestEqual(TEXT("Group undo once unlocked"), Str(Stage.EditHistory->Undo()), Str(EStageCommandResult::Succeeded));
	TestTrue(TEXT("... both back"), Item->GetActorTransform().Equals(ItemBefore) && Other->GetActorTransform().Equals(OtherBefore));

	// A step that can never apply (a damaged, out-of-range transform) is dropped instead of being offered forever.
	const FVector FarAway(5.0e6, 0.0, 0.0);
	Stage.MoveAndRecord(*Item, FarAway);
	TestEqual(TEXT("Undo back from far away"), Str(Stage.EditHistory->Undo()), Str(EStageCommandResult::Succeeded));
	const int32 RedoSteps = Stage.History->GetRedoCount();
	TestEqual(TEXT("Redo to an invalid position is dropped"), Str(Stage.EditHistory->Redo()), Str(EStageCommandResult::Invalid));
	TestEqual(TEXT("... and removed from the redo stack"), Stage.History->GetRedoCount(), RedoSteps - 1);
	TestTrue(TEXT("... the item stays where it was"), StageTransformRules::IsSaneTransform(Item->GetActorTransform()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageHistoryTransactionTest, "StageCraft.History.Transaction", StageHistoryWorldTests::Flags)

bool FStageHistoryTransactionTest::RunTest(const FString& Parameters)
{
	using namespace StageHistoryWorldTests;

	FScopedStage Stage;
	if (!TestNotNull(TEXT("History component"), Stage.EditHistory) || !TestNotNull(TEXT("History subsystem"), Stage.History))
	{
		return false;
	}
	AModularBaseActor* Item = Stage.SpawnItem(FVector::ZeroVector);
	AModularBaseActor* Other = Stage.SpawnItem(FVector(0.0, 300.0, 0.0));
	if (!TestNotNull(TEXT("Items"), Item) || !TestNotNull(TEXT("Items"), Other))
	{
		return false;
	}

	// A slider drag: fifty value changes, each validated and applied and recorded as it happens, become one step.
	TestTrue(TEXT("A transaction opens"), Stage.EditHistory->BeginTransaction());
	TestFalse(TEXT("... only one at a time"), Stage.EditHistory->BeginTransaction());
	for (int32 Index = 1; Index <= 50; ++Index)
	{
		Stage.MoveAndRecord(*Item, FVector(Index * 10.0, 0.0, 0.0));
	}
	TestEqual(TEXT("Nothing is recorded while the drag runs"), Stage.History->GetUndoCount(), 0);
	Stage.EditHistory->EndTransaction();
	TestFalse(TEXT("The transaction closed"), Stage.EditHistory->IsTransactionOpen());
	TestEqual(TEXT("The whole drag is exactly one step"), Stage.History->GetUndoCount(), 1);
	TestEqual(TEXT("Undo"), Str(Stage.EditHistory->Undo()), Str(EStageCommandResult::Succeeded));
	TestTrue(TEXT("... goes back to before the drag, not one move back"), Item->GetActorLocation().Equals(FVector::ZeroVector));
	TestEqual(TEXT("Redo"), Str(Stage.EditHistory->Redo()), Str(EStageCommandResult::Succeeded));
	TestTrue(TEXT("... goes to where the drag ended"), Item->GetActorLocation().Equals(FVector(500.0, 0.0, 0.0)));

	// A group drag in a transaction: both items, one step.
	Stage.EditHistory->BeginTransaction();
	for (int32 Index = 1; Index <= 10; ++Index)
	{
		const FStageTransformChange Changes[] = { { Item, Item->GetActorTransform() }, { Other, Other->GetActorTransform() } };
		Item->AddActorWorldOffset(FVector(0.0, 0.0, 5.0));
		Other->AddActorWorldOffset(FVector(0.0, 0.0, 5.0));
		Stage.EditHistory->RecordTransformChanges(Changes);
	}
	Stage.EditHistory->EndTransaction();
	TestEqual(TEXT("A group drag is one step too"), Stage.History->GetUndoCount(), 2);
	Stage.EditHistory->Undo();
	TestEqual(TEXT("... undone together (first item)"), Item->GetActorLocation().Z, 0.0);
	TestEqual(TEXT("... undone together (second item)"), Other->GetActorLocation().Z, 0.0);

	// A drag that ends where it started records nothing.
	const int32 StepsBefore = Stage.History->GetUndoCount();
	Stage.EditHistory->BeginTransaction();
	Stage.MoveAndRecord(*Item, Item->GetActorLocation() + FVector(30.0, 0.0, 0.0));
	Stage.MoveAndRecord(*Item, Item->GetActorLocation() - FVector(30.0, 0.0, 0.0));
	Stage.EditHistory->EndTransaction();
	TestEqual(TEXT("A drag back to the start is no step"), Stage.History->GetUndoCount(), StepsBefore);

	// Undo while a drag is still open: the drag becomes its step first, so undo reverts the drag rather than an older step.
	const FVector BeforeOpenDrag = Item->GetActorLocation();
	Stage.EditHistory->BeginTransaction();
	Stage.MoveAndRecord(*Item, BeforeOpenDrag + FVector(0.0, 40.0, 0.0));
	TestEqual(TEXT("Undo during a drag"), Str(Stage.EditHistory->Undo()), Str(EStageCommandResult::Succeeded));
	TestFalse(TEXT("... closed the transaction"), Stage.EditHistory->IsTransactionOpen());
	TestTrue(TEXT("... and reverted the drag"), Item->GetActorLocation().Equals(BeforeOpenDrag));

	// Ending a transaction that is not open does nothing.
	const int32 StepsNow = Stage.History->GetUndoCount();
	Stage.EditHistory->EndTransaction();
	TestEqual(TEXT("A stray end records nothing"), Stage.History->GetUndoCount(), StepsNow);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageHistoryCuesTest, "StageCraft.History.Cues", StageHistoryWorldTests::Flags)

// The cue list against a real world (Docs/ADR/0011-cue-list-and-patch-sheet-export.md §2): the GameMode's cue rules, playback
// order and the External refusal, undo / redo of cue edits as whole-list steps, and cue edits marking the stage dirty.
bool FStageHistoryCuesTest::RunTest(const FString& Parameters)
{
	using namespace StageHistoryWorldTests;

	FScopedStage Stage;
	UShowControlSubsystem* Show = UWorld::GetSubsystem<UShowControlSubsystem>(Stage.World);
	UStageSessionSubsystem* Session = UWorld::GetSubsystem<UStageSessionSubsystem>(Stage.World);
	if (!TestNotNull(TEXT("Show control"), Show) || !TestNotNull(TEXT("Session"), Session) || !TestNotNull(TEXT("History"), Stage.History))
	{
		return false;
	}
	const auto Numbers = [Show]()
	{
		TArray<float> Result;
		for (const FShowCue& Cue : Show->GetCues())
		{
			Result.Add(Cue.Number);
		}
		return Result;
	};
	const auto Allowed = [&Stage](EStageCueRequest Request, float Number)
	{
		return Stage.GameMode->EvaluateCueRequest(Stage.Player, Request, Number).IsSuccess();
	};

	// Rules.
	TestTrue(TEXT("Rules: storing cue 1 is allowed"), Allowed(EStageCueRequest::Store, 1.f));
	TestFalse(TEXT("Rules: cue 0 is refused"), Allowed(EStageCueRequest::Store, 0.f));
	TestFalse(TEXT("Rules: a negative cue is refused"), Allowed(EStageCueRequest::Store, -2.f));
	TestFalse(TEXT("Rules: a NaN cue is refused"), Allowed(EStageCueRequest::Store, std::numeric_limits<float>::quiet_NaN()));
	TestFalse(TEXT("Rules: cue 10000 is refused"), Allowed(EStageCueRequest::Store, 10000.f));
	TestFalse(TEXT("Rules: updating a cue that does not exist is refused"), Allowed(EStageCueRequest::Update, 4.f));
	TestFalse(TEXT("Rules: deleting a cue that does not exist is refused"), Allowed(EStageCueRequest::Delete, 4.f));
	TestFalse(TEXT("Rules: a missing player is refused"), Stage.GameMode->EvaluateCueRequest(nullptr, EStageCueRequest::Store, 1.f).IsSuccess());

	// Store keeps the list sorted; decimals insert; re-storing a number replaces it rather than adding a second.
	TestFalse(TEXT("Store refuses an invalid number itself too"), Show->StoreCue(0.f, FText::GetEmpty(), 1.f));
	TestTrue(TEXT("Store 1"), Show->StoreCue(1.f, FText::FromString(TEXT("Walk-in")), 3.f));
	TestTrue(TEXT("Store 2"), Show->StoreCue(2.f, FText::GetEmpty(), 2.f));
	TestTrue(TEXT("Store 1.5"), Show->StoreCue(1.5f, FText::GetEmpty(), 900.f));
	TestTrue(TEXT("Re-store 2"), Show->StoreCue(2.0004f, FText::FromString(TEXT("Again")), 1.f));
	TestTrue(TEXT("Sorted, no duplicate"), Numbers() == TArray<float>({ 1.f, 1.5f, 2.f }));
	TestEqual(TEXT("A fade above the limit is clamped"), Show->FindCue(1.5f)->FadeTime, StageCueRules::MaxFadeTime);
	TestEqual(TEXT("Re-storing replaced the label"), Show->FindCue(2.f)->Label.ToString(), FString(TEXT("Again")));
	TestTrue(TEXT("Rules: updating an existing cue is allowed"), Allowed(EStageCueRequest::Update, 2.f));

	// Update changes label and fade only.
	TestTrue(TEXT("Update"), Show->UpdateCue(1.f, FText::FromString(TEXT("  Doors  ")), 4.f));
	TestEqual(TEXT("... label trimmed"), Show->FindCue(1.f)->Label.ToString(), FString(TEXT("Doors")));
	TestEqual(TEXT("... fade"), Show->FindCue(1.f)->FadeTime, 4.f);
	TestFalse(TEXT("Update of a missing cue"), Show->UpdateCue(7.f, FText::GetEmpty(), 1.f));

	// Playback: Go walks forward, Back walks back with no wrap, External refuses.
	TestFalse(TEXT("Back before any Go"), Show->Back());
	TestTrue(TEXT("Go"), Show->Go());
	TestEqual(TEXT("... cue 1"), Show->GetActiveCueNumber(), 1.f);
	TestTrue(TEXT("Go"), Show->Go());
	TestEqual(TEXT("... cue 1.5"), Show->GetActiveCueNumber(), 1.5f);
	TestTrue(TEXT("Back"), Show->Back());
	TestEqual(TEXT("... cue 1"), Show->GetActiveCueNumber(), 1.f);
	TestFalse(TEXT("Back at the first cue"), Show->Back());
	TestTrue(TEXT("Go To 2"), Show->GoToCue(2.f));
	TestFalse(TEXT("Go after the last cue"), Show->Go());
	Show->SetControlSource(EStageControlSource::External);
	TestFalse(TEXT("Rules: playback under external DMX is refused"), Allowed(EStageCueRequest::Play, 0.f));
	TestTrue(TEXT("Rules: storing under external DMX is allowed"), Allowed(EStageCueRequest::Store, 3.f));
	TestFalse(TEXT("Rules: effects under external DMX are refused (Docs/ADR/0027)"), Allowed(EStageCueRequest::Effects, 0.f));
	TestFalse(TEXT("Go To under external DMX"), Show->GoToCue(1.f));
	Show->SetControlSource(EStageControlSource::Internal);
	TestTrue(TEXT("Rules: effects under internal control are allowed"), Allowed(EStageCueRequest::Effects, 0.f));

	// ReplaceCues (undo) keeps playback; SetCues (loading) resets it and repairs the list.
	const TArray<FShowCue> Snapshot = Show->GetCues();
	Show->ReplaceCues(Snapshot);
	TestEqual(TEXT("ReplaceCues keeps the active cue"), Show->GetActiveCueNumber(), 2.f);
	TArray<FShowCue> Damaged = Snapshot;
	Damaged.Add(Snapshot[0]);
	Damaged.AddDefaulted_GetRef().Number = -1.f;
	Show->SetCues(Damaged);
	TestTrue(TEXT("SetCues drops duplicates and invalid numbers"), Numbers() == TArray<float>({ 1.f, 1.5f, 2.f }));
	TestTrue(TEXT("SetCues resets playback"), Show->GetActiveCueNumber() < 0.f);

	// Undo / redo of cue edits, recorded the way the controller records them; and cue edits make the stage dirty.
	Session->MarkClean();
	const TArray<FShowCue> BeforeDelete = Show->GetCues();
	TestTrue(TEXT("Delete 1.5"), Show->DeleteCue(1.5f));
	TestTrue(TEXT("A cue edit makes the stage dirty"), Session->IsDirty());
	Stage.EditHistory->RecordCueListChange(FText::FromString(TEXT("Delete Cue 1.5")), BeforeDelete, Show->GetCues());
	TestEqual(TEXT("One step"), Stage.History->GetUndoCount(), 1);
	TestEqual(TEXT("Undo the delete"), Str(Stage.EditHistory->Undo()), Str(EStageCommandResult::Succeeded));
	TestTrue(TEXT("... cue 1.5 is back"), Show->FindCue(1.5f) != nullptr);
	TestEqual(TEXT("Redo the delete"), Str(Stage.EditHistory->Redo()), Str(EStageCommandResult::Succeeded));
	TestTrue(TEXT("... gone again"), Show->FindCue(1.5f) == nullptr);

	// A cue edit while an inspector drag is open: the drag becomes its own step first, they never merge.
	AModularBaseActor* Item = Stage.SpawnItem(FVector::ZeroVector);
	if (TestNotNull(TEXT("Item"), Item))
	{
		const int32 Steps = Stage.History->GetUndoCount();
		Stage.EditHistory->BeginTransaction();
		Stage.MoveAndRecord(*Item, FVector(50.0, 0.0, 0.0));
		const TArray<FShowCue> BeforeStore = Show->GetCues();
		Show->StoreCue(5.f, FText::GetEmpty(), 1.f);
		Stage.EditHistory->RecordCueListChange(FText::FromString(TEXT("Store Cue 5")), BeforeStore, Show->GetCues());
		TestFalse(TEXT("The cue edit closed the open drag"), Stage.EditHistory->IsTransactionOpen());
		TestEqual(TEXT("... drag and cue edit are two steps"), Stage.History->GetUndoCount(), Steps + 2);
		Stage.EditHistory->Undo();
		TestTrue(TEXT("... undo removes the cue only"), Show->FindCue(5.f) == nullptr && Item->GetActorLocation().Equals(FVector(50.0, 0.0, 0.0)));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageHistoryEnvironmentTest, "StageCraft.History.Environment", StageHistoryWorldTests::Flags)

// Environment steps against a real world (Docs/ADR/0016-ai-assistant.md §2.4): a recorded change undoes and redoes the whole
// settings, an unchanged environment records nothing, the stage is marked dirty, and an open drag is closed first.
bool FStageHistoryEnvironmentTest::RunTest(const FString& Parameters)
{
	using namespace StageHistoryWorldTests;

	FScopedStage Stage;
	UStageEnvironmentSubsystem* Environment = UWorld::GetSubsystem<UStageEnvironmentSubsystem>(Stage.World);
	UStageSessionSubsystem* Session = UWorld::GetSubsystem<UStageSessionSubsystem>(Stage.World);
	if (!TestNotNull(TEXT("Environment"), Environment) || !TestNotNull(TEXT("Session"), Session) || !TestNotNull(TEXT("History"), Stage.History))
	{
		return false;
	}

	const FStageEnvironmentSettings Before = Environment->GetSettings();
	FStageEnvironmentSettings Wanted = StageEnvironment::ApplyWeatherPreset(Before, EStageWeatherPreset::Rain);
	Wanted.TimeOfDay = 20.5f;
	Environment->SetSettings(Wanted);
	const FStageEnvironmentSettings After = Environment->GetSettings();
	Session->MarkClean();
	Stage.EditHistory->RecordEnvironmentChange(FText::FromString(TEXT("Assistant: weather rain")), Before, After);
	TestEqual(TEXT("One step"), Stage.History->GetUndoCount(), 1);
	TestEqual(TEXT("... named"), Stage.History->GetUndoDescription().ToString(), FString(TEXT("Assistant: weather rain")));

	TestEqual(TEXT("Undo"), Str(Stage.EditHistory->Undo()), Str(EStageCommandResult::Succeeded));
	TestTrue(TEXT("... the whole environment is back"), Environment->GetSettings().Equals(Before));
	TestTrue(TEXT("... the stage is dirty"), Session->IsDirty());
	TestEqual(TEXT("Redo"), Str(Stage.EditHistory->Redo()), Str(EStageCommandResult::Succeeded));
	TestTrue(TEXT("... rain at 20:30 again"), Environment->GetSettings().Equals(After));
	TestTrue(TEXT("... rain preset"), StageEnvironment::FindWeatherPreset(Environment->GetSettings()) == EStageWeatherPreset::Rain);

	// An unchanged environment is not a step.
	Stage.EditHistory->RecordEnvironmentChange(FText::FromString(TEXT("No change")), After, After);
	TestEqual(TEXT("No-op not recorded"), Stage.History->GetUndoCount(), 1);

	// A change while a transaction is open belongs to it (ADR 0009 §9): one step with the item's move, undone together.
	AModularBaseActor* Item = Stage.SpawnItem(FVector::ZeroVector);
	if (TestNotNull(TEXT("Item"), Item))
	{
		const FVector Placed = Item->GetActorLocation();
		const int32 Steps = Stage.History->GetUndoCount();
		Stage.EditHistory->BeginTransaction();
		Stage.MoveAndRecord(*Item, FVector(50.0, 0.0, 0.0));
		FStageEnvironmentSettings Foggy = StageEnvironment::ApplyWeatherPreset(After, EStageWeatherPreset::Fog);
		Environment->SetSettings(Foggy);
		Stage.EditHistory->RecordEnvironmentChange(FText::FromString(TEXT("Weather: Fog")), After, Environment->GetSettings());
		TestTrue(TEXT("The environment change kept the transaction open"), Stage.EditHistory->IsTransactionOpen());
		TestEqual(TEXT("... nothing recorded yet"), Stage.History->GetUndoCount(), Steps);
		Stage.EditHistory->EndTransaction();
		TestEqual(TEXT("... one step"), Stage.History->GetUndoCount(), Steps + 1);
		Stage.EditHistory->Undo();
		TestTrue(TEXT("... undo restores the weather and the item"), Environment->GetSettings().Equals(After) && Item->GetActorLocation().Equals(Placed));
		Stage.EditHistory->Redo();
		TestTrue(TEXT("... redo brings both back"), StageEnvironment::FindWeatherPreset(Environment->GetSettings()) == EStageWeatherPreset::Fog
			&& Item->GetActorLocation().Equals(FVector(50.0, 0.0, 0.0)));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageHistoryEnvironmentDragTest, "StageCraft.History.EnvironmentDrag", StageHistoryWorldTests::Flags)

// An Environment panel slider drag (ADR 0009 §9): the panel writes on every move inside one edit transaction, as
// AModularPlayerController::RequestSetEnvironment does (apply, then record the stored before / after). The drag is one step
// named by the slider, from where it was grabbed to where it was let go; a drag back to the start is no step at all.
bool FStageHistoryEnvironmentDragTest::RunTest(const FString& Parameters)
{
	using namespace StageHistoryWorldTests;

	FScopedStage Stage;
	UStageEnvironmentSubsystem* Environment = UWorld::GetSubsystem<UStageEnvironmentSubsystem>(Stage.World);
	if (!TestNotNull(TEXT("Environment"), Environment) || !TestNotNull(TEXT("History"), Stage.History))
	{
		return false;
	}
	const auto Move = [&](float TimeOfDay)
	{
		const FStageEnvironmentSettings Before = Environment->GetSettings();
		FStageEnvironmentSettings Wanted = Before;
		Wanted.TimeOfDay = TimeOfDay;
		Environment->SetSettings(Wanted);
		Stage.EditHistory->RecordEnvironmentChange(FText::FromString(TEXT("Time of day")), Before, Environment->GetSettings());
	};

	FStageEnvironmentSettings Start = Environment->GetSettings();
	Start.TimeOfDay = 12.f;
	Environment->SetSettings(Start);
	Start = Environment->GetSettings();

	TestTrue(TEXT("Grab: the transaction opens"), Stage.EditHistory->BeginTransaction());
	for (const float Time : { 13.f, 15.5f, 18.f, 20.25f })
	{
		Move(Time);
	}
	TestEqual(TEXT("Mid-drag: no step yet"), Stage.History->GetUndoCount(), 0);
	TestEqual(TEXT("... the sky follows the slider live"), Environment->GetSettings().TimeOfDay, 20.25f);
	Stage.EditHistory->EndTransaction();
	TestEqual(TEXT("Release: four moves are one step"), Stage.History->GetUndoCount(), 1);
	TestEqual(TEXT("... named by the slider"), Stage.History->GetUndoDescription().ToString(), FString(TEXT("Time of day")));

	TestEqual(TEXT("Undo"), Str(Stage.EditHistory->Undo()), Str(EStageCommandResult::Succeeded));
	TestTrue(TEXT("... back to where it was grabbed (12:00)"), Environment->GetSettings().Equals(Start));
	TestEqual(TEXT("Redo"), Str(Stage.EditHistory->Redo()), Str(EStageCommandResult::Succeeded));
	TestEqual(TEXT("... where it was let go (20:15)"), Environment->GetSettings().TimeOfDay, 20.25f);

	// Dragged away and back to the same value: nothing to undo.
	const FStageEnvironmentSettings Settled = Environment->GetSettings();
	Stage.EditHistory->BeginTransaction();
	Move(9.f);
	Move(Settled.TimeOfDay);
	Stage.EditHistory->EndTransaction();
	TestEqual(TEXT("A drag back to the start is no step"), Stage.History->GetUndoCount(), 1);

	// A second drag is a second step; undo takes back only the latest.
	Stage.EditHistory->BeginTransaction();
	Move(6.f);
	Stage.EditHistory->EndTransaction();
	TestEqual(TEXT("A second drag is its own step"), Stage.History->GetUndoCount(), 2);
	Stage.EditHistory->Undo();
	TestTrue(TEXT("... its undo leaves the first drag in place"), Environment->GetSettings().Equals(Settled));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageHistoryDuplicateTest, "StageCraft.History.Duplicate", StageHistoryWorldTests::Flags)

bool FStageHistoryDuplicateTest::RunTest(const FString& Parameters)
{
	using namespace StageHistoryWorldTests;

	FScopedStage Stage;
	USpawnSystemComponent* Spawner = Stage.EditHistory->GetOwner()->FindComponentByClass<USpawnSystemComponent>();
	UBaseItemData* Crate = LoadObject<UBaseItemData>(nullptr, TEXT("/Game/StageCraft/Items/DA_Test_Crate.DA_Test_Crate"));
	UBaseItemData* Fixture = LoadObject<UBaseItemData>(nullptr, TEXT("/Game/StageCraft/Fixtures/DA_Fixture_Beam.DA_Fixture_Beam"));
	if (!TestNotNull(TEXT("Spawn system"), Spawner) || !TestNotNull(TEXT("Crate item"), Crate) || !TestNotNull(TEXT("Fixture item"), Fixture))
	{
		return false;
	}

	AModularBaseActor* Box = Spawner->SpawnItem(Crate, FTransform(FVector(0.0, 0.0, 0.0)));
	ALightingFixtureActor* Light = Cast<ALightingFixtureActor>(Spawner->SpawnItem(Fixture, FTransform(FVector(0.0, 500.0, 0.0))));
	if (!TestNotNull(TEXT("A crate is placed"), Box) || !TestNotNull(TEXT("A fixture is placed"), Light))
	{
		return false;
	}
	// A setting that must travel with the copy.
	IStageParameterInterface::Execute_SetParameterValue(Box, StageCraftTags::Param_Info_Label, FStageParameterValue::MakeText(FText::FromString(TEXT("Stage Left Crate"))));
	const int32 StepsBefore = Stage.History->GetUndoCount();
	const int32 ItemsBefore = UWorld::GetSubsystem<UStageSessionSubsystem>(Stage.World)->GetPlacedItems().Num();

	AddInfo(TEXT("Two items duplicate as one step: new identities, the same settings, one grid step aside."));
	const FVector Offset(100.0, 0.0, 0.0);
	int32 Refused = 0;
	const TArray<AModularBaseActor*> Copies = Stage.EditHistory->DuplicateItems({ Box, Light }, Offset, Refused);
	if (!TestEqual(TEXT("Two copies"), Copies.Num(), 2) || !TestEqual(TEXT("none refused"), Refused, 0))
	{
		return false;
	}
	TestEqual(TEXT("One undo step"), Stage.History->GetUndoCount(), StepsBefore + 1);
	TestTrue(TEXT("The crate copy has its own id"), Copies[0]->GetInstanceId().IsValid() && Copies[0]->GetInstanceId() != Box->GetInstanceId());
	TestTrue(TEXT("and sits one step aside"), Copies[0]->GetActorLocation().Equals(Box->GetActorLocation() + Offset));
	TestTrue(TEXT("with the same catalog item"), Copies[0]->GetItemData() == Crate);
	FStageParameterValue Label;
	TestTrue(TEXT("and the same settings (its label)"), IStageParameterInterface::Execute_GetParameterValue(Copies[0], StageCraftTags::Param_Info_Label, Label)
		&& Label.Text.ToString() == TEXT("Stage Left Crate"));
	const ALightingFixtureActor* LightCopy = Cast<ALightingFixtureActor>(Copies[1]);
	if (TestNotNull(TEXT("The fixture copy is a fixture"), LightCopy))
	{
		TestTrue(FString::Printf(TEXT("with its own fixture ID (%d, source %d)"), LightCopy->GetFixtureId(), Light->GetFixtureId()),
			LightCopy->GetFixtureId() > 0 && LightCopy->GetFixtureId() != Light->GetFixtureId());
		const FStageDMXPatch SourcePatch = Light->GetPatch();
		const FStageDMXPatch CopyPatch = LightCopy->GetPatch();
		const bool bOverlaps = SourcePatch.IsPatched() && CopyPatch.IsPatched() && SourcePatch.Universe == CopyPatch.Universe
			&& CopyPatch.Address < SourcePatch.Address + Light->GetDMXFootprint() && SourcePatch.Address < CopyPatch.Address + LightCopy->GetDMXFootprint();
		TestFalse(FString::Printf(TEXT("and a DMX address that does not overlap the source's (%d.%d vs %d.%d)"), CopyPatch.Universe, CopyPatch.Address, SourcePatch.Universe, SourcePatch.Address), bOverlaps);
	}
	TestEqual(TEXT("Two more items on stage"), UWorld::GetSubsystem<UStageSessionSubsystem>(Stage.World)->GetPlacedItems().Num(), ItemsBefore + 2);

	const FGuid FirstCopyId = Copies[0]->GetInstanceId();
	TestEqual(TEXT("Undo removes both copies"), Str(Stage.EditHistory->Undo()), Str(EStageCommandResult::Succeeded));
	TestEqual(TEXT("leaving the originals"), UWorld::GetSubsystem<UStageSessionSubsystem>(Stage.World)->GetPlacedItems().Num(), ItemsBefore);
	TestTrue(TEXT("which are untouched"), IsValid(Box) && IsValid(Light) && Box->GetActorLocation().IsNearlyZero());
	TestEqual(TEXT("Redo places them again"), Str(Stage.EditHistory->Redo()), Str(EStageCommandResult::Succeeded));
	TestEqual(TEXT("both"), UWorld::GetSubsystem<UStageSessionSubsystem>(Stage.World)->GetPlacedItems().Num(), ItemsBefore + 2);
	TestTrue(TEXT("with the same identity as before the undo"), UWorld::GetSubsystem<UStageSessionSubsystem>(Stage.World)->GetPlacedItems().ContainsByPredicate(
		[&FirstCopyId](const AModularBaseActor* Item) { return Item && Item->GetInstanceId() == FirstCopyId; }));

	AddInfo(TEXT("The placement rules refuse the second copy: one placed, one refused, and the step holds only the placed one."));
	int32 Calls = 0;
	Spawner->PlacementValidator.BindLambda([&Calls](const UBaseItemData&, int32)
	{
		return ++Calls == 2 ? FStageEconomyResultInfo::Fail(EStageEconomyResult::InvalidRequest, FText::FromString(TEXT("Budget reached"))) : FStageEconomyResultInfo::Ok();
	});
	const int32 StepsBeforeRefusal = Stage.History->GetUndoCount();
	const int32 ItemsBeforeRefusal = UWorld::GetSubsystem<UStageSessionSubsystem>(Stage.World)->GetPlacedItems().Num();
	const TArray<AModularBaseActor*> Partial = Stage.EditHistory->DuplicateItems({ Box, Light }, Offset * 3.0, Refused);
	Spawner->PlacementValidator.Unbind();
	TestEqual(TEXT("One copy placed"), Partial.Num(), 1);
	TestEqual(TEXT("one refused"), Refused, 1);
	TestEqual(TEXT("One step"), Stage.History->GetUndoCount(), StepsBeforeRefusal + 1);
	TestEqual(TEXT("Undo removes exactly the placed copy"), Str(Stage.EditHistory->Undo()), Str(EStageCommandResult::Succeeded));
	TestEqual(TEXT("back to the count before"), UWorld::GetSubsystem<UStageSessionSubsystem>(Stage.World)->GetPlacedItems().Num(), ItemsBeforeRefusal);

	TestEqual(TEXT("Nothing to duplicate: no step"), Stage.EditHistory->DuplicateItems({}, Offset, Refused).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageSceneSaveFlowTest, "StageCraft.Scene.SaveFlow", StageHistoryWorldTests::Flags)

bool FStageSceneSaveFlowTest::RunTest(const FString& Parameters)
{
	using namespace StageHistoryWorldTests;

	// Every scene file in a temporary folder, never the user's (the component reads the folder when it begins play).
	const FString Root = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::AutomationTransientDir(), TEXT("StageSaveFlow"), FGuid::NewGuid().ToString()));
	ON_SCOPE_EXIT { IFileManager::Get().DeleteDirectory(*Root, /*RequireExists*/ false, /*Tree*/ true); };
	FStageScopedDataRoot DataRoot(Root);

	FScopedStage Stage;
	AActor* Owner = Stage.EditHistory->GetOwner();
	UStageSceneComponent* Scenes = NewObject<UStageSceneComponent>(Owner);
	Scenes->RegisterComponent();
	USpawnSystemComponent* Spawner = Owner->FindComponentByClass<USpawnSystemComponent>();
	UStageSessionSubsystem* Session = UWorld::GetSubsystem<UStageSessionSubsystem>(Stage.World);
	UBaseItemData* Crate = LoadObject<UBaseItemData>(nullptr, TEXT("/Game/StageCraft/Items/DA_Test_Crate.DA_Test_Crate"));
	if (!TestNotNull(TEXT("Session"), Session) || !TestNotNull(TEXT("Spawn system"), Spawner) || !TestNotNull(TEXT("Crate item"), Crate))
	{
		return false;
	}
	const auto WaitForSave = [Scenes]()
	{
		const double Deadline = FPlatformTime::Seconds() + 10.0;
		while (Scenes->IsBusy() && FPlatformTime::Seconds() < Deadline)
		{
			FTaskGraphInterface::Get().ProcessThreadUntilIdle(ENamedThreads::GameThread);
			FPlatformProcess::Sleep(0.005f);
		}
		return !Scenes->IsBusy();
	};

	Spawner->SpawnItem(Crate, FTransform(FVector::ZeroVector));
	TestTrue(TEXT("A placement makes the stage unsaved"), Session->IsDirty());
	TestEqual(TEXT("A save needs a valid name"), UEnum::GetValueAsString(Scenes->SaveScene(TEXT(""))), UEnum::GetValueAsString(EStageSceneResult::InvalidName));

	AddInfo(TEXT("Saved: written in the background, then the stage is clean and named."));
	const FString Name = TEXT("Quick Save Flow");
	TestEqual(TEXT("The save starts"), UEnum::GetValueAsString(Scenes->SaveScene(Name)), UEnum::GetValueAsString(EStageSceneResult::Success));
	TestEqual(TEXT("A second save meanwhile is Busy"), UEnum::GetValueAsString(Scenes->SaveScene(Name)), UEnum::GetValueAsString(EStageSceneResult::Busy));
	TestTrue(TEXT("The save finishes"), WaitForSave());
	TestTrue(TEXT("The file is there"), FStageSceneStore(FStageSceneStore::GetDefaultDirectory()).SceneExists(Name));
	TestFalse(TEXT("The stage is clean"), Session->IsDirty());
	TestEqual(TEXT("and carries the scene name"), Session->GetSceneName(), Name);

	AddInfo(TEXT("An edit while the file is being written keeps the stage unsaved: the file has the stage as it was."));
	Spawner->SpawnItem(Crate, FTransform(FVector(200.0, 0.0, 0.0)));
	TestEqual(TEXT("The save starts"), UEnum::GetValueAsString(Scenes->SaveScene(Name)), UEnum::GetValueAsString(EStageSceneResult::Success));
	Spawner->SpawnItem(Crate, FTransform(FVector(400.0, 0.0, 0.0)));
	TestTrue(TEXT("The save finishes"), WaitForSave());
	TestTrue(TEXT("The stage is still unsaved"), Session->IsDirty());
	FStageSceneDocument Written;
	FStageSceneParseReport Report;
	TestTrue(TEXT("The file reads back"), FStageSceneStore(FStageSceneStore::GetDefaultDirectory()).Load(Name, Written, Report) == EStageSceneResult::Success);
	TestEqual(TEXT("with the two items placed before the save, not the third"), Written.Items.Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageHistoryItemParametersTest, "StageCraft.History.ItemParameters", StageHistoryWorldTests::Flags)

// Every item edit through the request bridge is an undo step (STATE.md #112): which parameters the controller records
// (StageCraftTags::IsUndoableItemParameter), and that label, visibility and lock steps undo and redo through the session.
bool FStageHistoryItemParametersTest::RunTest(const FString& Parameters)
{
	using namespace StageHistoryWorldTests;
	using namespace StageCraftTags;

	// Recorded: everything an inspector, the Outliner or the Patch panel edits that has no other history path.
	const TArray<FGameplayTag> Recorded = { Param_Info_Label, Param_Info_Visible, Param_Info_Locked, Param_Audio_Gain, Param_Audio_Mute, Param_Patch_Address,
		Param_Patch_Mode, Param_Span_Length, Param_Deck_Height };
	for (const FGameplayTag& Tag : Recorded)
	{
		TestTrue(FString::Printf(TEXT("%s is an undo step of its own"), *Tag.ToString()), IsUndoableItemParameter(Tag));
	}
	// Not recorded here: the transform, the type and a fixture's look have their own steps; an empty tag is nothing.
	const TArray<FGameplayTag> RecordedElsewhere = { Param_Transform_Location, Param_Transform_Rotation, Param_Transform_Scale, Param_Info_Type,
		Attribute_Dimmer, Attribute_Pan, Param_Fixture_Gel, FGameplayTag() };
	for (const FGameplayTag& Tag : RecordedElsewhere)
	{
		TestFalse(FString::Printf(TEXT("%s is recorded elsewhere (or not at all)"), *Tag.ToString()), IsUndoableItemParameter(Tag));
	}

	FScopedStage Stage;
	USpawnSystemComponent* Spawner = Stage.EditHistory->GetOwner()->FindComponentByClass<USpawnSystemComponent>();
	UStageSessionSubsystem* Session = UWorld::GetSubsystem<UStageSessionSubsystem>(Stage.World);
	UBaseItemData* Crate = LoadObject<UBaseItemData>(nullptr, TEXT("/Game/StageCraft/Items/DA_Test_Crate.DA_Test_Crate"));
	if (!TestNotNull(TEXT("Spawn system"), Spawner) || !TestNotNull(TEXT("Session"), Session) || !TestNotNull(TEXT("Crate item"), Crate))
	{
		return false;
	}
	AModularBaseActor* Box = Spawner->SpawnItem(Crate, FTransform(FVector(0.0, 0.0, 0.0)));
	AModularBaseActor* Other = Spawner->SpawnItem(Crate, FTransform(FVector(0.0, 300.0, 0.0)));
	if (!TestNotNull(TEXT("A crate is placed"), Box) || !TestNotNull(TEXT("A second crate is placed"), Other))
	{
		return false;
	}

	// The controller's order: read the value before, apply it through the session, record.
	const auto EditAndRecord = [&Stage, Session](AModularBaseActor& Item, const FGameplayTag& Tag, const FStageParameterValue& Value)
	{
		FStageParameterValue Before;
		IStageParameterInterface::Execute_GetParameterValue(&Item, Tag, Before);
		const bool bApplied = Session->ApplyParameterChange(&Item, Tag, Value);
		Stage.EditHistory->RecordParameterChange(&Item, Tag, FText::FromString(Tag.ToString()), Before);
		return bApplied;
	};
	const auto LabelOf = [](AModularBaseActor& Item) { return Item.GetInstanceLabel().ToString(); };

	// Label.
	const FString OriginalLabel = LabelOf(*Box);
	const int32 Steps = Stage.History->GetUndoCount();
	TestTrue(TEXT("Rename applied"), EditAndRecord(*Box, Param_Info_Label, FStageParameterValue::MakeText(FText::FromString(TEXT("Downstage Crate")))));
	TestEqual(TEXT("A rename is one step"), Stage.History->GetUndoCount(), Steps + 1);
	TestEqual(TEXT("Undo rename"), Str(Stage.EditHistory->Undo()), Str(EStageCommandResult::Succeeded));
	TestEqual(TEXT("... the old label is back"), LabelOf(*Box), OriginalLabel);
	TestEqual(TEXT("Redo rename"), Str(Stage.EditHistory->Redo()), Str(EStageCommandResult::Succeeded));
	TestEqual(TEXT("... the new label again"), LabelOf(*Box), FString(TEXT("Downstage Crate")));

	// Renaming to the same label records nothing.
	const int32 StepsBeforeSame = Stage.History->GetUndoCount();
	EditAndRecord(*Box, Param_Info_Label, FStageParameterValue::MakeText(FText::FromString(TEXT("Downstage Crate"))));
	TestEqual(TEXT("An unchanged label is no step"), Stage.History->GetUndoCount(), StepsBeforeSame);

	// Lock: undoing a lock unlocks.
	TestTrue(TEXT("Lock applied"), EditAndRecord(*Box, Param_Info_Locked, FStageParameterValue::MakeBool(true)) && Box->IsTransformLocked());
	TestEqual(TEXT("Undo lock"), Str(Stage.EditHistory->Undo()), Str(EStageCommandResult::Succeeded));
	TestFalse(TEXT("... unlocked again"), Box->IsTransformLocked());

	// The Outliner's group eye: two items hidden in one transaction are one step, and undo shows both.
	const int32 StepsBeforeHide = Stage.History->GetUndoCount();
	Stage.EditHistory->BeginTransaction();
	EditAndRecord(*Box, Param_Info_Visible, FStageParameterValue::MakeBool(false));
	EditAndRecord(*Other, Param_Info_Visible, FStageParameterValue::MakeBool(false));
	Stage.EditHistory->EndTransaction();
	TestTrue(TEXT("Both hidden"), Box->IsHiddenOnStage() && Other->IsHiddenOnStage());
	TestEqual(TEXT("Hiding a group is one step"), Stage.History->GetUndoCount(), StepsBeforeHide + 1);
	TestEqual(TEXT("Undo hide"), Str(Stage.EditHistory->Undo()), Str(EStageCommandResult::Succeeded));
	TestTrue(TEXT("... both shown again"), !Box->IsHiddenOnStage() && !Other->IsHiddenOnStage());
	TestEqual(TEXT("Redo hide"), Str(Stage.EditHistory->Redo()), Str(EStageCommandResult::Succeeded));
	TestTrue(TEXT("... both hidden again"), Box->IsHiddenOnStage() && Other->IsHiddenOnStage());
	return true;
}

// A fixture's home position as item parameters (STATE.md #129): Home Pan / Home Tilt read and write the home look (the output mix's
// bottom layer, ADR 0025 §2), so the output follows unless the programmer holds pan / tilt; the GameMode judges them like any
// parameter; one recorded change undoes and redoes; a fixture without pan / tilt and a NaN are refused; values clamp to the range.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageHistoryHomePositionTest, "StageCraft.History.HomePosition", StageHistoryWorldTests::Flags)

bool FStageHistoryHomePositionTest::RunTest(const FString& Parameters)
{
	using namespace StageHistoryWorldTests;
	FScopedStage Stage;
	UShowControlSubsystem* Show = UWorld::GetSubsystem<UShowControlSubsystem>(Stage.World);
	UStageProgrammerSubsystem* Programmer = UWorld::GetSubsystem<UStageProgrammerSubsystem>(Stage.World);
	const auto SpawnFixture = [&Stage](bool bPanTilt)
	{
		ULightingFixtureData* Data = NewObject<ULightingFixtureData>(GetTransientPackage());
		Data->FixtureKind = bPanTilt ? EStageFixtureKind::MovingHeadBeam : EStageFixtureKind::LEDPar;
		Data->bHasPanTilt = bPanTilt;
		ALightingFixtureActor* Fixture = Stage.World->SpawnActorDeferred<ALightingFixtureActor>(ALightingFixtureActor::StaticClass(), FTransform::Identity);
		Fixture->InitializeFromItemData(Data);
		Fixture->FinishSpawning(FTransform::Identity);
		return Fixture;
	};
	ALightingFixtureActor* Mover = SpawnFixture(true);
	ALightingFixtureActor* Par = SpawnFixture(false);
	if (!TestNotNull(TEXT("Show"), Show) || !TestNotNull(TEXT("Programmer"), Programmer) || !TestNotNull(TEXT("Mover"), Mover) || !TestNotNull(TEXT("Par"), Par))
	{
		return false;
	}
	const FGameplayTag Pan = StageCraftTags::Attribute_Pan;
	const FGameplayTag Tilt = StageCraftTags::Attribute_Tilt;
	const FGameplayTag HomePan = StageCraftTags::Param_Fixture_HomePan;
	const FGameplayTag HomeTilt = StageCraftTags::Param_Fixture_HomeTilt;
	const auto Read = [](ALightingFixtureActor* Fixture, const FGameplayTag& Parameter, float& OutValue)
	{
		FStageParameterValue Value;
		const bool bRead = IStageParameterInterface::Execute_GetParameterValue(Fixture, Parameter, Value);
		OutValue = static_cast<float>(Value.Float);
		return bRead;
	};
	// What the controller does for a parameter: ask the GameMode, write, record the value before.
	const auto Edit = [this, &Stage](ALightingFixtureActor* Fixture, const FGameplayTag& Parameter, float Value)
	{
		const FStageParameterValue NewValue = FStageParameterValue::MakeFloat(Value);
		if (!Stage.GameMode->EvaluateParameterChange(Stage.Player, Fixture, Parameter, NewValue).IsSuccess())
		{
			return false;
		}
		FStageParameterValue Before;
		IStageParameterInterface::Execute_GetParameterValue(Fixture, Parameter, Before);
		if (!IStageParameterInterface::Execute_SetParameterValue(Fixture, Parameter, NewValue))
		{
			return false;
		}
		Stage.EditHistory->RecordParameterChange(Fixture, Parameter, FText::FromString(Parameter.ToString()), Before);
		return true;
	};

	float Value = 0.f;
	TestTrue(TEXT("A moving head has a Home Pan"), Read(Mover, HomePan, Value));
	TestEqual(TEXT("... at its home look's 0"), Value, 0.f);
	TestFalse(TEXT("A par has no Home Pan"), Read(Par, HomePan, Value));
	bool bListed = false;
	for (const FStageParameterSection& Section : IStageParameterInterface::Execute_GetParameterSections(Mover))
	{
		bListed |= Section.Parameters.ContainsByPredicate([&HomeTilt](const FStageParameterDescriptor& Row) { return Row.Id == HomeTilt; });
	}
	TestTrue(TEXT("The inspector lists Home Tilt"), bListed);

	// A home aim moves the fixture: the output follows the home look.
	TestTrue(TEXT("Home Pan 30 is accepted"), Edit(Mover, HomePan, 30.f));
	TestTrue(TEXT("Home Tilt -45 is accepted"), Edit(Mover, HomeTilt, -45.f));
	TestEqual(TEXT("The output pans"), Mover->GetAttribute(Pan), 30.f, 1e-3f);
	TestEqual(TEXT("The output tilts"), Mover->GetAttribute(Tilt), -45.f, 1e-3f);
	TestEqual(TEXT("The home look holds it"), Mover->GetHomeAttributes().FindRef(Tilt), -45.f, 1e-3f);

	// The programmer wins while it holds pan / tilt; clearing it shows the home aim again.
	Programmer->SetValues(Mover->GetFixtureId(), { { Tilt, 10.f } });
	TestEqual(TEXT("A programmer tilt wins over the home tilt"), Mover->GetAttribute(Tilt), 10.f, 1e-3f);
	TestTrue(TEXT("A home edit under it is still accepted"), Edit(Mover, HomeTilt, -50.f));
	TestEqual(TEXT("... and the programmer still wins"), Mover->GetAttribute(Tilt), 10.f, 1e-3f);
	Programmer->ClearAll();
	TestEqual(TEXT("CLEAR: back on the home tilt"), Mover->GetAttribute(Tilt), -50.f, 1e-3f);

	// Undo / redo of the recorded steps.
	TestEqual(TEXT("Undo the second tilt"), Str(Stage.EditHistory->Undo()), Str(EStageCommandResult::Succeeded));
	TestEqual(TEXT("... home tilt -45 again"), Mover->GetAttribute(Tilt), -45.f, 1e-3f);
	Stage.EditHistory->Undo();
	Stage.EditHistory->Undo();
	TestEqual(TEXT("Undo both: pan home at 0"), Mover->GetAttribute(Pan), 0.f, 1e-3f);
	TestEqual(TEXT("... tilt home at 0"), Mover->GetAttribute(Tilt), 0.f, 1e-3f);
	TestEqual(TEXT("Redo"), Str(Stage.EditHistory->Redo()), Str(EStageCommandResult::Succeeded));
	TestEqual(TEXT("... pan 30 again"), Mover->GetAttribute(Pan), 30.f, 1e-3f);

	// Refusals and clamping.
	TestFalse(TEXT("A par refuses a home pan"), Edit(Par, HomePan, 30.f));
	TestFalse(TEXT("NaN is refused"), Edit(Mover, HomeTilt, std::numeric_limits<float>::quiet_NaN()));
	float TiltMin = 0.f;
	float TiltMax = 0.f;
	Mover->GetFixtureData()->GetAttributeRange(Tilt, TiltMin, TiltMax);
	TestTrue(TEXT("A tilt past the range is accepted"), Edit(Mover, HomeTilt, TiltMax + 500.f));
	TestTrue(TEXT("... clamped to the range"), Read(Mover, HomeTilt, Value) && FMath::IsNearlyEqual(Value, TiltMax, 1e-3f));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
