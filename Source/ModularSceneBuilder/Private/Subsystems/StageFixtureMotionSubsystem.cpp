#include "Subsystems/StageFixtureMotionSubsystem.h"

#include "GameFramework/Actor.h"
#include "ModularSceneBuilder.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(StageFixtureMotionSubsystem)

bool UStageFixtureMotionSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UStageFixtureMotionSubsystem::Deinitialize()
{
	OnHeadsMoved.Clear();
	Heads.Reset();
	Travelling.Reset();
	AppliedTickType = ETickableTickType::Never;
	Super::Deinitialize();
}

ETickableTickType UStageFixtureMotionSubsystem::GetTickableTickType() const
{
	if (IsTemplate() || !IsInitialized() || Travelling.IsEmpty())
	{
		return ETickableTickType::Never;
	}
	return ETickableTickType::Always;
}

TStatId UStageFixtureMotionSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UStageFixtureMotionSubsystem, STATGROUP_Tickables);
}

void UStageFixtureMotionSubsystem::Tick(float DeltaTime)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(FixtureMotion_Tick);
	Super::Tick(DeltaTime);

	TArray<TObjectKey<AActor>> Moved;
	Moved.Reserve(Travelling.Num());
	TArray<TObjectKey<AActor>> StillTravelling;
	StillTravelling.Reserve(Travelling.Num());
	for (const TObjectKey<AActor>& Key : Travelling)
	{
		FHead* Head = Heads.Find(Key);
		if (!Head)
		{
			continue;
		}
		if (!Head->Owner.IsValid())
		{
			Heads.Remove(Key);
			continue;
		}
		if (StageHeadMotion::Step(Head->State, Head->Limits, DeltaTime))
		{
			Moved.Add(Key);
		}
		if (!StageHeadMotion::IsSettled(Head->State))
		{
			StillTravelling.Add(Key);
		}
	}
	Travelling = MoveTemp(StillTravelling);
	RefreshTickType();

	if (Moved.IsEmpty())
	{
		return;
	}
	for (const TObjectKey<AActor>& Key : Moved)
	{
		const FHead* Head = Heads.Find(Key);
		if (Head && Head->Owner.IsValid() && Head->OnMoved.IsBound())
		{
			const FStageHeadState State = Head->State;
			const FStageHeadMovedDelegate Callback = Head->OnMoved;
			Callback.Execute(State);
		}
	}
	OnHeadsMoved.Broadcast(Moved);
}

bool UStageFixtureMotionSubsystem::RegisterHead(const AActor& Owner, const FStageHeadLimits& Limits, double Pan, double Tilt, FStageHeadMovedDelegate OnMoved)
{
	if (!FMath::IsFinite(Pan) || !FMath::IsFinite(Tilt))
	{
		UE_LOG(LogStageCraft, Warning, TEXT("FixtureMotion: refused to register the head of %s: its resting pan/tilt (%f, %f) is not finite."),
			*Owner.GetName(), Pan, Tilt);
		return false;
	}
	const TObjectKey<AActor> Key(&Owner);
	FHead* Head = Heads.Find(Key);
	if (!Head)
	{
		if (Heads.Num() >= MaxHeads)
		{
			UE_LOG(LogStageCraft, Warning, TEXT("FixtureMotion: refused to register the head of %s: %d heads are already registered (the limit)."),
				*Owner.GetName(), MaxHeads);
			return false;
		}
		Head = &Heads.Add(Key);
	}
	Head->Owner = &Owner;
	Head->OnMoved = MoveTemp(OnMoved);
	Head->Limits = StageHeadMotion::SanitizeLimits(Limits);
	Head->State = StageHeadMotion::MakeAtRest(Head->Limits, Pan, Tilt);
	UpdateTravelling(Key, *Head);
	return true;
}

void UStageFixtureMotionSubsystem::UnregisterHead(const AActor& Owner)
{
	const TObjectKey<AActor> Key(&Owner);
	if (Heads.Remove(Key) > 0 && Travelling.Remove(Key) > 0)
	{
		RefreshTickType();
	}
}

bool UStageFixtureMotionSubsystem::CommandHead(const AActor& Owner, double Pan, double Tilt)
{
	FHead* Head = FindLiveHead(Owner);
	if (!Head)
	{
		return false;
	}
	if (StageHeadMotion::SetCommanded(Head->State, Head->Limits, Pan, Tilt))
	{
		UpdateTravelling(TObjectKey<AActor>(&Owner), *Head);
	}
	return true;
}

bool UStageFixtureMotionSubsystem::SnapHead(const AActor& Owner, double Pan, double Tilt)
{
	FHead* Head = FindLiveHead(Owner);
	if (!Head)
	{
		return false;
	}
	StageHeadMotion::Snap(Head->State, Head->Limits, Pan, Tilt);
	UpdateTravelling(TObjectKey<AActor>(&Owner), *Head);
	return true;
}

bool UStageFixtureMotionSubsystem::SetHeadLimits(const AActor& Owner, const FStageHeadLimits& Limits)
{
	FHead* Head = FindLiveHead(Owner);
	if (!Head)
	{
		return false;
	}
	Head->Limits = StageHeadMotion::SanitizeLimits(Limits);
	StageHeadMotion::ApplyLimits(Head->State, Head->Limits);
	UpdateTravelling(TObjectKey<AActor>(&Owner), *Head);
	return true;
}

const FStageHeadState* UStageFixtureMotionSubsystem::FindHead(const AActor& Owner) const
{
	const FHead* Head = FindLiveHead(Owner);
	return Head ? &Head->State : nullptr;
}

bool UStageFixtureMotionSubsystem::IsHeadTravelling(const AActor& Owner) const
{
	const FHead* Head = FindLiveHead(Owner);
	return Head && !StageHeadMotion::IsSettled(Head->State);
}

void UStageFixtureMotionSubsystem::UpdateTravelling(const TObjectKey<AActor>& Key, const FHead& Head)
{
	if (StageHeadMotion::IsSettled(Head.State))
	{
		Travelling.Remove(Key);
	}
	else
	{
		Travelling.AddUnique(Key);
	}
	RefreshTickType();
}

void UStageFixtureMotionSubsystem::RefreshTickType()
{
	const ETickableTickType Wanted = GetTickableTickType();
	if (Wanted != AppliedTickType)
	{
		AppliedTickType = Wanted;
		SetTickableTickType(Wanted);
	}
}

UStageFixtureMotionSubsystem::FHead* UStageFixtureMotionSubsystem::FindLiveHead(const AActor& Owner)
{
	const TObjectKey<AActor> Key(&Owner);
	FHead* Head = Heads.Find(Key);
	if (Head && !Head->Owner.IsValid())
	{
		Heads.Remove(Key);
		if (Travelling.Remove(Key) > 0)
		{
			RefreshTickType();
		}
		return nullptr;
	}
	return Head;
}

const UStageFixtureMotionSubsystem::FHead* UStageFixtureMotionSubsystem::FindLiveHead(const AActor& Owner) const
{
	const FHead* Head = Heads.Find(TObjectKey<AActor>(&Owner));
	return Head && Head->Owner.IsValid() ? Head : nullptr;
}
