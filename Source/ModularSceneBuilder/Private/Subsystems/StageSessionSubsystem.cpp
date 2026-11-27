// Copyright Epic Games, Inc. All Rights Reserved.

#include "Subsystems/StageSessionSubsystem.h"

#include "Actors/ModularBaseActor.h"
#include "Actors/StageDeckActor.h"
#include "Data/BaseItemData.h"
#include "Engine/World.h"
#include "Environment/StageEnvironmentSubsystem.h"
#include "Interaction/StageParameterInterface.h"
#include "ModularSceneBuilder.h"
#include "Sketch/StageSketchSubsystem.h"
#include "Subsystems/ShowControlSubsystem.h"
#include "Subsystems/StageProgrammerSubsystem.h"
#include "Subsystems/StageShowLibrarySubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(StageSessionSubsystem)

#define LOCTEXT_NAMESPACE "StageCraftSession"

bool UStageSessionSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	// Sessions exist while playing; editor and preview worlds have no player building a stage.
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UStageSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UStageEnvironmentSubsystem* Environment = Collection.InitializeDependency<UStageEnvironmentSubsystem>())
	{
		Environment->OnEnvironmentChanged.AddUniqueDynamic(this, &ThisClass::HandleEnvironmentChanged);
		BoundEnvironment = Environment;
	}
	if (UShowControlSubsystem* Show = Collection.InitializeDependency<UShowControlSubsystem>())
	{
		Show->OnCueListChanged.AddUniqueDynamic(this, &ThisClass::HandleShowDataChanged);
		Show->OnPlaybacksChanged.AddUniqueDynamic(this, &ThisClass::HandleShowDataChanged);
		BoundShowControl = Show;
	}
	if (UStageProgrammerSubsystem* Programmer = Collection.InitializeDependency<UStageProgrammerSubsystem>())
	{
		Programmer->OnValuesChanged.AddUniqueDynamic(this, &ThisClass::HandleShowDataChanged);
		BoundProgrammer = Programmer;
	}
	if (UStageShowLibrarySubsystem* Library = Collection.InitializeDependency<UStageShowLibrarySubsystem>())
	{
		Library->OnGroupsChanged.AddUniqueDynamic(this, &ThisClass::HandleShowDataChanged);
		Library->OnPalettesChanged.AddUniqueDynamic(this, &ThisClass::HandleShowDataChanged);
		BoundShowLibrary = Library;
	}
	// The sketch is saved with the scene (format version 13, Docs/ADR/0015 §5): drawing is an unsaved change like any other.
	if (UStageSketchSubsystem* Sketch = Collection.InitializeDependency<UStageSketchSubsystem>())
	{
		Sketch->OnSketchChanged.AddUniqueDynamic(this, &ThisClass::HandleShowDataChanged);
		BoundSketch = Sketch;
	}
}

void UStageSessionSubsystem::HandleShowDataChanged()
{
	// Same rule as the environment: only edits during play count (loading a scene marks it clean afterwards).
	const UWorld* World = GetWorld();
	if (World && World->GetBegunPlay())
	{
		SetDirty(true);
	}
}

void UStageSessionSubsystem::HandleEnvironmentChanged(const FStageEnvironmentSettings& Settings)
{
	// The same rule as items: an environment set up before play starts is the level's, not an edit.
	const UWorld* World = GetWorld();
	if (World && World->GetBegunPlay())
	{
		SetDirty(true);
	}
}

void UStageSessionSubsystem::Deinitialize()
{
	if (UStageEnvironmentSubsystem* Environment = BoundEnvironment.Get())
	{
		Environment->OnEnvironmentChanged.RemoveDynamic(this, &ThisClass::HandleEnvironmentChanged);
	}
	BoundEnvironment.Reset();
	if (UShowControlSubsystem* Show = BoundShowControl.Get())
	{
		Show->OnCueListChanged.RemoveDynamic(this, &ThisClass::HandleShowDataChanged);
		Show->OnPlaybacksChanged.RemoveDynamic(this, &ThisClass::HandleShowDataChanged);
	}
	BoundShowControl.Reset();
	if (UStageProgrammerSubsystem* Programmer = BoundProgrammer.Get())
	{
		Programmer->OnValuesChanged.RemoveDynamic(this, &ThisClass::HandleShowDataChanged);
	}
	BoundProgrammer.Reset();
	if (UStageShowLibrarySubsystem* Library = BoundShowLibrary.Get())
	{
		Library->OnGroupsChanged.RemoveDynamic(this, &ThisClass::HandleShowDataChanged);
		Library->OnPalettesChanged.RemoveDynamic(this, &ThisClass::HandleShowDataChanged);
	}
	BoundShowLibrary.Reset();
	if (UStageSketchSubsystem* Sketch = BoundSketch.Get())
	{
		Sketch->OnSketchChanged.RemoveDynamic(this, &ThisClass::HandleShowDataChanged);
	}
	BoundSketch.Reset();

	for (const TWeakObjectPtr<AModularBaseActor>& Item : Items)
	{
		if (AModularBaseActor* Actor = Item.Get())
		{
			Actor->OnParameterChangedNative.RemoveAll(this);
		}
	}
	Items.Reset();
	OnStatsChanged.Clear();
	OnDirtyChanged.Clear();
	OnItemListChanged.Clear();

	Super::Deinitialize();
}

void UStageSessionSubsystem::BeginSession(const FStageSessionRules& InRules)
{
	Rules = InRules;
	bSessionStarted = true;
	UE_LOG(LogStageCraft, Log, TEXT("Stage session started in %s (entitlements %s, max items %d, max power %.0f W, max weight %.0f kg)."),
		*GetNameSafe(GetWorld()), Rules.bEnforceEntitlements ? TEXT("enforced") : TEXT("sandbox"),
		Rules.MaxPlacedItems, Rules.MaxTotalPowerWatts, Rules.MaxTotalWeightKg);
}

void UStageSessionSubsystem::RegisterItem(AModularBaseActor* Item)
{
	if (!Item || Items.Contains(Item))
	{
		return;
	}

	// Ids are unique by construction (new at BeginPlay, or restored only when no live item has them); a clash would let undo edit the wrong item.
	const AModularBaseActor* Existing = FindItemById(Item->GetInstanceId());
	ensureMsgf(!Existing, TEXT("Stage session: %s registered with the instance id of %s."), *Item->GetName(), *GetNameSafe(Existing));

	Items.Add(Item);
	Item->OnParameterChangedNative.AddUObject(this, &ThisClass::HandleItemParameterChanged);
	RecomputeStats();
	OnItemListChanged.Broadcast();

	// Items present when the level starts are the loaded stage, not an edit.
	const UWorld* World = GetWorld();
	if (World && World->GetBegunPlay())
	{
		SetDirty(true);
	}
}

void UStageSessionSubsystem::UnregisterItem(AModularBaseActor* Item)
{
	if (!Item || Items.Remove(Item) == 0)
	{
		return;
	}

	Item->OnParameterChangedNative.RemoveAll(this);
	RecomputeStats();
	OnItemListChanged.Broadcast();

	const UWorld* World = GetWorld();
	if (World && World->GetBegunPlay() && !World->bIsTearingDown)
	{
		SetDirty(true);
	}
}

TArray<AModularBaseActor*> UStageSessionSubsystem::GetPlacedItems() const
{
	TArray<AModularBaseActor*> Result;
	Result.Reserve(Items.Num());
	for (const TWeakObjectPtr<AModularBaseActor>& Item : Items)
	{
		if (AModularBaseActor* Actor = Item.Get())
		{
			Result.Add(Actor);
		}
	}
	return Result;
}

FBox UStageSessionSubsystem::GetPerformanceArea() const
{
	FBox Area(ForceInit);
	for (const TWeakObjectPtr<AModularBaseActor>& Item : Items)
	{
		if (const AStageDeckActor* Deck = Cast<AStageDeckActor>(Item.Get()))
		{
			for (const FVector2D& Corner : Deck->GetOutline())
			{
				Area += Deck->GetActorTransform().TransformPosition(FVector(Corner, Deck->GetDeckHeight()));
			}
		}
	}
	return Area;
}

AModularBaseActor* UStageSessionSubsystem::FindItemById(const FGuid& InstanceId) const
{
	if (!InstanceId.IsValid())
	{
		return nullptr;
	}

	// Linear: a stage holds tens to hundreds of items, and lookups happen per undo step, not per frame.
	for (const TWeakObjectPtr<AModularBaseActor>& Item : Items)
	{
		AModularBaseActor* Actor = Item.Get();
		if (Actor && !Actor->IsActorBeingDestroyed() && Actor->GetInstanceId() == InstanceId)
		{
			return Actor;
		}
	}
	return nullptr;
}

void UStageSessionSubsystem::HandleItemParameterChanged(AModularBaseActor* Item, const FGameplayTag& ParameterId)
{
	// An invalid tag means the structure changed (item type swapped), which changes power and weight.
	if (!ParameterId.IsValid())
	{
		RecomputeStats();
		SetDirty(true);
		OnItemListChanged.Broadcast();
		return;
	}

	// Moves arrive here from the gizmo as well as from the inspector. Attribute changes do not mark
	// the session dirty: cue playback and DMX change them constantly without editing the stage.
	if (StageCraftTags::IsTransformParameter(ParameterId))
	{
		SetDirty(true);
		return;
	}

	if (StageCraftTags::IsQuantityParameter(ParameterId))
	{
		RecomputeStats();
	}
	if (StageCraftTags::IsListingParameter(ParameterId))
	{
		OnItemListChanged.Broadcast();
	}
}

void UStageSessionSubsystem::RecomputeStats()
{
	FStageSessionStats NewStats;
	Items.RemoveAll([](const TWeakObjectPtr<AModularBaseActor>& Item) { return !Item.IsValid(); });

	for (const TWeakObjectPtr<AModularBaseActor>& Item : Items)
	{
		const AModularBaseActor* Actor = Item.Get();
		if (!Actor || Actor->IsActorBeingDestroyed())
		{
			continue;
		}
		++NewStats.PlacedItems;
		if (const UBaseItemData* Data = Actor->GetItemData())
		{
			const int32 Quantity = Actor->GetQuantity();
			NewStats.TotalPowerWatts += Data->Specs.PowerDrawWatts * Quantity;
			NewStats.TotalWeightKg += Data->Specs.WeightKg * Quantity;
		}
	}

	if (NewStats.PlacedItems != Stats.PlacedItems || NewStats.TotalPowerWatts != Stats.TotalPowerWatts || NewStats.TotalWeightKg != Stats.TotalWeightKg)
	{
		Stats = NewStats;
		OnStatsChanged.Broadcast(Stats);
	}
}

FStageEconomyResultInfo UStageSessionSubsystem::EvaluateSessionLimits(const UBaseItemData* Item, int32 Quantity) const
{
	if (!Item || Quantity < 1)
	{
		return FStageEconomyResultInfo::Fail(EStageEconomyResult::InvalidRequest, LOCTEXT("NoItem", "No item."));
	}

	if (Rules.MaxPlacedItems > 0 && Stats.PlacedItems + 1 > Rules.MaxPlacedItems)
	{
		return FStageEconomyResultInfo::Fail(EStageEconomyResult::SessionRuleViolation,
			FText::Format(LOCTEXT("ItemLimit", "This stage allows at most {0} items."), FText::AsNumber(Rules.MaxPlacedItems)));
	}
	return EvaluateResourceLimits(*Item, Quantity);
}

FStageEconomyResultInfo UStageSessionSubsystem::EvaluateQuantityIncrease(const UBaseItemData* Item, int32 AddedQuantity) const
{
	if (!Item)
	{
		return FStageEconomyResultInfo::Fail(EStageEconomyResult::InvalidRequest, LOCTEXT("NoItem", "No item."));
	}
	// Shrinking (a negative change) or keeping a span's length can never break a limit, even on a stage that is already over one.
	return AddedQuantity <= 0 ? FStageEconomyResultInfo::Ok() : EvaluateResourceLimits(*Item, AddedQuantity);
}

FStageEconomyResultInfo UStageSessionSubsystem::EvaluateResourceLimits(const UBaseItemData& Item, int32 Quantity) const
{
	const double AddedPower = double(Item.Specs.PowerDrawWatts) * Quantity;
	const double AddedWeight = double(Item.Specs.WeightKg) * Quantity;

	if (Rules.MaxTotalPowerWatts > 0.f && Stats.TotalPowerWatts + AddedPower > Rules.MaxTotalPowerWatts)
	{
		return FStageEconomyResultInfo::Fail(EStageEconomyResult::SessionRuleViolation,
			FText::Format(LOCTEXT("PowerLimit", "Not enough power: {0} W of {1} W in use, {2} needs {3} W."),
				FText::AsNumber(FMath::RoundToInt(Stats.TotalPowerWatts)), FText::AsNumber(FMath::RoundToInt(Rules.MaxTotalPowerWatts)),
				Item.DisplayName, FText::AsNumber(FMath::RoundToInt64(AddedPower))));
	}
	if (Rules.MaxTotalWeightKg > 0.f && Stats.TotalWeightKg + AddedWeight > Rules.MaxTotalWeightKg)
	{
		return FStageEconomyResultInfo::Fail(EStageEconomyResult::SessionRuleViolation,
			FText::Format(LOCTEXT("WeightLimit", "Too heavy: {0} kg of {1} kg used, {2} weighs {3} kg."),
				FText::AsNumber(FMath::RoundToInt(Stats.TotalWeightKg)), FText::AsNumber(FMath::RoundToInt(Rules.MaxTotalWeightKg)),
				Item.DisplayName, FText::AsNumber(FMath::RoundToInt64(AddedWeight))));
	}
	return FStageEconomyResultInfo::Ok();
}

bool UStageSessionSubsystem::ApplyParameterChange(UObject* Target, const FGameplayTag& ParameterId, const FStageParameterValue& Value)
{
	if (!Target || !Target->Implements<UStageParameterInterface>())
	{
		return false;
	}

	const bool bAccepted = IStageParameterInterface::Execute_SetParameterValue(Target, ParameterId, Value);
	if (bAccepted)
	{
		SetDirty(true);
	}
	return bAccepted;
}

void UStageSessionSubsystem::MarkClean()
{
	SetDirty(false);
}

void UStageSessionSubsystem::MarkUnsaved()
{
	SetDirty(true);
}

void UStageSessionSubsystem::SetSceneName(const FString& InSceneName)
{
	SceneName = InSceneName;
}

void UStageSessionSubsystem::SetDirty(bool bNewDirty)
{
	if (bNewDirty)
	{
		++EditSerial;
	}
	if (bDirty != bNewDirty)
	{
		bDirty = bNewDirty;
		OnDirtyChanged.Broadcast(bDirty);
	}
}

#undef LOCTEXT_NAMESPACE
