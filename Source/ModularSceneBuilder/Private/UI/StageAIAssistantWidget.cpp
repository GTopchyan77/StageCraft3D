// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/StageAIAssistantWidget.h"

#include "AI/StageAIAssistantSettings.h"
#include "AI/StageAICommandParser.h"
#include "AI/StageAICommandSubsystem.h"
#include "AI/StageVoiceInputComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/MultiLineEditableText.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HAL/PlatformTime.h"
#include "ModularSceneBuilder.h"
#include "Player/ModularPlayerController.h"
#include "TimerManager.h"
#include "UI/StageCraftUITheme.h"
#include "UI/StageCraftWidgetStyle.h"
#include "UI/StageToolButton.h"
#include "Workspace/StageWorkspaceSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(StageAIAssistantWidget)

#define LOCTEXT_NAMESPACE "StageAIAssistantWidget"

namespace StageAIAssistantWidget
{
	constexpr float RowGap = 4.f;
	constexpr float ChipGap = 3.f;
	constexpr float BubbleRadius = 6.f;
	/** Space kept on the far side of a line, so user and assistant lines read as two columns. */
	constexpr float BubbleInset = 48.f;

	/**
	 * Frames the list keeps scrolling to its end after a rebuild. New rows have no size until Slate lays them out, and wrapped text
	 * finds its height only once it knows its width, a frame or two later: a long reply grows after the first scroll.
	 */
	constexpr int32 ScrollFollowFrames = 3;

	struct FChip
	{
		FText Label;
		const TCHAR* Prompt;
	};

	TArray<FChip> GetChips()
	{
		return {
			{ LOCTEXT("ChipSummary", "STAGE SUMMARY"), TEXT("status") },
			{ LOCTEXT("ChipPower", "POWER DRAW"), TEXT("power draw") },
			{ LOCTEXT("ChipWeight", "WEIGHT"), TEXT("total weight") },
			{ LOCTEXT("ChipFixtures", "FIXTURES"), TEXT("how many fixtures") },
			{ LOCTEXT("ChipCues", "CUES"), TEXT("list cues") },
			{ LOCTEXT("ChipHelp", "HELP"), TEXT("help") },
		};
	}
}

const UStageCraftUITheme& UStageAIAssistantWidget::GetTheme() const
{
	return StageCraftWidgetStyle::ResolveTheme(Theme);
}

void UStageAIAssistantWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
}

UTextBlock* UStageAIAssistantWidget::MakeText(const FText& Text, int32 Size, FName Typeface, const FLinearColor& Color) const
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(Text);
	Block->SetFont(StageCraftWidgetStyle::MakeFont(Size, Typeface));
	Block->SetColorAndOpacity(FSlateColor(Color));
	return Block;
}

UMultiLineEditableText* UStageAIAssistantWidget::MakeSelectableText(const FText& Text, int32 Size, const FLinearColor& Color) const
{
	// Read-only editable text rather than a text block: Slate gives it mouse selection, Ctrl+C, Select All and a Copy context menu,
	// so any word, sentence or code line of a reply can be copied; COPY still copies the whole reply.
	UMultiLineEditableText* Block = WidgetTree->ConstructWidget<UMultiLineEditableText>(UMultiLineEditableText::StaticClass());
	FTextBlockStyle Style;
	Style.SetFont(StageCraftWidgetStyle::MakeFont(Size, TEXT("Regular")));
	Style.SetColorAndOpacity(FSlateColor(Color));
	Style.SetSelectedBackgroundColor(FSlateColor(GetTheme().AccentColor.CopyWithNewOpacity(0.35f)));
	Block->SetWidgetStyle(Style);
	Block->SetIsReadOnly(true);
	Block->SetAutoWrapText(true);
	// Report file names and paths are single words wider than a docked panel: break them rather than clip them at the bubble's edge.
	Block->SetWrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping);
	Block->SetClearTextSelectionOnFocusLoss(true);
	Block->SetText(Text);
	return Block;
}

UStageChoiceButton* UStageAIAssistantWidget::MakeButton(const FText& Label, const FText& Tip, int32 Index, void (UStageAIAssistantWidget::*Handler)(int32), bool bPrimary)
{
	UStageChoiceButton* Button = WidgetTree->ConstructWidget<UStageChoiceButton>(UStageChoiceButton::StaticClass());
	Button->SetChoiceIndex(Index);
	Button->SetToolTipText(Tip);
	Button->OnPicked.BindUObject(this, Handler);
	if (UButtonSlot* LabelSlot = Cast<UButtonSlot>(Button->AddChild(MakeText(Label, 8, TEXT("Bold"), GetTheme().TextSecondary))))
	{
		LabelSlot->SetPadding(FMargin(8.f, 3.f));
		LabelSlot->SetHorizontalAlignment(HAlign_Center);
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}
	StyleButton(*Button, bPrimary, true);
	return Button;
}

void UStageAIAssistantWidget::StyleButton(UStageChoiceButton& Button, bool bPrimary, bool bEnabled) const
{
	using namespace StageCraftWidgetStyle;
	const UStageCraftUITheme& Palette = GetTheme();
	FButtonStyle Style = bPrimary
		? MakeFlatButton(Palette.AccentColor, Palette.AccentColor * 1.1f, Palette.AccentColor * 0.85f)
		: MakeFlatButton(FLinearColor::Transparent, Palette.RowHover, Palette.Divider);
	if (!bPrimary)
	{
		Style.SetNormal(MakeBox(FLinearColor::Transparent, CornerRadius, Palette.Divider, 1.f));
	}
	Button.SetStyle(Style);
	Button.SetIsEnabled(bEnabled);
	if (UTextBlock* Label = Cast<UTextBlock>(Button.GetContent()))
	{
		Label->SetColorAndOpacity(FSlateColor(!bEnabled ? Palette.TextDisabled : bPrimary ? Palette.WindowBackground : Palette.TextSecondary));
	}
}

UWidget* UStageAIAssistantWidget::BuildHeader()
{
	const UStageCraftUITheme& Palette = GetTheme();
	UBorder* Header = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Header"));
	Header->SetBrush(StageCraftWidgetStyle::MakeBox(Palette.PanelHeader));
	Header->SetPadding(FMargin(10.f, 6.f));
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UTextBlock* Title = MakeText(LOCTEXT("Title", "AI ASSISTANT"), 9, TEXT("Bold"), Palette.TextPrimary);
	Title->SetToolTipText(LOCTEXT("TitleTip", "Ask about the stage or ask for a change. Every change goes through the stage's rules and Ctrl+Z undoes it."));
	if (UHorizontalBoxSlot* TitleSlot = Row->AddChildToHorizontalBox(Title))
	{
		TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TitleSlot->SetVerticalAlignment(VAlign_Center);
	}
	AskFirstButton = MakeButton(LOCTEXT("AskFirst", "ASK FIRST"), LOCTEXT("AskFirstTip",
		"On: every change the assistant would make is shown as a proposal with APPLY and CANCEL first. Off: a single request you type runs at once, like its button; changes the online model plans, and several changes at once, are still proposed first."),
		0, &ThisClass::HandleAskFirstPicked, false);
	if (UHorizontalBoxSlot* AskSlot = Row->AddChildToHorizontalBox(AskFirstButton))
	{
		AskSlot->SetVerticalAlignment(VAlign_Center);
		AskSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
	}
	ClearButton = MakeButton(LOCTEXT("Clear", "CLEAR"), LOCTEXT("ClearTip", "Clear the conversation (the stage is not changed)."), 0, &ThisClass::HandleClearPicked, false);
	Row->AddChildToHorizontalBox(ClearButton)->SetVerticalAlignment(VAlign_Center);
	Header->SetContent(Row);
	return Header;
}

UWidget* UStageAIAssistantWidget::BuildChips()
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Chips"));
	const TArray<StageAIAssistantWidget::FChip> Chips = StageAIAssistantWidget::GetChips();
	ChipButtons.Reset(Chips.Num());
	for (int32 Index = 0; Index < Chips.Num(); ++Index)
	{
		UStageChoiceButton* Chip = MakeButton(Chips[Index].Label, FText::Format(LOCTEXT("ChipTip", "Ask \"{0}\"."), FText::FromString(Chips[Index].Prompt)),
			Index, &ThisClass::HandleChipPicked, false);
		if (UHorizontalBoxSlot* ChipSlot = Row->AddChildToHorizontalBox(Chip))
		{
			ChipSlot->SetPadding(FMargin(Index == 0 ? 0.f : StageAIAssistantWidget::ChipGap, 0.f, 0.f, 0.f));
		}
		ChipButtons.Add(Chip);
	}
	return Row;
}

UWidget* UStageAIAssistantWidget::BuildInputRow()
{
	using namespace StageCraftWidgetStyle;
	const UStageCraftUITheme& Palette = GetTheme();
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("InputRow"));

	// Label and tooltip follow the voice input's state (RefreshVoice).
	MicButton = MakeButton(LOCTEXT("Mic", "MIC"), FText::GetEmpty(), 0, &ThisClass::HandleMicPicked, false);
	if (UHorizontalBoxSlot* MicSlot = Row->AddChildToHorizontalBox(MicButton))
	{
		MicSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
		MicSlot->SetVerticalAlignment(VAlign_Fill);
	}

	PromptField = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("Prompt"));
	FEditableTextBoxStyle TextStyle = MakeInputField(Palette);
	TextStyle.SetPadding(FMargin(FieldTextInset, 4.f));
	PromptField->SetWidgetStyle(TextStyle);
	PromptField->SetHintText(LOCTEXT("PromptHint", "Ask about the stage, or say what to do, in English or Armenian: \"add 4 moving heads\", \"make it rain\", \"store cue 1\""));
	PromptField->SetClearKeyboardFocusOnCommit(false);
	PromptField->SetSelectAllTextWhenFocused(false);
	PromptField->OnTextCommitted.AddUniqueDynamic(this, &ThisClass::HandleTextCommitted);
	USizeBox* FieldBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	FieldBox->SetHeightOverride(FieldHeight + 6.f);
	FieldBox->SetContent(PromptField);
	if (UHorizontalBoxSlot* FieldSlot = Row->AddChildToHorizontalBox(FieldBox))
	{
		FieldSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		FieldSlot->SetVerticalAlignment(VAlign_Center);
	}

	SendButton = MakeButton(LOCTEXT("Send", "SEND"), LOCTEXT("SendTip", "Send the request (Enter)."), 0, &ThisClass::HandleSendPicked, true);
	if (UHorizontalBoxSlot* SendSlot = Row->AddChildToHorizontalBox(SendButton))
	{
		SendSlot->SetPadding(FMargin(6.f, 0.f, 0.f, 0.f));
		SendSlot->SetVerticalAlignment(VAlign_Fill);
	}
	return Row;
}

void UStageAIAssistantWidget::BuildTree()
{
	using namespace StageCraftWidgetStyle;
	using namespace StageAIAssistantWidget;
	const UStageCraftUITheme& Palette = GetTheme();

	UBorder* Root = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Root"));
	Root->SetBrush(MakeBox(Palette.PanelBackground));
	Root->SetPadding(FMargin(0.f));
	WidgetTree->RootWidget = Root;

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	Root->SetContent(Column);
	Column->AddChildToVerticalBox(BuildHeader());

	UVerticalBox* Body = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Body"));
	UBorder* BodyPadding = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BodyPadding"));
	BodyPadding->SetBrush(MakeBox(FLinearColor::Transparent));
	BodyPadding->SetPadding(FMargin(10.f, 8.f));
	BodyPadding->SetContent(Body);
	if (UVerticalBoxSlot* BodySlot = Column->AddChildToVerticalBox(BodyPadding))
	{
		BodySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	const auto Add = [Body](UWidget* Widget, bool bFill = false)
	{
		if (UVerticalBoxSlot* RowSlot = Body->AddChildToVerticalBox(Widget))
		{
			RowSlot->SetPadding(FMargin(0.f, RowGap));
			if (bFill)
			{
				RowSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			}
		}
	};

	// The conversation.
	UBorder* ConversationFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ConversationFrame"));
	ConversationFrame->SetBrush(MakeBox(Palette.WindowBackground, CornerRadius, Palette.Divider, 1.f));
	ConversationFrame->SetPadding(FMargin(8.f));
	MessageScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("MessageScroll"));
	MessageScroll->SetWidgetBarStyle(MakeScrollBar(Palette));
	MessageList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MessageList"));
	MessageScroll->AddChild(MessageList);
	ConversationFrame->SetContent(MessageScroll);
	USizeBox* ConversationMin = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ConversationMinimum"));
	ConversationMin->SetMinDesiredHeight(220.f);
	ConversationMin->SetMinDesiredWidth(320.f);
	ConversationMin->SetContent(ConversationFrame);
	Add(ConversationMin, /*bFill*/ true);

	Add(BuildChips());
	Add(BuildInputRow());

	VoiceText = MakeText(FText::GetEmpty(), 8, TEXT("Italic"), Palette.TextSecondary);
	VoiceText->SetAutoWrapText(true);
	VoiceText->SetVisibility(ESlateVisibility::Collapsed);
	Add(VoiceText);

	FooterText = MakeText(FText::GetEmpty(), 7, TEXT("Italic"), Palette.TextSecondary);
	FooterText->SetAutoWrapText(true);
	Add(FooterText);
}

uint32 UStageAIAssistantWidget::MakeMessageKey(const FStageAIMessage& Message, int32 MessageIndex) const
{
	// Every input BuildMessage reads: the line itself, whether it is the open proposal (and whether its buttons are enabled), and
	// whether its COPY reads COPIED.
	const UStageAICommandSubsystem* Assistant = GetAssistant();
	const bool bOpenProposal = Message.ProposalId != 0 && Assistant && Message.ProposalId == Assistant->GetOpenProposalId();
	uint32 Key = GetTypeHash(Message.Text.ToString());
	Key = HashCombine(Key, GetTypeHash(uint8(Message.Speaker)));
	Key = HashCombine(Key, GetTypeHash(uint8(Message.Outcome)));
	Key = HashCombine(Key, GetTypeHash(Message.ProposalId));
	Key = HashCombine(Key, GetTypeHash(bOpenProposal));
	Key = HashCombine(Key, GetTypeHash(bOpenProposal && Assistant->IsBusy()));
	Key = HashCombine(Key, GetTypeHash(Message.Reference.Panel));
	Key = HashCombine(Key, GetTypeHash(Message.Reference.Control));
	Key = HashCombine(Key, GetTypeHash(Message.Reference.SourceTitle));
	return HashCombine(Key, GetTypeHash(MessageIndex == CopiedMessageIndex));
}

UWidget* UStageAIAssistantWidget::BuildMessage(const FStageAIMessage& Message, int32 MessageIndex)
{
	using namespace StageCraftWidgetStyle;
	using namespace StageAIAssistantWidget;
	const UStageCraftUITheme& Palette = GetTheme();
	const bool bUser = Message.Speaker == EStageAISpeaker::User;

	FText Caption = LOCTEXT("CaptionAssistant", "ASSISTANT");
	FLinearColor CaptionColor = Palette.TextSecondary;
	if (bUser)
	{
		Caption = LOCTEXT("CaptionUser", "YOU");
	}
	else if (Message.Outcome == EStageAIOutcome::Succeeded)
	{
		Caption = LOCTEXT("CaptionDone", "ASSISTANT · DONE");
		CaptionColor = Palette.AccentColor;
	}
	else if (Message.Outcome == EStageAIOutcome::Refused)
	{
		Caption = LOCTEXT("CaptionRefused", "ASSISTANT · NOT DONE");
		CaptionColor = Palette.WarningColor;
	}
	else if (Message.Outcome == EStageAIOutcome::Pending)
	{
		Caption = LOCTEXT("CaptionPending", "ASSISTANT · WORKING");
	}
	const UStageAICommandSubsystem* Assistant = GetAssistant();
	const bool bOpenProposal = !bUser && Message.ProposalId != 0 && Assistant && Message.ProposalId == Assistant->GetOpenProposalId();
	if (!bUser && Message.ProposalId != 0)
	{
		Caption = bOpenProposal ? LOCTEXT("CaptionProposal", "ASSISTANT · PROPOSED CHANGES") : LOCTEXT("CaptionProposalClosed", "ASSISTANT · PROPOSAL (ANSWERED)");
		CaptionColor = bOpenProposal ? Palette.AccentColor : Palette.TextSecondary;
	}

	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Content->AddChildToVerticalBox(MakeText(Caption, 7, TEXT("Bold"), CaptionColor));
	UMultiLineEditableText* Body = MakeSelectableText(Message.Text, 9, Palette.TextPrimary);
	if (UVerticalBoxSlot* BodySlot = Content->AddChildToVerticalBox(Body))
	{
		BodySlot->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
	}
	// The open proposal card (Docs/ADR/0030 §6): nothing changes until APPLY; CANCEL leaves the stage as it is.
	if (bOpenProposal)
	{
		UHorizontalBox* Actions = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UStageChoiceButton* Apply = MakeButton(LOCTEXT("Apply", "APPLY"), LOCTEXT("ApplyTip", "Make these changes now, as one undo step (Ctrl+Z reverts them all)."),
			Message.ProposalId, &ThisClass::HandleApplyPicked, true);
		StyleButton(*Apply, true, !Assistant->IsBusy());
		if (UHorizontalBoxSlot* ApplySlot = Actions->AddChildToHorizontalBox(Apply))
		{
			ApplySlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
		}
		UStageChoiceButton* Cancel = MakeButton(LOCTEXT("Cancel", "CANCEL"), LOCTEXT("CancelTip", "Leave the stage as it is."), Message.ProposalId,
			&ThisClass::HandleCancelPicked, false);
		StyleButton(*Cancel, false, !Assistant->IsBusy());
		Actions->AddChildToHorizontalBox(Cancel);
		if (UVerticalBoxSlot* ActionsSlot = Content->AddChildToVerticalBox(Actions))
		{
			ActionsSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
		}
	}
	// Under every finished reply: COPY, and for a knowledge reply (Docs/ADR/0030 §7) SHOW ME (the control) or OPEN PANEL (the panel).
	// A reply still being written has no final text to copy yet.
	const bool bCanCopy = !bUser && Message.Outcome != EStageAIOutcome::Pending && !Message.Text.IsEmpty();
	if (!bUser && (Message.Reference.HasPanel() || bCanCopy))
	{
		UHorizontalBox* Actions = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		if (Message.Reference.HasPanel())
		{
			const bool bControl = !Message.Reference.Control.IsNone();
			UStageChoiceButton* Show = MakeButton(bControl ? LOCTEXT("ShowMe", "SHOW ME") : LOCTEXT("OpenPanel", "OPEN PANEL"),
				bControl ? LOCTEXT("ShowMeTip", "Open the panel and point at the control.") : LOCTEXT("OpenPanelTip", "Open the panel."),
				MessageIndex, &ThisClass::HandleShowMePicked, false);
			if (UHorizontalBoxSlot* ShowSlot = Actions->AddChildToHorizontalBox(Show))
			{
				ShowSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
			}
		}
		if (bCanCopy)
		{
			const bool bCopied = MessageIndex == CopiedMessageIndex;
			UStageChoiceButton* Copy = MakeButton(bCopied ? LOCTEXT("Copied", "COPIED") : LOCTEXT("Copy", "COPY"),
				LOCTEXT("CopyTip", "Copy this reply's text to the clipboard."), MessageIndex, &ThisClass::HandleCopyPicked, false);
			Actions->AddChildToHorizontalBox(Copy);
		}
		if (UVerticalBoxSlot* ActionsSlot = Content->AddChildToVerticalBox(Actions))
		{
			ActionsSlot->SetPadding(FMargin(0.f, 5.f, 0.f, 0.f));
		}
	}
	if (!bUser && !Message.Reference.SourceTitle.IsEmpty())
	{
		UTextBlock* Source = MakeText(FText::Format(LOCTEXT("Source", "From: {0}"), FText::FromString(Message.Reference.SourceTitle)), 7, TEXT("Italic"), Palette.TextDisabled);
		Source->SetAutoWrapText(true);
		if (UVerticalBoxSlot* SourceSlot = Content->AddChildToVerticalBox(Source))
		{
			SourceSlot->SetPadding(FMargin(0.f, 3.f, 0.f, 0.f));
		}
	}

	UBorder* Bubble = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	const FLinearColor Fill = bUser ? WithAlpha(Palette.AccentColor, 0.18f) : Palette.RowBackground;
	const FLinearColor Outline = !bUser && Message.Outcome == EStageAIOutcome::Refused ? WithAlpha(Palette.WarningColor, 0.6f) : Palette.Divider;
	Bubble->SetBrush(MakeBox(Fill, BubbleRadius, Outline, 1.f));
	Bubble->SetPadding(FMargin(9.f, 6.f));
	Bubble->SetContent(Content);

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	const auto AddInset = [this, Row]()
	{
		USpacer* Inset = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
		Inset->SetSize(FVector2D(BubbleInset, 1.f));
		Row->AddChildToHorizontalBox(Inset);
	};
	if (bUser)
	{
		AddInset();
	}
	if (UHorizontalBoxSlot* BubbleSlot = Row->AddChildToHorizontalBox(Bubble))
	{
		BubbleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		BubbleSlot->SetHorizontalAlignment(bUser ? HAlign_Right : HAlign_Left);
	}
	if (!bUser)
	{
		AddInset();
	}
	return Row;
}

UWidget* UStageAIAssistantWidget::MakeDivider(const FText& Label, const FText& Tip)
{
	using namespace StageCraftWidgetStyle;
	const UStageCraftUITheme& Palette = GetTheme();
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Row->SetToolTipText(Tip);
	const auto AddRule = [this, Row, &Palette]()
	{
		UBorder* Rule = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Rule->SetBrush(MakeBox(Palette.Divider));
		Rule->SetPadding(FMargin(0.f, 0.5f));
		if (UHorizontalBoxSlot* RuleSlot = Row->AddChildToHorizontalBox(Rule))
		{
			RuleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			RuleSlot->SetVerticalAlignment(VAlign_Center);
		}
	};
	AddRule();
	if (UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(MakeText(Label, 7, TEXT("Bold"), Palette.TextDisabled)))
	{
		LabelSlot->SetPadding(FMargin(8.f, 0.f));
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}
	AddRule();
	return Row;
}

void UStageAIAssistantWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UStageAICommandSubsystem* Assistant = UWorld::GetSubsystem<UStageAICommandSubsystem>(GetWorld()))
	{
		BoundAssistant = Assistant;
		Assistant->OnConversationChanged.AddUniqueDynamic(this, &ThisClass::HandleConversationChanged);
	}
	const AModularPlayerController* Controller = Cast<AModularPlayerController>(GetOwningPlayer());
	if (UStageVoiceInputComponent* Voice = Controller ? Controller->GetVoiceInput() : nullptr)
	{
		BoundVoice = Voice;
		Voice->OnVoiceInputChanged.AddUniqueDynamic(this, &ThisClass::HandleVoiceInputChanged);
		Voice->OnTranscriptReady.AddUniqueDynamic(this, &ThisClass::HandleTranscriptReady);
	}
	Rebuild();
}

void UStageAIAssistantWidget::NativeDestruct()
{
	if (UStageAICommandSubsystem* Assistant = BoundAssistant.Get())
	{
		Assistant->OnConversationChanged.RemoveDynamic(this, &ThisClass::HandleConversationChanged);
	}
	if (UStageVoiceInputComponent* Voice = BoundVoice.Get())
	{
		Voice->OnVoiceInputChanged.RemoveDynamic(this, &ThisClass::HandleVoiceInputChanged);
		Voice->OnTranscriptReady.RemoveDynamic(this, &ThisClass::HandleTranscriptReady);
		// Closing the window while listening closes the microphone; a transcript would have nowhere to go.
		Voice->Cancel();
	}
	BoundVoice.Reset();
	BoundAssistant.Reset();
	bRebuildQueued = false;
	Super::NativeDestruct();
}

void UStageAIAssistantWidget::HandleConversationChanged()
{
	CopiedMessageIndex = INDEX_NONE;
	RequestRebuild();
}

void UStageAIAssistantWidget::RequestRebuild()
{
	UWorld* World = GetWorld();
	if (bRebuildQueued || !World)
	{
		return;
	}
	bRebuildQueued = true;
	World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		bRebuildQueued = false;
		Rebuild();
	}));
}

void UStageAIAssistantWidget::Rebuild()
{
	const UStageAICommandSubsystem* Assistant = GetAssistant();
	const UStageCraftUITheme& Palette = GetTheme();
	const bool bBusy = Assistant && Assistant->IsBusy();

	if (MessageList)
	{
		MessageList->ClearChildren();
		const auto AddRow = [this](UWidget* Widget)
		{
			if (UVerticalBoxSlot* RowSlot = MessageList->AddChildToVerticalBox(Widget))
			{
				RowSlot->SetPadding(FMargin(0.f, 3.f));
			}
		};
		if (!Assistant || Assistant->GetMessages().IsEmpty())
		{
			UTextBlock* Welcome = MakeText(Assistant
				? FText::Format(INVTEXT("{0}\n{1}"),
					LOCTEXT("Welcome", "Ask me about the stage (\"how heavy is the stage?\", \"list cues\"), how to do something (\"how do I store a cue?\", \"where is blackout?\") or tell me what to do (\"add 6 moving heads\", \"make it rain\", \"store cue 1 called Intro\"). Type \"help\" for everything I understand."),
					// The same invitation in Armenian, which the panel always shows: it tells Armenian speakers they can write in their language.
					INVTEXT("Կարող եք գրել նաև հայերեն՝ «քանի՞ սարք կա», «ավելացրու 4 շարժական գլուխ», «թող անձրև գա»։"))
				: LOCTEXT("NoAssistant", "The AI assistant is not available in this level."), 9, TEXT("Italic"), Palette.TextSecondary);
			Welcome->SetAutoWrapText(true);
			AddRow(Welcome);
		}
		else
		{
			const double Start = FPlatformTime::Seconds();
			const TArray<FStageAIMessage>& Messages = Assistant->GetMessages();
			TArray<TObjectPtr<UWidget>> Rows;
			TArray<uint32> Keys;
			Rows.Reserve(Messages.Num());
			Keys.Reserve(Messages.Num());
			int32 Built = 0;
			// Lines restored from the scene file (Docs/ADR/0016 §9) read like live ones; the rules tell the player which lines were
			// said in an earlier session, before "them" and the open card were forgotten. Built fresh each time: they are two rows.
			const int32 Restored = FMath::Min(Assistant->GetRestoredMessageCount(), Messages.Num());
			for (int32 Index = 0; Index < Messages.Num(); ++Index)
			{
				if (Restored > 0 && Index == 0)
				{
					AddRow(MakeDivider(LOCTEXT("SavedDivider", "SAVED WITH THIS STAGE"),
						LOCTEXT("SavedDividerTip", "These lines were saved with the stage in an earlier session. \"Them\" and \"again\" no longer refer to them.")));
				}
				else if (Restored > 0 && Index == Restored)
				{
					AddRow(MakeDivider(LOCTEXT("SessionDivider", "THIS SESSION"), LOCTEXT("SessionDividerTip", "Lines from now on.")));
				}
				const uint32 Key = MakeMessageKey(Messages[Index], Index);
				UWidget* Row = MessageRowKeys.IsValidIndex(Index) && MessageRowKeys[Index] == Key && MessageRows.IsValidIndex(Index) ? MessageRows[Index].Get() : nullptr;
				if (!Row)
				{
					Row = BuildMessage(Messages[Index], Index);
					++Built;
				}
				AddRow(Row);
				Rows.Add(Row);
				Keys.Add(Key);
			}
			MessageRows = MoveTemp(Rows);
			MessageRowKeys = MoveTemp(Keys);
			UE_LOG(LogStageCraft, Verbose, TEXT("Assistant panel: %d message rows, %d built, %d reused, %.2f ms."), Messages.Num(), Built, Messages.Num() - Built,
				(FPlatformTime::Seconds() - Start) * 1000.0);
		}
		if (!Assistant || Assistant->GetMessages().IsEmpty())
		{
			MessageRows.Reset();
			MessageRowKeys.Reset();
		}
		if (Assistant && Assistant->GetState() == EStageAIAssistantState::Interpreting)
		{
			AddRow(MakeText(LOCTEXT("Thinking", "Thinking…"), 8, TEXT("Italic"), Palette.TextSecondary));
		}
	}
	if (MessageScroll)
	{
		MessageScroll->ScrollToEnd();
		FollowEnd(StageAIAssistantWidget::ScrollFollowFrames);
	}

	if (PromptField)
	{
		PromptField->SetIsReadOnly(bBusy || !Assistant);
	}
	if (SendButton)
	{
		StyleButton(*SendButton, true, !bBusy && Assistant);
	}
	if (ClearButton)
	{
		StyleButton(*ClearButton, false, !bBusy && Assistant && !Assistant->GetMessages().IsEmpty());
	}
	if (AskFirstButton)
	{
		const AModularPlayerController* Controller = Cast<AModularPlayerController>(GetOwningPlayer());
		StyleButton(*AskFirstButton, Controller && Controller->IsAssistantAskingBeforeChanges(), Controller != nullptr);
	}
	for (UStageChoiceButton* Chip : ChipButtons)
	{
		StyleButton(*Chip, false, !bBusy && Assistant);
	}
	if (FooterText)
	{
		FooterText->SetText(Assistant ? Assistant->GetInterpreterDescription() : FText::GetEmpty());
	}
	RefreshVoice();
}

void UStageAIAssistantWidget::RefreshVoice()
{
	const UStageVoiceInputComponent* Voice = GetVoice();
	const UStageAICommandSubsystem* Assistant = GetAssistant();
	const EStageVoiceInputState State = Voice ? Voice->GetState() : EStageVoiceInputState::Idle;
	if (MicButton)
	{
		FText Unavailable = LOCTEXT("MicNoComponent", "Voice prompts are not available for this player.");
		const bool bAvailable = Voice && Voice->IsAvailable(Unavailable);
		const bool bEnabled = State == EStageVoiceInputState::Recording || (State == EStageVoiceInputState::Idle && bAvailable && Assistant && !Assistant->IsBusy());
		StyleButton(*MicButton, /*bPrimary*/ State == EStageVoiceInputState::Recording, bEnabled);
		if (UTextBlock* Label = Cast<UTextBlock>(MicButton->GetContent()))
		{
			Label->SetText(State == EStageVoiceInputState::Recording ? LOCTEXT("MicStop", "STOP")
				: State == EStageVoiceInputState::Transcribing ? LOCTEXT("MicBusy", "…") : LOCTEXT("Mic", "MIC"));
		}
		MicButton->SetToolTipText(!bAvailable && State == EStageVoiceInputState::Idle ? Unavailable
			: State == EStageVoiceInputState::Recording ? LOCTEXT("MicStopTip", "Stop listening and turn the recording into text.")
			: FText::Format(LOCTEXT("MicTip", "Speak a request in English or Armenian: press MIC, talk, press STOP (at most {0} s). The recording is sent to the speech service and the text appears in the field; Enter sends it."),
				FText::AsNumber(FMath::RoundToInt(GetDefault<UStageAIAssistantSettings>()->GetMaxRecordingSeconds()))));
	}
	if (VoiceText)
	{
		const FText Status = Voice ? Voice->GetStatus() : FText::GetEmpty();
		VoiceText->SetText(Status);
		VoiceText->SetVisibility(Status.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		VoiceText->SetColorAndOpacity(FSlateColor(State == EStageVoiceInputState::Recording ? GetTheme().AccentColor : GetTheme().TextSecondary));
	}
}

void UStageAIAssistantWidget::HandleVoiceInputChanged()
{
	RefreshVoice();
}

void UStageAIAssistantWidget::HandleMicPicked(int32 Unused)
{
	UStageVoiceInputComponent* Voice = GetVoice();
	if (!Voice)
	{
		return;
	}
	if (Voice->GetState() == EStageVoiceInputState::Recording)
	{
		Voice->StopRecording();
	}
	else if (Voice->GetState() == EStageVoiceInputState::Idle)
	{
		// A refusal (microphone missing, no key) becomes the voice status line through OnVoiceInputChanged.
		Voice->StartRecording();
	}
	RefreshVoice();
}

void UStageAIAssistantWidget::HandleTranscriptReady(const FString& Text)
{
	if (!PromptField)
	{
		return;
	}
	if (GetDefault<UStageAIAssistantSettings>()->SendsTranscriptImmediately() && SendPrompt(Text))
	{
		PromptField->SetText(FText::GetEmpty());
		return;
	}
	// Recognition can mishear: the text waits in the field to be checked, and Enter or SEND sends it.
	PromptField->SetText(FText::FromString(Text));
	PromptField->SetKeyboardFocus();
}

void UStageAIAssistantWidget::FollowEnd(int32 Frames)
{
	UWorld* World = GetWorld();
	if (Frames <= 0 || !World)
	{
		return;
	}
	World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Frames]()
	{
		if (MessageScroll)
		{
			MessageScroll->ScrollToEnd();
			FollowEnd(Frames - 1);
		}
	}));
}

bool UStageAIAssistantWidget::SendPrompt(const FString& Prompt)
{
	AModularPlayerController* Controller = Cast<AModularPlayerController>(GetOwningPlayer());
	return Controller && Controller->RequestAssistantPrompt(Prompt.Left(StageAICommandParser::MaxPromptLength));
}

void UStageAIAssistantWidget::HandleApplyPicked(int32 ProposalId)
{
	AnswerProposal(ProposalId, /*bApply*/ true);
}

void UStageAIAssistantWidget::HandleCancelPicked(int32 ProposalId)
{
	AnswerProposal(ProposalId, /*bApply*/ false);
}

bool UStageAIAssistantWidget::AnswerProposal(int32 ProposalId, bool bApply)
{
	// A card left over from before a rebuild answers nothing: only the open proposal is applied or cancelled.
	const UStageAICommandSubsystem* Assistant = GetAssistant();
	AModularPlayerController* Controller = Cast<AModularPlayerController>(GetOwningPlayer());
	return Assistant && Controller && ProposalId != 0 && ProposalId == Assistant->GetOpenProposalId() && Controller->RequestAssistantProposal(bApply);
}

void UStageAIAssistantWidget::HandleAskFirstPicked(int32 Unused)
{
	if (AModularPlayerController* Controller = Cast<AModularPlayerController>(GetOwningPlayer()))
	{
		Controller->SetAssistantAskingBeforeChanges(!Controller->IsAssistantAskingBeforeChanges());
		if (AskFirstButton)
		{
			StyleButton(*AskFirstButton, Controller->IsAssistantAskingBeforeChanges(), true);
		}
	}
}

void UStageAIAssistantWidget::HandleChipPicked(int32 Index)
{
	const TArray<StageAIAssistantWidget::FChip> Chips = StageAIAssistantWidget::GetChips();
	if (Chips.IsValidIndex(Index))
	{
		SendPrompt(Chips[Index].Prompt);
	}
}

void UStageAIAssistantWidget::HandleSendPicked(int32 Unused)
{
	if (PromptField && SendPrompt(PromptField->GetText().ToString()))
	{
		PromptField->SetText(FText::GetEmpty());
	}
}

void UStageAIAssistantWidget::HandleClearPicked(int32 Unused)
{
	if (UStageAICommandSubsystem* Assistant = GetAssistant())
	{
		Assistant->ClearConversation();
	}
}

void UStageAIAssistantWidget::HandleCopyPicked(int32 MessageIndex)
{
	const UStageAICommandSubsystem* Assistant = GetAssistant();
	if (!Assistant || !Assistant->GetMessages().IsValidIndex(MessageIndex))
	{
		return;
	}
	// The displayed text, exactly as shown (FText::ToString is the current culture's display string).
	FPlatformApplicationMisc::ClipboardCopy(*Assistant->GetMessages()[MessageIndex].Text.ToString());
	CopiedMessageIndex = MessageIndex;
	RequestRebuild();
}

void UStageAIAssistantWidget::HandleShowMePicked(int32 MessageIndex)
{
	const UStageAICommandSubsystem* Assistant = GetAssistant();
	if (!Assistant || !Assistant->GetMessages().IsValidIndex(MessageIndex))
	{
		return;
	}
	// Opening a panel and pointing at a control is navigation, not a stage change: no request bridge is involved.
	const FStageAIReference& Reference = Assistant->GetMessages()[MessageIndex].Reference;
	UGameInstance* GameInstance = GetGameInstance();
	if (UStageWorkspaceSubsystem* Workspace = GameInstance ? GameInstance->GetSubsystem<UStageWorkspaceSubsystem>() : nullptr)
	{
		Workspace->ShowControl(Reference.Panel, Reference.Control);
	}
}

void UStageAIAssistantWidget::HandleTextCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	if (CommitMethod == ETextCommit::OnEnter && PromptField && SendPrompt(Text.ToString()))
	{
		PromptField->SetText(FText::GetEmpty());
	}
}

#undef LOCTEXT_NAMESPACE
