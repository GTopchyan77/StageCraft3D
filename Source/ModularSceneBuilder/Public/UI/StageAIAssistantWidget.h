// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "StageAIAssistantWidget.generated.h"

/**
 * The AI Assistant window (StageCraft.Panel.Assistant, Docs/ADR/0016-ai-assistant.md §2.6): the conversation as user and assistant
 * lines, quick-prompt chips, a text field with SEND (Enter sends), MIC for a spoken request (Docs/ADR/0017 §2.5), CLEAR, and a footer
 * naming the interpreter in use. Prompts and replies may be English or Armenian. Opens as a floating pop-up window from
 * Edit › Assistant › AI Assistant..., the Window menu and the viewport toolbar's ASSIST button.
 *
 * A view in the project's binding pattern:
 *  - The conversation is read from UStageAICommandSubsystem. A prompt goes only through AModularPlayerController::
 *    RequestAssistantPrompt, so every action the assistant takes obeys the stage's rules and undo history.
 *  - It reads back on OnConversationChanged; the list rebuilds on the next tick, never inside the event that changed it.
 *  - Bound in NativeConstruct, unbound in NativeDestruct. No tick (DisableNativeTick).
 *
 * The widget tree is built in code from the theme; there is no Widget Blueprint.
 */
UCLASS(meta = (DisableNativeTick))
class MODULARSCENEBUILDER_API UStageAIAssistantWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Sends Prompt as if typed (quick-prompt chips, development commands). False when the controller refused it. */
	bool SendPrompt(const FString& Prompt);

	/**
	 * APPLY (bApply) or CANCEL on the proposal card ProposalId, through AModularPlayerController::RequestAssistantProposal. False
	 * when that card is no longer the open proposal or the controller refused.
	 */
	bool AnswerProposal(int32 ProposalId, bool bApply);

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	//~ End UUserWidget Interface

	UPROPERTY(EditDefaultsOnly, Category = "StageCraft|Assistant")
	TObjectPtr<class UStageCraftUITheme> Theme = nullptr;

private:
	void BuildTree();
	class UWidget* BuildHeader();
	class UWidget* BuildChips();
	class UWidget* BuildInputRow();
	/** One conversation line; MessageIndex is its index in the conversation, for its SHOW ME button. */
	class UWidget* BuildMessage(const struct FStageAIMessage& Message, int32 MessageIndex);
	/** A quiet labelled rule between conversation lines: where the lines saved with the stage begin and end. */
	class UWidget* MakeDivider(const FText& Label, const FText& Tip);
	class UStageChoiceButton* MakeButton(const FText& Label, const FText& Tip, int32 Index, void (UStageAIAssistantWidget::*Handler)(int32), bool bPrimary);
	class UTextBlock* MakeText(const FText& Text, int32 Size, FName Typeface, const FLinearColor& Color) const;
	/** A message body the user can select with the mouse and copy with Ctrl+C or the context menu; read-only, wraps. */
	class UMultiLineEditableText* MakeSelectableText(const FText& Text, int32 Size, const FLinearColor& Color) const;
	const class UStageCraftUITheme& GetTheme() const;
	void StyleButton(class UStageChoiceButton& Button, bool bPrimary, bool bEnabled) const;

	/** Coalesces conversation changes into one rebuild on the next tick. */
	void RequestRebuild();
	void Rebuild();

	/** Scrolls the conversation to its end again on each of the next Frames ticks, while new rows settle their size. */
	void FollowEnd(int32 Frames);

	void HandleChipPicked(int32 Index);
	void HandleSendPicked(int32 Unused);
	void HandleClearPicked(int32 Unused);

	/** APPLY / CANCEL under the open proposal card (Docs/ADR/0030 §6); the index is the card's proposal id. */
	void HandleApplyPicked(int32 ProposalId);
	void HandleCancelPicked(int32 ProposalId);

	/** ASK FIRST: the player's "propose every change first" preference, saved at once. */
	void HandleAskFirstPicked(int32 Unused);

	/** SHOW ME or OPEN PANEL under a knowledge reply: the workspace opens the panel and pulses the control (Docs/ADR/0030 §7). */
	void HandleShowMePicked(int32 MessageIndex);

	/** COPY under an assistant reply: puts the reply's text on the system clipboard. Local UI only; nothing on the stage changes. */
	void HandleCopyPicked(int32 MessageIndex);

	/** MIC: starts recording, or stops it (STOP) and sends it for transcription. */
	void HandleMicPicked(int32 Unused);

	/** The MIC button and the voice status line, from the voice input component (not structural, so it runs in the event). */
	void RefreshVoice();

	UFUNCTION()
	void HandleVoiceInputChanged();

	/** A transcript goes into the field to check (Enter sends it), or straight to the assistant when the settings say so. */
	UFUNCTION()
	void HandleTranscriptReady(const FString& Text);

	UFUNCTION()
	void HandleTextCommitted(const FText& Text, ETextCommit::Type CommitMethod);

	UFUNCTION()
	void HandleConversationChanged();

	class UStageAICommandSubsystem* GetAssistant() const { return BoundAssistant.Get(); }
	class UStageVoiceInputComponent* GetVoice() const { return BoundVoice.Get(); }

	UPROPERTY(Transient)
	TObjectPtr<class UScrollBox> MessageScroll = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UVerticalBox> MessageList = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UEditableTextBox> PromptField = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UStageChoiceButton> SendButton = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UStageChoiceButton> ClearButton = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UStageChoiceButton> AskFirstButton = nullptr;

	UPROPERTY(Transient)
	TArray<TObjectPtr<class UStageChoiceButton>> ChipButtons;

	UPROPERTY(Transient)
	TObjectPtr<class UTextBlock> FooterText = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UStageChoiceButton> MicButton = nullptr;

	/** What the microphone is doing, or the last voice error; collapsed when empty. */
	UPROPERTY(Transient)
	TObjectPtr<class UTextBlock> VoiceText = nullptr;

	TWeakObjectPtr<class UStageAICommandSubsystem> BoundAssistant;
	TWeakObjectPtr<class UStageVoiceInputComponent> BoundVoice;
	bool bRebuildQueued = false;

	/** The reply whose COPY button reads COPIED; INDEX_NONE once the conversation changes (an index is only valid until then). */
	int32 CopiedMessageIndex = INDEX_NONE;

	/** Everything a message row shows (speaker, outcome, text, proposal state, buttons) as one key: an unchanged row is reused. */
	uint32 MakeMessageKey(const struct FStageAIMessage& Message, int32 MessageIndex) const;

	/**
	 * The rows of the last rebuild by message index, and their keys. A conversation change rebuilds only the rows whose key changed
	 * (usually the newest), so a long conversation does not recreate every selectable text each time and a reader's selection in an
	 * older reply survives a new message.
	 */
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UWidget>> MessageRows;
	TArray<uint32> MessageRowKeys;
};
