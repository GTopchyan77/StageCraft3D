// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/EditableTextBox.h"
#include "Components/SpinBox.h"
#include "Show/ShowControlTypes.h"
#include "UI/StageUIAnchors.h"
#include "StageCuePanel.generated.h"

DECLARE_DELEGATE_TwoParams(FOnStageCueLabelCommitted, float /*CueNumber*/, const FText& /*Label*/);
DECLARE_DELEGATE_ThreeParams(FOnStageCueTimeCommitted, float /*CueNumber*/, int32 /*FieldId*/, float /*Seconds*/);

/** A cue row's label field. Commits on Enter or focus loss (not Escape), and says which cue it belongs to. */
UCLASS()
class MODULARSCENEBUILDER_API UStageCueLabelField : public UEditableTextBox
{
	GENERATED_BODY()

public:
	void Configure(float InCueNumber);

	/** Bound by the owning panel. */
	FOnStageCueLabelCommitted OnLabelCommitted;

private:
	UFUNCTION()
	void HandleTextCommitted(const FText& InText, ETextCommit::Type CommitMethod);

	float CueNumber = 0.f;
};

/**
 * One of a cue row's time fields (In, Out, Delay, Wait or a feature time; FieldId says which). Commits when the user finishes
 * (Enter, focus loss, end of a drag), never while dragging.
 */
UCLASS()
class MODULARSCENEBUILDER_API UStageCueFadeField : public USpinBox
{
	GENERATED_BODY()

public:
	void Configure(float InCueNumber, int32 InFieldId);

	/** Bound by the owning panel. */
	FOnStageCueTimeCommitted OnTimeCommitted;

private:
	UFUNCTION()
	void HandleValueCommitted(float InValue, ETextCommit::Type CommitMethod);

	UFUNCTION()
	void HandleEndSliderMovement(float InValue);

	float CueNumber = 0.f;
	int32 FieldId = 0;
};

/**
 * The cue list dock panel (StageCraft.Panel.Cues, Docs/ADR/0011-cue-list-and-patch-sheet-export.md §2.6), laid out like a
 * console's playback and cue list windows:
 *  - transport: GO, BACK, the active cue and the control source (Internal cue list / External DMX);
 *  - record: cue number, label and In time, the store mode (TRACK, CUE ONLY, LOOK; Docs/ADR/0026 §3) and STORE;
 *  - the cue list: number, label, In / Out / Delay times, trigger (GO, FOLLOW, WAIT) and block (edited in place), fixture count,
 *    GO TO and DELETE per cue; a row's detail line holds its feature times, wait time and curve. The active cue is marked;
 *  - or (TIMELINE) the same cues in time: each GO and the Follow / Wait cues that run on from it, one bar per cue on one scale
 *    (StageCueTimeline::Build), so when chained cues start and which ones a Wait cuts short can be seen. Read-only.
 *
 * A view in the project's binding pattern:
 *  - Reads UShowControlSubsystem; owns no cue state.
 *  - Push, never poll: rebuilds on the next tick after OnCueListChanged, OnCueStarted, OnCueFinished or OnControlSourceChanged.
 *  - Every write goes through AModularPlayerController (RequestStoreCue, RequestUpdateCue, ...), which asks the GameMode and
 *    records undo; a refusal is reported on OnRequestRejected (status bar), and the rebuild shows the real state again.
 *  - Bindings are made in NativeConstruct and removed in NativeDestruct. No tick.
 */
UCLASS()
class MODULARSCENEBUILDER_API UStageCuePanel : public UUserWidget, public IStageAnchoredPanel
{
	GENERATED_BODY()

public:
	/** The controls the assistant can name and point at (Docs/ADR/0030 section 3); their labels and tooltips are read from here. */
	static TConstArrayView<FStageUIAnchor> GetAnchors();

	//~ Begin IStageAnchoredPanel Interface
	virtual class UWidget* FindAnchorWidget(FName ControlId) const override { return AnchorWidgets.Find(ControlId); }
	//~ End IStageAnchoredPanel Interface

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	//~ End UUserWidget Interface

	UPROPERTY(EditDefaultsOnly, Category = "StageCraft|Cues")
	TObjectPtr<class UStageCraftUITheme> Theme = nullptr;

private:
	/** The live widgets of GetAnchors, refilled when the tree is built. */
	FStageAnchorWidgets AnchorWidgets;

	void BuildTree();
	class UWidget* BuildTransport();
	class UWidget* BuildRecordRow();
	class UWidget* MakeColumnTitles();
	/** The TIMELINE view's titles; the scale's end is filled in by Rebuild. */
	class UWidget* MakeTimelineTitles();
	class UWidget* MakeCueRow(const FShowCue& Cue, bool bActive, int32 RowIndex);
	/** One GO and what runs on from it: its cue numbers and how long it plays. */
	class UWidget* MakeSequenceHeader(const TArray<FShowCue>& Cues, const struct FStageCueTimeline& Timeline, int32 SequenceIndex);
	/** A cue's bar on the timeline: lead-in, delay, fade, all on the timeline's one scale. */
	class UWidget* MakeTimelineRow(const FShowCue& Cue, const struct FStageCueTimeline& Timeline, int32 EntryIndex, const FShowCue* NextCue, bool bActive);
	class UWidget* MakeBarSegment(const FLinearColor& Color, const FText& ToolTip);
	void RebuildList(const TArray<FShowCue>& Cues, float Active);
	void RebuildTimeline(const TArray<FShowCue>& Cues, float Active);
	/** The row's detail line: feature times, wait time and curve. */
	class UWidget* MakeCueDetailRow(const FShowCue& Cue, int32 RowIndex);
	class UStageCueFadeField* MakeTimeField(float CueNumber, int32 FieldId, float Seconds, const FText& ToolTip);
	class UStageChoiceButton* MakeButton(const FText& Label, const FText& ToolTip, int32 ChoiceIndex, bool bPrimary);
	/** Outlined, or filled with the accent colour when highlighted (the primary action, or the chosen option of a segment). */
	FButtonStyle MakeButtonStyle(bool bHighlighted) const;
	void SetSegmentActive(class UStageChoiceButton& Button, bool bActive);
	class UWidget* MakeCell(class UWidget& Content, float Width);
	class UTextBlock* MakeText(const FText& Text, int32 Size, FName Typeface, const FLinearColor& Color);
	class USpinBox* MakeNumberField(float Value, float Min, float Max, float Delta, int32 Digits, const FText& ToolTip);
	const class UStageCraftUITheme& GetTheme() const;
	class AModularPlayerController* GetStageController() const;

	void RequestRebuild();
	void Rebuild();

	/** The record row's STORE button names what it will do: store a new cue, or re-record an existing one. */
	void RefreshStoreButton();

	/** The next whole cue number after the last cue (1 for an empty list), offered in the record row after each store. */
	float GetSuggestedCueNumber() const;

	UFUNCTION()
	void HandleCueListChanged();

	UFUNCTION()
	void HandleCueEvent(float CueNumber);

	UFUNCTION()
	void HandleControlSourceChanged(EStageControlSource NewSource);

	UFUNCTION()
	void HandleRecordNumberChanged(float InValue);

	void HandleTransportPicked(int32 ChoiceIndex);
	void HandleViewPicked(int32 ChoiceIndex);
	void HandleSourcePicked(int32 ChoiceIndex);
	void HandleStorePicked(int32 ChoiceIndex);
	void HandleGoToPicked(int32 RowIndex);
	void HandleDeletePicked(int32 RowIndex);
	void HandleLabelCommitted(float CueNumber, const FText& Label);
	void HandleTimeCommitted(float CueNumber, int32 FieldId, float Seconds);
	void HandleStoreModePicked(int32 ChoiceIndex);
	void HandleTriggerPicked(int32 RowIndex);
	void HandleBlockPicked(int32 RowIndex);
	void HandleCurvePicked(int32 RowIndex);
	void HandleDetailPicked(int32 RowIndex);

	UPROPERTY(Transient)
	TObjectPtr<class UVerticalBox> ListBody = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UTextBlock> SubtitleText = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UTextBlock> ActiveCueText = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UTextBlock> EmptyText = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UWidget> ColumnTitles = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UWidget> TimelineTitles = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UTextBlock> TimelineScaleText = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UStageChoiceButton> ListViewButton = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UStageChoiceButton> TimelineViewButton = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class USpinBox> RecordNumberField = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UEditableTextBox> RecordLabelField = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class USpinBox> RecordFadeField = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UStageChoiceButton> StoreButton = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UTextBlock> StoreButtonText = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UStageChoiceButton> GoButton = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UStageChoiceButton> BackButton = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UStageChoiceButton> InternalButton = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UStageChoiceButton> ExternalButton = nullptr;

	/** One button per EStageCueStoreMode, in enum order. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UStageChoiceButton>> StoreModeButtons;

	/** How STORE records (view state; TRACK by default, as on a console). */
	EStageCueStoreMode StoreMode = EStageCueStoreMode::Track;

	/** The cue list as rows to edit, or laid out in time (view state; the list by default). */
	enum class ECueView : uint8
	{
		List,
		Timeline,
	};
	ECueView CueView = ECueView::List;

	/** Cues whose detail line is open (view state). */
	TSet<float> ExpandedCues;

	/** Cue numbers in list order, matched to a clicked row button by index. */
	TArray<float> RowCueNumbers;

	TWeakObjectPtr<class UShowControlSubsystem> ShowControl;
	FTimerHandle RebuildTimer;
};
