// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Show/StageHeadMotion.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/ObjectKey.h"
#include "StageFixtureMotionSubsystem.generated.h"

/** Heads whose physical angles changed in one tick, in the order they started travelling. Read their state with FindHead. */
DECLARE_MULTICAST_DELEGATE_OneParam(FOnStageHeadsMoved, TConstArrayView<TObjectKey<class AActor>>);

/**
 * Tells one head's owner that its physical angles changed in a tick, with the head's new state (a copy: the owner may command,
 * snap or unregister the head from inside). Bound by the owner when it registers (ALightingFixtureActor moves its pivots here).
 */
DECLARE_DELEGATE_OneParam(FStageHeadMovedDelegate, const FStageHeadState&);

/**
 * Physical head motion for one world (Docs/ADR/0038 §2.2): the motor state of every registered moving head, chasing the angles
 * it is commanded.
 *
 * **Responsibility.** Presentation only. A fixture's pan and tilt attributes stay the commanded value: DMX output, cues, the
 * programmer and undo never see this subsystem, and nothing here is saved. The subsystem owns how far each head has got and moves
 * it at its motor's limits (StageHeadMotion). The fixture's pivots, throw trace, photometrics and the moving-caster shadow limit
 * follow the physical angles from L2 on.
 *
 * **Contract.** Game thread only.
 * - The owner of a head registers it with its limits and resting angles, commands new angles whenever its pan or tilt attribute
 *   changes, snaps it when it must not travel (load, undo, duplicate, placement) and unregisters it on EndPlay.
 * - Heads are keyed by their owner actor (in L2, the ALightingFixtureActor). A head whose owner has been destroyed without
 *   unregistering is dropped on the next tick or lookup.
 * - Invalid input is refused, never stored: a non-finite pose at registration, more than MaxHeads heads, or an unknown owner.
 *   Limits are sanitized (StageHeadMotion::SanitizeLimits).
 *
 * **Ticking (Rules §21).** The subsystem is in the engine's tick list only while at least one head is travelling. Its tick type
 * is Never at rest and Always while travelling, switched on the transitions, so a stage whose heads are all settled costs no
 * per-frame work at all, not even an IsTickable query. Each tick steps only the travelling heads, broadcasts OnHeadsMoved once
 * with the heads that moved, and leaves the tick list again when the last head settles.
 *
 * Supported in Game and PIE worlds only, like the show control: editor worlds have no fixtures playing.
 */
UCLASS()
class MODULARSCENEBUILDER_API UStageFixtureMotionSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** The most heads one world tracks: the show's fixture bound (Docs/ADR/0025 §3). Registering more is refused. */
	static constexpr int32 MaxHeads = 4096;

	//~ Begin USubsystem / UWorldSubsystem Interface
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;
	//~ End USubsystem / UWorldSubsystem Interface

	//~ Begin FTickableGameObject Interface
	virtual ETickableTickType GetTickableTickType() const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	//~ End FTickableGameObject Interface

	/**
	 * Starts tracking Owner's head at rest on Pan and Tilt (clamped to Limits). OnMoved, if bound, is called after every tick that
	 * moved the head; never for SnapHead or registration, because the owner places a snapped head itself. Registering an owner
	 * again replaces its limits and callback and snaps it to the new angles.
	 * Fails, logging why, for a non-finite angle or when MaxHeads heads are already registered.
	 */
	bool RegisterHead(const class AActor& Owner, const FStageHeadLimits& Limits, double Pan, double Tilt, FStageHeadMovedDelegate OnMoved = FStageHeadMovedDelegate());

	/** Stops tracking Owner's head. Unknown owners are ignored, so EndPlay may call it unconditionally. Idempotent. */
	void UnregisterHead(const class AActor& Owner);

	/**
	 * Commands Owner's head to new angles (StageHeadMotion::SetCommanded: clamped, non-finite axes ignored, axes without a motor
	 * snap). A head that is not yet there starts travelling, and the subsystem joins the tick list if it was idle. Returns false
	 * for an unknown owner. Calling it with the angles already commanded does nothing.
	 */
	bool CommandHead(const class AActor& Owner, double Pan, double Tilt);

	/** Puts Owner's head at rest on new angles at once, stopping any travel, without calling its OnMoved. Returns false for an unknown owner. */
	bool SnapHead(const class AActor& Owner, double Pan, double Tilt);

	/** New motor limits or ranges for Owner's head (StageHeadMotion::ApplyLimits). Returns false for an unknown owner. */
	bool SetHeadLimits(const class AActor& Owner, const FStageHeadLimits& Limits);

	/** Owner's head, or null if it is not registered. The pointer is valid until the next call that changes the registry. */
	const FStageHeadState* FindHead(const class AActor& Owner) const;

	/** Whether Owner's head is registered and travelling. */
	bool IsHeadTravelling(const class AActor& Owner) const;

	int32 GetHeadCount() const { return Heads.Num(); }
	int32 GetTravellingCount() const { return Travelling.Num(); }

	/**
	 * Broadcast once per tick with the heads whose angles changed in it, after their OnMoved callbacks. A listener may command,
	 * snap or unregister heads.
	 */
	FOnStageHeadsMoved OnHeadsMoved;

private:
	struct FHead
	{
		TWeakObjectPtr<const class AActor> Owner;
		FStageHeadLimits Limits;
		FStageHeadState State;
		FStageHeadMovedDelegate OnMoved;
	};

	/** Adds Key to the travelling list if its head is not settled, or removes it if it is, and updates the tick type. */
	void UpdateTravelling(const TObjectKey<class AActor>& Key, const FHead& Head);

	/** Puts the subsystem in or out of the engine's tick list to match the travelling list. Called only on transitions. */
	void RefreshTickType();

	/**
	 * The head of a live owner, or null, so a stale key never answers. The non-const overload also removes a head whose owner is
	 * gone, from the registry and the travelling list.
	 */
	FHead* FindLiveHead(const class AActor& Owner);
	const FHead* FindLiveHead(const class AActor& Owner) const;

	TMap<TObjectKey<class AActor>, FHead> Heads;

	/** Heads that are not settled, in the order they started travelling (deterministic order of steps and of OnHeadsMoved). */
	TArray<TObjectKey<class AActor>> Travelling;

	/** The tick type last given to the engine, so a call that changes nothing does not take the tick list's locks. */
	ETickableTickType AppliedTickType = ETickableTickType::Never;
};
