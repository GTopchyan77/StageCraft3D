// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/StageCuePanel.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "Player/ModularPlayerController.h"
#include "Show/StageCueTimeline.h"
#include "Subsystems/ShowControlSubsystem.h"
#include "TimerManager.h"
#include "UI/StageCraftUITheme.h"
#include "UI/StageCraftWidgetStyle.h"
#include "UI/StageToolButton.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(StageCuePanel)

#define LOCTEXT_NAMESPACE "StageCuePanel"

TConstArrayView<FStageUIAnchor> UStageCuePanel::GetAnchors()
{
	static const FStageUIAnchor Anchors[] = {
		{ TEXT("CueList"), LOCTEXT("CueListAnchor", "Cue list"), LOCTEXT("TitleTip", "The show's cue list. Cues track: each holds what it changes, earlier cues give the rest. GO plays the next cue with its timing.") },
		{ TEXT("Go"), LOCTEXT("Go", "GO"), LOCTEXT("GoTip", "Play the next cue.") },
		{ TEXT("Back"), LOCTEXT("Back", "BACK"), LOCTEXT("BackTip", "Play the previous cue with its own fade time.") },
		{ TEXT("Internal"), LOCTEXT("Internal", "INTERNAL"), LOCTEXT("InternalTip", "The cue list drives the fixtures (StageCraft is the console).") },
		{ TEXT("External"), LOCTEXT("External", "EXTERNAL DMX"), LOCTEXT("ExternalTip", "Incoming DMX drives the fixtures (StageCraft visualises an external console). Cues cannot play; STORE records the incoming look.") },
		{ TEXT("ViewList"), LOCTEXT("ViewList", "LIST"), LOCTEXT("ViewListTip", "Show the cues as a list to edit: times, triggers, labels.") },
		{ TEXT("ViewTimeline"), LOCTEXT("ViewTimeline", "TIMELINE"), LOCTEXT("ViewTimelineTip", "Show the cues in time: each GO and the Follow and Wait cues that run on from it by themselves, with when each one starts and how long it fades.") },
		{ TEXT("RecordNumber"), LOCTEXT("RecordCueAnchor", "Cue number to record"), LOCTEXT("RecordNumberTip", "Number of the cue to record. Decimals insert a cue between two others (2.5).") },
		{ TEXT("RecordFade"), LOCTEXT("RecordFadeAnchor", "IN time of the new cue"), LOCTEXT("RecordFadeTip", "The cue's In time: seconds its values take to arrive when it plays (a new cue only).") },
		{ TEXT("ModeLook"), LOCTEXT("ModeLook", "LOOK"), LOCTEXT("ModeLookTip", "Store every fixture's whole look as a blocked cue that inherits nothing.") },
		{ TEXT("ModeTrack"), LOCTEXT("ModeTrack", "TRACK"), LOCTEXT("ModeTrackTip", "Store what the programmer holds. It tracks: later cues keep it until they change it.") },
		{ TEXT("ModeCueOnly"), LOCTEXT("ModeCueOnly", "CUE ONLY"), LOCTEXT("ModeCueOnlyTip", "Store what the programmer holds in this cue only: the next cue keeps its old values.") },
		{ TEXT("Store"), LOCTEXT("Store", "STORE"), LOCTEXT("StoreTip", "Record the cue as the store mode says.") },
	};
	return Anchors;
}

namespace StageCuePanel
{
	const FStageUIAnchor& Anchor(FName ControlId)
	{
		return StageUIAnchors::Get(UStageCuePanel::GetAnchors(), ControlId);
	}

	constexpr float ActiveMarkerWidth = 14.f;
	constexpr float NumberWidth = 64.f;
	constexpr float FadeWidth = 58.f;
	constexpr float FixturesWidth = 44.f;
	constexpr float EffectsWidth = 36.f;
	constexpr float RowButtonWidth = 58.f;
	constexpr float DefaultFadeTime = 2.f;
	constexpr float TimeWidth = 44.f;
	constexpr float TriggerWidth = 62.f;
	constexpr float ToggleWidth = 22.f;
	constexpr float FeatureLabelWidth = 34.f;
	constexpr float TimelineLabelWidth = 150.f;
	constexpr float TimelineTimesWidth = 92.f;
	constexpr float TimelineBarHeight = 12.f;
	/** An instant cue still gets a visible tick on the timeline. */
	constexpr float InstantTickWidth = 3.f;

	// Transport, source and view buttons report these choice indices.
	constexpr int32 ChoiceGo = 0;
	constexpr int32 ChoiceBack = 1;
	constexpr int32 ChoiceInternal = 0;
	constexpr int32 ChoiceExternal = 1;
	constexpr int32 ChoiceList = 0;
	constexpr int32 ChoiceTimeline = 1;

	// Time fields report these ids; a feature time is FieldFeatureBase + its EStagePaletteKind.
	constexpr int32 FieldIn = 0;
	constexpr int32 FieldOut = 1;
	constexpr int32 FieldDelay = 2;
	constexpr int32 FieldWait = 3;
	constexpr int32 FieldFeatureBase = 10;

	FText TriggerLabel(const FStageCueTiming& Timing)
	{
		switch (Timing.Trigger)
		{
		case EStageCueTrigger::Follow:
			return LOCTEXT("TriggerFollow", "FOLLOW");
		case EStageCueTrigger::Wait:
			return FText::Format(LOCTEXT("TriggerWait", "WAIT {0}"), FText::AsNumber(Timing.WaitTime));
		default:
			return LOCTEXT("TriggerGo", "GO");
		}
	}

	FText StoreModeLabel(EStageCueStoreMode Mode)
	{
		switch (Mode)
		{
		case EStageCueStoreMode::Track:
			return Anchor(TEXT("ModeTrack")).Label;
		case EStageCueStoreMode::CueOnly:
			return Anchor(TEXT("ModeCueOnly")).Label;
		default:
			return Anchor(TEXT("ModeLook")).Label;
		}
	}

	FText StoreModeTip(EStageCueStoreMode Mode)
	{
		switch (Mode)
		{
		case EStageCueStoreMode::Track:
			return Anchor(TEXT("ModeTrack")).Tooltip;
		case EStageCueStoreMode::CueOnly:
			return Anchor(TEXT("ModeCueOnly")).Tooltip;
		default:
			return Anchor(TEXT("ModeLook")).Tooltip;
		}
	}

	FText FormatCueNumber(float CueNumber)
	{
		// "1", "2.5", "3.125": as many decimals as the number has, like a console's cue list.
		FNumberFormattingOptions Options;
		Options.SetUseGrouping(false).SetMinimumFractionalDigits(0).SetMaximumFractionalDigits(3);
		return FText::AsNumber(CueNumber, &Options);
	}

	/** "4", "2.5", "0.25": timeline seconds, without trailing zeros. */
	FText FormatSeconds(float Seconds)
	{
		FNumberFormattingOptions Options;
		Options.SetUseGrouping(false).SetMinimumFractionalDigits(0).SetMaximumFractionalDigits(2);
		return FText::AsNumber(Seconds, &Options);
	}
}

// --- Row fields ---

void UStageCueLabelField::Configure(float InCueNumber)
{
	CueNumber = InCueNumber;
	OnTextCommitted.AddUniqueDynamic(this, &ThisClass::HandleTextCommitted);
}

void UStageCueLabelField::HandleTextCommitted(const FText& InText, ETextCommit::Type CommitMethod)
{
	// Escape reverts the text (SetRevertTextOnEscape) and must not write.
	if (CommitMethod != ETextCommit::OnCleared)
	{
		OnLabelCommitted.ExecuteIfBound(CueNumber, InText);
	}
}

void UStageCueFadeField::Configure(float InCueNumber, int32 InFieldId)
{
	CueNumber = InCueNumber;
	FieldId = InFieldId;
	OnValueCommitted.AddUniqueDynamic(this, &ThisClass::HandleValueCommitted);
	OnEndSliderMovement.AddUniqueDynamic(this, &ThisClass::HandleEndSliderMovement);
}

void UStageCueFadeField::HandleValueCommitted(float InValue, ETextCommit::Type CommitMethod)
{
	OnTimeCommitted.ExecuteIfBound(CueNumber, FieldId, InValue);
}

void UStageCueFadeField::HandleEndSliderMovement(float InValue)
{
	OnTimeCommitted.ExecuteIfBound(CueNumber, FieldId, InValue);
}

// --- UStageCuePanel ---

const UStageCraftUITheme& UStageCuePanel::GetTheme() const
{
	return StageCraftWidgetStyle::ResolveTheme(Theme);
}

AModularPlayerController* UStageCuePanel::GetStageController() const
{
	return Cast<AModularPlayerController>(GetOwningPlayer());
}

UTextBlock* UStageCuePanel::MakeText(const FText& Text, int32 Size, FName Typeface, const FLinearColor& Color)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(Text);
	Block->SetFont(StageCraftWidgetStyle::MakeFont(Size, Typeface));
	Block->SetColorAndOpacity(FSlateColor(Color));
	return Block;
}

UWidget* UStageCuePanel::MakeCell(UWidget& Content, float Width)
{
	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Box->SetWidthOverride(Width);
	Box->SetContent(&Content);
	return Box;
}

FButtonStyle UStageCuePanel::MakeButtonStyle(bool bHighlighted) const
{
	using namespace StageCraftWidgetStyle;
	const UStageCraftUITheme& Palette = GetTheme();
	const FLinearColor Fill = bHighlighted ? WithAlpha(Palette.AccentColor, 0.35f) : FLinearColor::Transparent;
	FButtonStyle Style = MakeFlatButton(Fill, bHighlighted ? WithAlpha(Palette.AccentColor, 0.5f) : Palette.RowHover, Palette.Divider);
	Style.SetNormal(MakeBox(Fill, CornerRadius, Palette.Divider, 1.f));
	return Style;
}

void UStageCuePanel::SetSegmentActive(UStageChoiceButton& Button, bool bActive)
{
	// The chosen option of a segmented choice is lit, like the viewport toolbar's segments; both stay clickable.
	Button.SetStyle(MakeButtonStyle(bActive));
	if (UTextBlock* Label = Cast<UTextBlock>(Button.GetChildAt(0)))
	{
		Label->SetColorAndOpacity(FSlateColor(bActive ? GetTheme().TextPrimary : GetTheme().TextSecondary));
	}
}

UStageChoiceButton* UStageCuePanel::MakeButton(const FText& Label, const FText& ToolTip, int32 ChoiceIndex, bool bPrimary)
{
	using namespace StageCraftWidgetStyle;
	const UStageCraftUITheme& Palette = GetTheme();

	UStageChoiceButton* Button = WidgetTree->ConstructWidget<UStageChoiceButton>(UStageChoiceButton::StaticClass());
	Button->SetStyle(MakeButtonStyle(bPrimary));
	Button->SetToolTipText(ToolTip);
	Button->SetChoiceIndex(ChoiceIndex);
	if (UButtonSlot* LabelSlot = Cast<UButtonSlot>(Button->AddChild(MakeText(Label, 7, TEXT("Bold"), bPrimary ? Palette.TextPrimary : Palette.TextSecondary))))
	{
		LabelSlot->SetPadding(FMargin(8.f, 4.f));
		LabelSlot->SetHorizontalAlignment(HAlign_Center);
	}
	return Button;
}

USpinBox* UStageCuePanel::MakeNumberField(float Value, float Min, float Max, float Delta, int32 Digits, const FText& ToolTip)
{
	const UStageCraftUITheme& Palette = GetTheme();
	USpinBox* Field = WidgetTree->ConstructWidget<USpinBox>(USpinBox::StaticClass());
	Field->SetWidgetStyle(StageCraftWidgetStyle::MakeNumericField(Palette));
	Field->SetFont(StageCraftWidgetStyle::MakeFont(8));
	Field->SetForegroundColor(Palette.TextPrimary);
	Field->SetMinDesiredWidth(0.f);
	Field->SetMinFractionalDigits(0);
	Field->SetMaxFractionalDigits(Digits);
	Field->SetDelta(Delta);
	Field->SetMinValue(Min);
	Field->SetMaxValue(Max);
	Field->SetMinSliderValue(Min);
	Field->SetMaxSliderValue(Max);
	Field->SetValue(Value);
	Field->SetToolTipText(ToolTip);
	return Field;
}

void UStageCuePanel::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
}

void UStageCuePanel::BuildTree()
{
	AnchorWidgets.Reset();
	using namespace StageCraftWidgetStyle;
	const UStageCraftUITheme& Palette = GetTheme();

	UBorder* Root = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Root"));
	Root->SetBrush(MakeBox(Palette.PanelBackground));
	Root->SetPadding(FMargin(0.f));
	WidgetTree->RootWidget = Root;

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	Root->SetContent(Column);
	Column->AddChildToVerticalBox(BuildTransport());
	Column->AddChildToVerticalBox(BuildRecordRow());
	ColumnTitles = MakeColumnTitles();
	Column->AddChildToVerticalBox(ColumnTitles);
	TimelineTitles = MakeTimelineTitles();
	Column->AddChildToVerticalBox(TimelineTitles);

	EmptyText = MakeText(LOCTEXT("Empty", "No cues yet. Set up a look with the inspector or the faders (it goes into the programmer), then STORE it as cue 1."), 8, TEXT("Italic"), Palette.TextSecondary);
	EmptyText->SetAutoWrapText(true);
	EmptyText->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* EmptySlot = Column->AddChildToVerticalBox(EmptyText))
	{
		EmptySlot->SetPadding(FMargin(12.f, 16.f));
	}

	UScrollBox* ListScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("ListScroll"));
	ListScroll->SetWidgetBarStyle(MakeScrollBar(Palette));
	ListScroll->SetScrollbarThickness(FVector2D(6.f, 6.f));
	if (UVerticalBoxSlot* ListSlot = Column->AddChildToVerticalBox(ListScroll))
	{
		ListSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	ListBody = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ListBody"));
	ListScroll->AddChild(ListBody);
}

UWidget* UStageCuePanel::BuildTransport()
{
	using namespace StageCraftWidgetStyle;
	using namespace StageCuePanel;
	const UStageCraftUITheme& Palette = GetTheme();

	UBorder* Header = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Header"));
	Header->SetBrush(MakeBox(Palette.PanelHeader));
	Header->SetPadding(FMargin(10.f, 6.f));
	UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Header->SetContent(Line);

	const auto Add = [Line](UWidget* Widget, float LeftGap, bool bFill)
	{
		if (UHorizontalBoxSlot* WidgetSlot = Line->AddChildToHorizontalBox(Widget))
		{
			WidgetSlot->SetVerticalAlignment(VAlign_Center);
			WidgetSlot->SetPadding(FMargin(LeftGap, 0.f, 0.f, 0.f));
			if (bFill)
			{
				WidgetSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			}
		}
	};

	UTextBlock* Title = MakeText(LOCTEXT("Title", "CUES"), 9, TEXT("Bold"), Palette.TextPrimary);
	Title->SetToolTipText(StageCuePanel::Anchor(TEXT("CueList")).Tooltip);
	AnchorWidgets.Add(TEXT("CueList"), Title);
	Add(Title, 0.f, false);

	GoButton = MakeButton(StageCuePanel::Anchor(TEXT("Go")).Label, StageCuePanel::Anchor(TEXT("Go")).Tooltip, ChoiceGo, true);
	AnchorWidgets.Add(TEXT("Go"), GoButton);
	GoButton->OnPicked.BindUObject(this, &ThisClass::HandleTransportPicked);
	Add(GoButton, 12.f, false);
	BackButton = MakeButton(StageCuePanel::Anchor(TEXT("Back")).Label, StageCuePanel::Anchor(TEXT("Back")).Tooltip, ChoiceBack, false);
	AnchorWidgets.Add(TEXT("Back"), BackButton);
	BackButton->OnPicked.BindUObject(this, &ThisClass::HandleTransportPicked);
	Add(BackButton, 4.f, false);

	ActiveCueText = MakeText(FText::GetEmpty(), 8, TEXT("Bold"), Palette.AccentColor);
	ActiveCueText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	Add(ActiveCueText, 10.f, true);

	SubtitleText = MakeText(FText::GetEmpty(), 7, TEXT("Regular"), Palette.TextSecondary);
	Add(SubtitleText, 10.f, false);

	ListViewButton = MakeButton(StageCuePanel::Anchor(TEXT("ViewList")).Label, StageCuePanel::Anchor(TEXT("ViewList")).Tooltip, ChoiceList, CueView == ECueView::List);
	AnchorWidgets.Add(TEXT("ViewList"), ListViewButton);
	ListViewButton->OnPicked.BindUObject(this, &ThisClass::HandleViewPicked);
	Add(ListViewButton, 10.f, false);
	TimelineViewButton = MakeButton(StageCuePanel::Anchor(TEXT("ViewTimeline")).Label, StageCuePanel::Anchor(TEXT("ViewTimeline")).Tooltip, ChoiceTimeline, CueView == ECueView::Timeline);
	AnchorWidgets.Add(TEXT("ViewTimeline"), TimelineViewButton);
	TimelineViewButton->OnPicked.BindUObject(this, &ThisClass::HandleViewPicked);
	Add(TimelineViewButton, 2.f, false);

	InternalButton = MakeButton(StageCuePanel::Anchor(TEXT("Internal")).Label, StageCuePanel::Anchor(TEXT("Internal")).Tooltip, ChoiceInternal, false);
	AnchorWidgets.Add(TEXT("Internal"), InternalButton);
	InternalButton->OnPicked.BindUObject(this, &ThisClass::HandleSourcePicked);
	Add(InternalButton, 10.f, false);
	ExternalButton = MakeButton(StageCuePanel::Anchor(TEXT("External")).Label, StageCuePanel::Anchor(TEXT("External")).Tooltip, ChoiceExternal, false);
	AnchorWidgets.Add(TEXT("External"), ExternalButton);
	ExternalButton->OnPicked.BindUObject(this, &ThisClass::HandleSourcePicked);
	Add(ExternalButton, 2.f, false);
	return Header;
}

UWidget* UStageCuePanel::BuildRecordRow()
{
	using namespace StageCraftWidgetStyle;
	using namespace StageCuePanel;
	const UStageCraftUITheme& Palette = GetTheme();

	UBorder* Row = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RecordRow"));
	Row->SetBrush(MakeBox(Palette.PanelBackground));
	Row->SetPadding(FMargin(10.f, 5.f));
	UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Row->SetContent(Line);

	const auto Add = [Line](UWidget* Widget, float LeftGap, bool bFill)
	{
		if (UHorizontalBoxSlot* WidgetSlot = Line->AddChildToHorizontalBox(Widget))
		{
			WidgetSlot->SetVerticalAlignment(VAlign_Center);
			WidgetSlot->SetPadding(FMargin(LeftGap, 0.f, 0.f, 0.f));
			if (bFill)
			{
				WidgetSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			}
		}
	};
	const auto Sized = [this](UWidget& Content, float Width)
	{
		USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Box->SetWidthOverride(Width);
		Box->SetHeightOverride(FieldHeight);
		Box->SetContent(&Content);
		return Box;
	};

	Add(MakeText(LOCTEXT("RecordCue", "CUE"), 7, TEXT("Bold"), Palette.TextSecondary), 0.f, false);
	RecordNumberField = MakeNumberField(1.f, StageCueRules::MinCueNumber, StageCueRules::MaxCueNumber, 1.f, 3,
		Anchor(TEXT("RecordNumber")).Tooltip);
	AnchorWidgets.Add(TEXT("RecordNumber"), RecordNumberField);
	RecordNumberField->OnValueChanged.AddUniqueDynamic(this, &ThisClass::HandleRecordNumberChanged);
	Add(Sized(*RecordNumberField, NumberWidth), 6.f, false);

	RecordLabelField = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("RecordLabel"));
	FEditableTextBoxStyle TextStyle = MakeInputField(Palette);
	TextStyle.SetPadding(FMargin(FieldTextInset, 2.f));
	RecordLabelField->SetWidgetStyle(TextStyle);
	RecordLabelField->SetHintText(LOCTEXT("RecordLabelHint", "Label (optional)"));
	RecordLabelField->SetRevertTextOnEscape(true);
	USizeBox* LabelBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	LabelBox->SetHeightOverride(FieldHeight);
	LabelBox->SetContent(RecordLabelField);
	Add(LabelBox, 6.f, true);

	Add(MakeText(LOCTEXT("RecordFade", "IN"), 7, TEXT("Bold"), Palette.TextSecondary), 8.f, false);
	RecordFadeField = MakeNumberField(DefaultFadeTime, 0.f, StageCueRules::MaxFadeTime, 0.1f, 2,
		Anchor(TEXT("RecordFade")).Tooltip);
	AnchorWidgets.Add(TEXT("RecordFade"), RecordFadeField);
	Add(Sized(*RecordFadeField, FadeWidth), 6.f, false);

	StoreModeButtons.Reset();
	for (const EStageCueStoreMode Mode : { EStageCueStoreMode::Look, EStageCueStoreMode::Track, EStageCueStoreMode::CueOnly })
	{
		UStageChoiceButton* ModeButton = MakeButton(StoreModeLabel(Mode), StoreModeTip(Mode), static_cast<int32>(Mode), Mode == StoreMode);
		ModeButton->OnPicked.BindUObject(this, &ThisClass::HandleStoreModePicked);
		Add(ModeButton, StoreModeButtons.IsEmpty() ? 8.f : 2.f, false);
		StoreModeButtons.Add(ModeButton);
		AnchorWidgets.Add(Mode == EStageCueStoreMode::Look ? FName(TEXT("ModeLook")) : Mode == EStageCueStoreMode::Track ? FName(TEXT("ModeTrack")) : FName(TEXT("ModeCueOnly")), ModeButton);
	}

	StoreButton = MakeButton(Anchor(TEXT("Store")).Label, Anchor(TEXT("Store")).Tooltip, 0, true);
	AnchorWidgets.Add(TEXT("Store"), StoreButton);
	StoreButton->OnPicked.BindUObject(this, &ThisClass::HandleStorePicked);
	StoreButtonText = Cast<UTextBlock>(StoreButton->GetChildAt(0));
	Add(StoreButton, 8.f, false);
	return Row;
}

UWidget* UStageCuePanel::MakeColumnTitles()
{
	using namespace StageCraftWidgetStyle;
	using namespace StageCuePanel;
	const UStageCraftUITheme& Palette = GetTheme();

	UBorder* Row = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ColumnTitles"));
	Row->SetBrush(MakeBox(Palette.PanelHeader));
	Row->SetPadding(FMargin(10.f, 3.f));
	UHorizontalBox* Cells = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Row->SetContent(Cells);

	const auto AddTitle = [this, Cells, &Palette](const FText& Title, float Width, float LeftGap)
	{
		UTextBlock* Text = MakeText(Title, 6, TEXT("Bold"), Palette.TextSecondary);
		UHorizontalBoxSlot* TitleSlot = Width > 0.f ? Cells->AddChildToHorizontalBox(MakeCell(*Text, Width)) : Cells->AddChildToHorizontalBox(Text);
		if (TitleSlot)
		{
			TitleSlot->SetPadding(FMargin(LeftGap, 0.f, 0.f, 0.f));
			TitleSlot->SetVerticalAlignment(VAlign_Center);
			if (Width <= 0.f)
			{
				TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			}
		}
	};
	AddTitle(FText::GetEmpty(), ActiveMarkerWidth, 0.f);
	AddTitle(LOCTEXT("NumberColumn", "CUE"), NumberWidth, 0.f);
	AddTitle(LOCTEXT("LabelColumn", "LABEL"), 0.f, 6.f);
	AddTitle(LOCTEXT("InColumn", "IN (s)"), TimeWidth, 6.f);
	AddTitle(LOCTEXT("OutColumn", "OUT"), TimeWidth, 4.f);
	AddTitle(LOCTEXT("DelayColumn", "DELAY"), TimeWidth, 4.f);
	AddTitle(LOCTEXT("TriggerColumn", "TRIGGER"), TriggerWidth, 4.f);
	AddTitle(LOCTEXT("BlockColumn", "BLK"), ToggleWidth, 4.f);
	AddTitle(LOCTEXT("FixturesColumn", "FIXT."), FixturesWidth, 6.f);
	AddTitle(LOCTEXT("EffectsColumn", "FX"), EffectsWidth, 4.f);
	AddTitle(FText::GetEmpty(), ToggleWidth + RowButtonWidth * 2.f + 8.f, 6.f);
	return Row;
}

UWidget* UStageCuePanel::MakeTimelineTitles()
{
	using namespace StageCraftWidgetStyle;
	using namespace StageCuePanel;
	const UStageCraftUITheme& Palette = GetTheme();

	UBorder* Row = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TimelineTitles"));
	Row->SetBrush(MakeBox(Palette.PanelHeader));
	Row->SetPadding(FMargin(10.f, 3.f));
	UHorizontalBox* Cells = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Row->SetContent(Cells);

	const auto AddTitle = [Cells](UWidget* Widget, float LeftGap, bool bFill)
	{
		if (UHorizontalBoxSlot* TitleSlot = Cells->AddChildToHorizontalBox(Widget))
		{
			TitleSlot->SetPadding(FMargin(LeftGap, 0.f, 0.f, 0.f));
			TitleSlot->SetVerticalAlignment(VAlign_Center);
			if (bFill)
			{
				TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			}
		}
	};
	AddTitle(MakeCell(*MakeText(FText::GetEmpty(), 6, TEXT("Bold"), Palette.TextSecondary), ActiveMarkerWidth), 0.f, false);
	AddTitle(MakeCell(*MakeText(LOCTEXT("NumberColumn", "CUE"), 6, TEXT("Bold"), Palette.TextSecondary), NumberWidth), 0.f, false);
	AddTitle(MakeCell(*MakeText(LOCTEXT("LabelColumn", "LABEL"), 6, TEXT("Bold"), Palette.TextSecondary), TimelineLabelWidth), 6.f, false);
	AddTitle(MakeText(LOCTEXT("TimelineZero", "0 s"), 6, TEXT("Bold"), Palette.TextSecondary), 6.f, true);
	TimelineScaleText = MakeText(FText::GetEmpty(), 6, TEXT("Bold"), Palette.TextSecondary);
	TimelineScaleText->SetToolTipText(LOCTEXT("ScaleTip", "Every bar is on one scale: from a GO (0 s) to the end of the longest sequence."));
	AddTitle(TimelineScaleText, 6.f, false);
	UTextBlock* Times = MakeText(LOCTEXT("TimesColumn", "START - END (s)"), 6, TEXT("Bold"), Palette.TextSecondary);
	Times->SetJustification(ETextJustify::Right);
	AddTitle(MakeCell(*Times, TimelineTimesWidth), 6.f, false);
	return Row;
}

UWidget* UStageCuePanel::MakeCueRow(const FShowCue& Cue, bool bActive, int32 RowIndex)
{
	using namespace StageCraftWidgetStyle;
	using namespace StageCuePanel;
	const UStageCraftUITheme& Palette = GetTheme();

	UBorder* Row = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Row->SetBrush(MakeBox(bActive ? WithAlpha(Palette.AccentColor, 0.18f) : (RowIndex % 2 == 0 ? FLinearColor::Transparent : Palette.RowBackground)));
	Row->SetPadding(FMargin(10.f, 2.f));
	UHorizontalBox* Cells = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Row->SetContent(Cells);

	const auto AddCell = [Cells](UWidget* Widget, float LeftGap, bool bFill)
	{
		if (UHorizontalBoxSlot* CellSlot = Cells->AddChildToHorizontalBox(Widget))
		{
			CellSlot->SetPadding(FMargin(LeftGap, 0.f, 0.f, 0.f));
			CellSlot->SetVerticalAlignment(VAlign_Center);
			if (bFill)
			{
				CellSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			}
		}
	};
	const auto Sized = [this](UWidget& Content, float Width)
	{
		USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		if (Width > 0.f)
		{
			Box->SetWidthOverride(Width);
		}
		Box->SetHeightOverride(FieldHeight);
		Box->SetContent(&Content);
		return Box;
	};

	UTextBlock* Marker = MakeText(bActive ? LOCTEXT("ActiveMarker", ">") : FText::GetEmpty(), 9, TEXT("Bold"), Palette.AccentColor);
	AddCell(MakeCell(*Marker, ActiveMarkerWidth), 0.f, false);

	UTextBlock* Number = MakeText(FormatCueNumber(Cue.Number), 9, TEXT("Bold"), bActive ? Palette.AccentColor : Palette.TextPrimary);
	AddCell(MakeCell(*Number, NumberWidth), 0.f, false);

	UStageCueLabelField* Label = WidgetTree->ConstructWidget<UStageCueLabelField>(UStageCueLabelField::StaticClass());
	FEditableTextBoxStyle TextStyle = MakeInputField(Palette);
	TextStyle.SetPadding(FMargin(FieldTextInset, 2.f));
	Label->SetWidgetStyle(TextStyle);
	Label->SetText(Cue.Label);
	Label->SetHintText(LOCTEXT("LabelHint", "No label"));
	Label->SetRevertTextOnEscape(true);
	Label->SetClearKeyboardFocusOnCommit(true);
	Label->Configure(Cue.Number);
	Label->OnLabelCommitted.BindUObject(this, &ThisClass::HandleLabelCommitted);
	AddCell(Sized(*Label, 0.f), 6.f, true);

	const FStageCueTiming& Timing = Cue.Timing;
	AddCell(Sized(*MakeTimeField(Cue.Number, FieldIn, Cue.FadeTime,
		LOCTEXT("InTip", "In time: seconds the cue's values take to arrive (unless a feature time says otherwise).")), TimeWidth), 6.f, false);
	AddCell(Sized(*MakeTimeField(Cue.Number, FieldOut, Timing.bHasOutTime ? Timing.OutTime : Cue.FadeTime,
		LOCTEXT("OutTip", "Out time: seconds for intensity going down. The same as In unless you change it.")), TimeWidth), 4.f, false);
	AddCell(Sized(*MakeTimeField(Cue.Number, FieldDelay, Timing.Delay,
		LOCTEXT("DelayTip", "Delay: seconds after the cue starts before anything in it moves.")), TimeWidth), 4.f, false);

	UStageChoiceButton* Trigger = MakeButton(TriggerLabel(Timing),
		LOCTEXT("TriggerTip", "What starts this cue: GO (your Go), FOLLOW (when the cue before it finishes) or WAIT (seconds after the cue before it starts; set the seconds in the detail line). Click to change."),
		RowIndex, Timing.Trigger != EStageCueTrigger::Go);
	Trigger->OnPicked.BindUObject(this, &ThisClass::HandleTriggerPicked);
	AddCell(MakeCell(*Trigger, TriggerWidth), 4.f, false);

	UStageChoiceButton* Block = MakeButton(LOCTEXT("BlockMark", "B"),
		Cue.bBlock ? LOCTEXT("BlockedTip", "Blocked: this cue inherits nothing from the cues before it. Click to let it track again.")
			: LOCTEXT("BlockTip", "Block: this cue keeps its look but stops inheriting from the cues before it. Click to block."),
		RowIndex, Cue.bBlock);
	Block->OnPicked.BindUObject(this, &ThisClass::HandleBlockPicked);
	AddCell(MakeCell(*Block, ToggleWidth), 4.f, false);

	UTextBlock* Fixtures = MakeText(FText::AsNumber(Cue.Fixtures.Num()), 8, TEXT("Regular"), Palette.TextSecondary);
	Fixtures->SetJustification(ETextJustify::Right);
	Fixtures->SetToolTipText(LOCTEXT("FixturesTip", "Fixtures this cue changes (a tracking cue holds only its changes; earlier cues give the rest)."));
	AddCell(MakeCell(*Fixtures, FixturesWidth), 6.f, false);

	// Effects the cue starts or changes, and stops (Docs/ADR/0027 §5): "2", "-1", "2 -1"; empty when it touches none.
	TArray<FString> EffectNames;
	for (const FStageEffectEntry& Entry : Cue.Effects)
	{
		EffectNames.Add(Entry.Effect.Name.ToString());
	}
	FString EffectsLabel = Cue.Effects.IsEmpty() ? FString() : FString::FromInt(Cue.Effects.Num());
	// ♪: one of them follows the music (Docs/ADR/0029 §4).
	if (Cue.Effects.ContainsByPredicate([](const FStageEffectEntry& Entry) { return Entry.Effect.UsesAudio(); }))
	{
		EffectsLabel += TEXT(" ♪");
	}
	if (!Cue.EffectStops.IsEmpty())
	{
		EffectsLabel += FString::Printf(TEXT("%s-%d"), EffectsLabel.IsEmpty() ? TEXT("") : TEXT(" "), Cue.EffectStops.Num());
	}
	UTextBlock* Effects = MakeText(FText::FromString(EffectsLabel), 8, TEXT("Regular"), Palette.TextSecondary);
	Effects->SetJustification(ETextJustify::Right);
	Effects->SetToolTipText(Cue.Effects.IsEmpty() && Cue.EffectStops.IsEmpty()
		? LOCTEXT("NoEffectsTip", "Effects: this cue starts and stops none (effects from earlier cues carry on).")
		: FText::Format(LOCTEXT("EffectsTip", "Effects this cue starts or changes: {0}. Effects it stops: {1}. They track into the cues that follow."),
			EffectNames.IsEmpty() ? LOCTEXT("EffectsNone", "none") : FText::FromString(FString::Join(EffectNames, TEXT(", "))),
			FText::AsNumber(Cue.EffectStops.Num())));
	AddCell(MakeCell(*Effects, EffectsWidth), 4.f, false);

	const bool bExpanded = ExpandedCues.Contains(Cue.Number);
	UStageChoiceButton* Detail = MakeButton(bExpanded ? LOCTEXT("Collapse", "-") : LOCTEXT("Expand", "+"),
		LOCTEXT("DetailTip", "Show or hide this cue's feature times, wait time and curve."), RowIndex, bExpanded);
	Detail->OnPicked.BindUObject(this, &ThisClass::HandleDetailPicked);
	AddCell(MakeCell(*Detail, ToggleWidth), 6.f, false);

	UStageChoiceButton* GoTo = MakeButton(LOCTEXT("GoTo", "GO TO"), LOCTEXT("GoToTip", "Crossfade to this cue."), RowIndex, false);
	GoTo->OnPicked.BindUObject(this, &ThisClass::HandleGoToPicked);
	AddCell(MakeCell(*GoTo, RowButtonWidth), 6.f, false);

	UStageChoiceButton* Delete = MakeButton(LOCTEXT("Delete", "DELETE"), LOCTEXT("DeleteTip", "Delete this cue (Ctrl+Z brings it back)."), RowIndex, false);
	Delete->OnPicked.BindUObject(this, &ThisClass::HandleDeletePicked);
	AddCell(MakeCell(*Delete, RowButtonWidth), 4.f, false);
	return Row;
}

UWidget* UStageCuePanel::MakeSequenceHeader(const TArray<FShowCue>& Cues, const FStageCueTimeline& Timeline, int32 SequenceIndex)
{
	using namespace StageCraftWidgetStyle;
	using namespace StageCuePanel;
	const UStageCraftUITheme& Palette = GetTheme();
	const FStageCueTimelineSequence& Sequence = Timeline.Sequences[SequenceIndex];
	const FShowCue& First = Cues[Timeline.Entries[Sequence.FirstEntry].CueIndex];
	const FShowCue& Last = Cues[Timeline.Entries[Sequence.FirstEntry + Sequence.NumEntries - 1].CueIndex];

	UBorder* Row = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Row->SetBrush(MakeBox(Palette.PanelHeader));
	Row->SetPadding(FMargin(10.f + ActiveMarkerWidth, 3.f, 10.f, 3.f));
	const FText Members = Sequence.NumEntries > 1
		? FText::Format(LOCTEXT("SequenceCues", "cues {0} - {1}"), FormatCueNumber(First.Number), FormatCueNumber(Last.Number))
		: FText::Format(LOCTEXT("SequenceCue", "cue {0}"), FormatCueNumber(First.Number));
	UTextBlock* Text = MakeText(FText::Format(LOCTEXT("SequenceHeader", "GO {0}   {1}   {2} s"), FText::AsNumber(SequenceIndex + 1), Members,
		FormatSeconds(Sequence.Length)), 7, TEXT("Bold"), Palette.TextSecondary);
	Text->SetToolTipText(Sequence.NumEntries > 1
		? LOCTEXT("SequenceTip", "One GO plays these cues: the first on your GO, the rest by themselves (Follow or Wait). The time is how long the whole run takes.")
		: LOCTEXT("SingleSequenceTip", "A cue played on its own GO. The time is its delay and its longest fade."));
	Row->SetContent(Text);
	return Row;
}

UWidget* UStageCuePanel::MakeBarSegment(const FLinearColor& Color, const FText& ToolTip)
{
	UBorder* Segment = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Segment->SetBrush(StageCraftWidgetStyle::MakeBox(Color));
	Segment->SetPadding(FMargin(0.f));
	Segment->SetToolTipText(ToolTip);
	return Segment;
}

UWidget* UStageCuePanel::MakeTimelineRow(const FShowCue& Cue, const FStageCueTimeline& Timeline, int32 EntryIndex, const FShowCue* NextCue, bool bActive)
{
	using namespace StageCraftWidgetStyle;
	using namespace StageCuePanel;
	const UStageCraftUITheme& Palette = GetTheme();
	const FStageCueTimelineEntry& Entry = Timeline.Entries[EntryIndex];

	UBorder* Row = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Row->SetBrush(MakeBox(bActive ? WithAlpha(Palette.AccentColor, 0.18f) : (EntryIndex % 2 == 0 ? FLinearColor::Transparent : Palette.RowBackground)));
	Row->SetPadding(FMargin(10.f, 4.f));
	UHorizontalBox* Cells = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Row->SetContent(Cells);
	const auto AddCell = [Cells](UWidget* Widget, float LeftGap, bool bFill)
	{
		if (UHorizontalBoxSlot* CellSlot = Cells->AddChildToHorizontalBox(Widget))
		{
			CellSlot->SetPadding(FMargin(LeftGap, 0.f, 0.f, 0.f));
			CellSlot->SetVerticalAlignment(VAlign_Center);
			if (bFill)
			{
				CellSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			}
		}
	};

	AddCell(MakeCell(*MakeText(bActive ? LOCTEXT("ActiveMarker", ">") : FText::GetEmpty(), 9, TEXT("Bold"), Palette.AccentColor), ActiveMarkerWidth), 0.f, false);
	AddCell(MakeCell(*MakeText(FormatCueNumber(Cue.Number), 9, TEXT("Bold"), bActive ? Palette.AccentColor : Palette.TextPrimary), NumberWidth), 0.f, false);
	UTextBlock* Label = MakeText(Cue.Label.IsEmpty() ? TriggerLabel(Cue.Timing) : Cue.Label, 8, TEXT("Regular"), Cue.Label.IsEmpty() ? Palette.TextSecondary : Palette.TextPrimary);
	Label->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	AddCell(MakeCell(*Label, TimelineLabelWidth), 6.f, false);

	// The bar: fill slots weighted in seconds, so the row's width is the timeline's scale without any pixel arithmetic.
	const float Scale = FMath::Max(Timeline.LongestSequence, 1.f);
	const float DelayRuns = FMath::Min(Entry.Delay, Entry.Runs);
	const float FadeRuns = Entry.Runs - DelayRuns;
	const FText Starts = Entry.Start <= 0.f
		? LOCTEXT("StartsOnGo", "Starts on its GO")
		: FText::Format(LOCTEXT("StartsAfter", "Starts {0} s after the GO ({1})"), FormatSeconds(Entry.Start),
			Cue.Timing.Trigger == EStageCueTrigger::Follow ? LOCTEXT("ByFollow", "Follow: when the cue before it finishes")
				: FText::Format(LOCTEXT("ByWait", "Wait: {0} s after the cue before it starts"), FormatSeconds(Cue.Timing.WaitTime)));
	FText Tip = FText::Format(LOCTEXT("BarTip", "{0}. Delay {1} s, then up to {2} s of fades (its longest time). Ends {3} s after the GO."),
		Starts, FormatSeconds(Entry.Delay), FormatSeconds(Entry.Fade), FormatSeconds(Entry.GetEnd()));
	if (Entry.bCut && NextCue)
	{
		Tip = FText::Format(LOCTEXT("CutTip", "{0} Cue {1} starts {2} s into it and takes over: its fades stop where they are and carry on with cue {1}'s timing."),
			Tip, FormatCueNumber(NextCue->Number), FormatSeconds(Entry.Runs));
	}

	UBorder* Track = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Track->SetBrush(MakeBox(WithAlpha(Palette.Divider, 0.35f)));
	Track->SetPadding(FMargin(0.f));
	Track->SetToolTipText(Tip);
	UHorizontalBox* Bar = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Track->SetContent(Bar);
	// A part with seconds fills that share of the scale; one without (the instant tick) keeps its own width. No part: empty time.
	const auto AddPart = [this, Bar](UWidget* Part, TOptional<float> Seconds)
	{
		if (UHorizontalBoxSlot* PartSlot = Bar->AddChildToHorizontalBox(Part ? Part : WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass())))
		{
			FSlateChildSize Size(Seconds.IsSet() ? ESlateSizeRule::Fill : ESlateSizeRule::Automatic);
			Size.Value = Seconds.Get(1.f);
			PartSlot->SetSize(Size);
		}
	};
	AddPart(nullptr, Entry.Start);
	AddPart(MakeBarSegment(WithAlpha(Palette.AccentColor, 0.3f), Tip), DelayRuns);
	const FLinearColor FadeColor = Entry.bCut ? Palette.WarningColor : Palette.AccentColor;
	if (FadeRuns > KINDA_SMALL_NUMBER)
	{
		AddPart(MakeBarSegment(FadeColor, Tip), FadeRuns);
	}
	else if (!Entry.bCut)
	{
		// An instant cue (or one with only a delay): a tick where it snaps, so it does not vanish from its own row.
		USizeBox* Tick = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Tick->SetWidthOverride(InstantTickWidth);
		Tick->SetContent(MakeBarSegment(FadeColor, Tip));
		AddPart(Tick, NullOpt);
	}
	AddPart(nullptr, FMath::Max(0.f, Scale - Entry.GetEnd()));

	USizeBox* TrackBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	TrackBox->SetHeightOverride(TimelineBarHeight);
	TrackBox->SetContent(Track);
	AddCell(TrackBox, 6.f, true);

	UTextBlock* Times = MakeText(FText::Format(LOCTEXT("StartEnd", "{0} - {1}{2}"), FormatSeconds(Entry.Start), FormatSeconds(Entry.GetEnd()),
		Entry.bCut ? LOCTEXT("CutMark", " cut") : FText::GetEmpty()), 8, TEXT("Regular"), Entry.bCut ? Palette.WarningColor : Palette.TextSecondary);
	Times->SetJustification(ETextJustify::Right);
	Times->SetToolTipText(Tip);
	AddCell(MakeCell(*Times, TimelineTimesWidth), 6.f, false);
	return Row;
}

UStageCueFadeField* UStageCuePanel::MakeTimeField(float CueNumber, int32 FieldId, float Seconds, const FText& ToolTip)
{
	using namespace StageCraftWidgetStyle;
	const UStageCraftUITheme& Palette = GetTheme();
	UStageCueFadeField* Field = WidgetTree->ConstructWidget<UStageCueFadeField>(UStageCueFadeField::StaticClass());
	Field->SetWidgetStyle(MakeNumericField(Palette));
	Field->SetFont(MakeFont(8));
	Field->SetForegroundColor(Palette.TextPrimary);
	Field->SetMinDesiredWidth(0.f);
	Field->SetMinFractionalDigits(0);
	Field->SetMaxFractionalDigits(2);
	Field->SetDelta(0.1f);
	Field->SetMinValue(0.f);
	Field->SetMaxValue(StageCueRules::MaxFadeTime);
	Field->SetMinSliderValue(0.f);
	Field->SetMaxSliderValue(30.f);
	Field->SetValue(Seconds);
	Field->SetToolTipText(ToolTip);
	Field->Configure(CueNumber, FieldId);
	Field->OnTimeCommitted.BindUObject(this, &ThisClass::HandleTimeCommitted);
	return Field;
}

UWidget* UStageCuePanel::MakeCueDetailRow(const FShowCue& Cue, int32 RowIndex)
{
	using namespace StageCraftWidgetStyle;
	using namespace StageCuePanel;
	const UStageCraftUITheme& Palette = GetTheme();

	UBorder* Row = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Row->SetBrush(MakeBox(Palette.RowBackground));
	Row->SetPadding(FMargin(10.f + ActiveMarkerWidth + NumberWidth, 2.f, 10.f, 4.f));
	UHorizontalBox* Cells = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Row->SetContent(Cells);
	const auto AddCell = [Cells](UWidget* Widget, float LeftGap)
	{
		if (UHorizontalBoxSlot* CellSlot = Cells->AddChildToHorizontalBox(Widget))
		{
			CellSlot->SetPadding(FMargin(LeftGap, 0.f, 0.f, 0.f));
			CellSlot->SetVerticalAlignment(VAlign_Center);
		}
	};
	const auto Sized = [this](UWidget& Content, float Width)
	{
		USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Box->SetWidthOverride(Width);
		Box->SetHeightOverride(FieldHeight);
		Box->SetContent(&Content);
		return Box;
	};

	// A feature without its own time shows the In time; changing it gives the feature its own, setting it back to In removes it.
	const TPair<EStagePaletteKind, FText> Features[] = {
		{ EStagePaletteKind::Intensity, LOCTEXT("FeatureIntensity", "INT") },
		{ EStagePaletteKind::Position, LOCTEXT("FeaturePosition", "POS") },
		{ EStagePaletteKind::Color, LOCTEXT("FeatureColor", "COL") },
		{ EStagePaletteKind::Beam, LOCTEXT("FeatureBeam", "BEAM") },
		{ EStagePaletteKind::Focus, LOCTEXT("FeatureFocus", "FOC") },
	};
	for (const TPair<EStagePaletteKind, FText>& Feature : Features)
	{
		const float* Own = Cue.Timing.FeatureTimes.Find(Feature.Key);
		AddCell(MakeCell(*MakeText(Feature.Value, 6, TEXT("Bold"), Own ? Palette.AccentColor : Palette.TextSecondary), FeatureLabelWidth), 6.f);
		AddCell(Sized(*MakeTimeField(Cue.Number, FieldFeatureBase + static_cast<int32>(Feature.Key), Own ? *Own : Cue.FadeTime,
			LOCTEXT("FeatureTimeTip", "This feature's own fade time. Set it back to the In time to follow In again.")), TimeWidth), 0.f);
	}
	AddCell(MakeCell(*MakeText(LOCTEXT("WaitLabel", "WAIT"), 6, TEXT("Bold"), Palette.TextSecondary), FeatureLabelWidth), 12.f);
	AddCell(Sized(*MakeTimeField(Cue.Number, FieldWait, Cue.Timing.WaitTime,
		LOCTEXT("WaitTip", "Trigger WAIT: seconds after the cue before this one starts.")), TimeWidth), 0.f);
	UStageChoiceButton* Curve = MakeButton(Cue.Timing.Curve == EStageCueCurve::SCurve ? LOCTEXT("CurveS", "S-CURVE") : LOCTEXT("CurveLinear", "LINEAR"),
		LOCTEXT("CurveTip", "How the cue's values move: evenly (LINEAR) or easing in and out (S-CURVE). Click to change."), RowIndex,
		Cue.Timing.Curve == EStageCueCurve::SCurve);
	Curve->OnPicked.BindUObject(this, &ThisClass::HandleCurvePicked);
	AddCell(MakeCell(*Curve, TriggerWidth), 12.f);
	return Row;
}

void UStageCuePanel::NativeConstruct()
{
	Super::NativeConstruct();

	UShowControlSubsystem* Subsystem = UWorld::GetSubsystem<UShowControlSubsystem>(GetWorld());
	ShowControl = Subsystem;
	if (Subsystem)
	{
		Subsystem->OnCueListChanged.AddUniqueDynamic(this, &ThisClass::HandleCueListChanged);
		Subsystem->OnCueStarted.AddUniqueDynamic(this, &ThisClass::HandleCueEvent);
		Subsystem->OnCueFinished.AddUniqueDynamic(this, &ThisClass::HandleCueEvent);
		Subsystem->OnControlSourceChanged.AddUniqueDynamic(this, &ThisClass::HandleControlSourceChanged);
	}
	if (RecordNumberField)
	{
		RecordNumberField->SetValue(GetSuggestedCueNumber());
	}
	Rebuild();
}

void UStageCuePanel::NativeDestruct()
{
	if (UShowControlSubsystem* Subsystem = ShowControl.Get())
	{
		Subsystem->OnCueListChanged.RemoveDynamic(this, &ThisClass::HandleCueListChanged);
		Subsystem->OnCueStarted.RemoveDynamic(this, &ThisClass::HandleCueEvent);
		Subsystem->OnCueFinished.RemoveDynamic(this, &ThisClass::HandleCueEvent);
		Subsystem->OnControlSourceChanged.RemoveDynamic(this, &ThisClass::HandleControlSourceChanged);
	}
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RebuildTimer);
	}
	ShowControl.Reset();
	Super::NativeDestruct();
}

void UStageCuePanel::RequestRebuild()
{
	UWorld* World = GetWorld();
	if (!World || RebuildTimer.IsValid())
	{
		return;
	}
	// Next tick: never inside the callback that caused the change (a row's own commit, a cue starting), and a burst is one rebuild.
	RebuildTimer = World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &ThisClass::Rebuild));
}

void UStageCuePanel::Rebuild()
{
	using namespace StageCuePanel;
	RebuildTimer.Invalidate();
	if (!ListBody)
	{
		return;
	}
	ListBody->ClearChildren();
	RowCueNumbers.Reset();

	const UShowControlSubsystem* Subsystem = ShowControl.Get();
	const TArray<FShowCue> NoCues;
	const TArray<FShowCue>& Cues = Subsystem ? Subsystem->GetCues() : NoCues;
	const float Active = Subsystem ? Subsystem->GetActiveCueNumber() : -1.f;
	const bool bTimeline = CueView == ECueView::Timeline;
	if (bTimeline)
	{
		RebuildTimeline(Cues, Active);
	}
	else
	{
		RebuildList(Cues, Active);
	}
	ColumnTitles->SetVisibility(bTimeline ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	TimelineTitles->SetVisibility(bTimeline && !Cues.IsEmpty() ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	SetSegmentActive(*ListViewButton, !bTimeline);
	SetSegmentActive(*TimelineViewButton, bTimeline);
	for (int32 Mode = 0; Mode < StoreModeButtons.Num(); ++Mode)
	{
		SetSegmentActive(*StoreModeButtons[Mode], static_cast<EStageCueStoreMode>(Mode) == StoreMode);
	}

	const UStageCraftUITheme& Palette = GetTheme();
	const bool bExternal = Subsystem && Subsystem->GetControlSource() == EStageControlSource::External;
	EmptyText->SetVisibility(Cues.IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	const FShowCue* ActiveCue = Subsystem && Active >= 0.f ? Subsystem->FindCue(Active) : nullptr;
	if (bExternal)
	{
		ActiveCueText->SetText(LOCTEXT("ExternalActive", "External DMX is driving the fixtures"));
		ActiveCueText->SetColorAndOpacity(FSlateColor(Palette.WarningColor));
	}
	else
	{
		ActiveCueText->SetText(ActiveCue
			? FText::Format(LOCTEXT("ActiveCue", "Cue {0}{1}{2}"), FormatCueNumber(ActiveCue->Number),
				ActiveCue->Label.IsEmpty() ? FText::GetEmpty() : FText::Format(LOCTEXT("ActiveLabel", "  {0}"), ActiveCue->Label),
				Subsystem->IsFading() ? LOCTEXT("Fading", "  (fading)") : FText::GetEmpty())
			: LOCTEXT("NoActiveCue", "No cue playing"));
		ActiveCueText->SetColorAndOpacity(FSlateColor(Palette.AccentColor));
	}
	SubtitleText->SetText(FText::Format(LOCTEXT("Subtitle", "{0} {0}|plural(one=cue,other=cues)"), Cues.Num()));

	GoButton->SetIsEnabled(!bExternal && !Cues.IsEmpty());
	BackButton->SetIsEnabled(!bExternal && ActiveCue != nullptr);
	SetSegmentActive(*InternalButton, !bExternal);
	SetSegmentActive(*ExternalButton, bExternal);
	RefreshStoreButton();
}

void UStageCuePanel::RebuildList(const TArray<FShowCue>& Cues, float Active)
{
	for (const FShowCue& Cue : Cues)
	{
		const bool bActive = Active >= 0.f && FMath::IsNearlyEqual(Cue.Number, Active, StageCueRules::NumberResolution * 0.5f);
		const int32 RowIndex = RowCueNumbers.Num();
		ListBody->AddChildToVerticalBox(MakeCueRow(Cue, bActive, RowIndex));
		if (ExpandedCues.Contains(Cue.Number))
		{
			ListBody->AddChildToVerticalBox(MakeCueDetailRow(Cue, RowIndex));
		}
		RowCueNumbers.Add(Cue.Number);
	}
	// A deleted cue's detail line does not come back if a new cue later takes its number.
	for (auto It = ExpandedCues.CreateIterator(); It; ++It)
	{
		if (!RowCueNumbers.Contains(*It))
		{
			It.RemoveCurrent();
		}
	}
}

void UStageCuePanel::RebuildTimeline(const TArray<FShowCue>& Cues, float Active)
{
	// Built from the list as it is on each rebuild (cue edits, starts, finishes): the timeline holds no state of its own.
	const FStageCueTimeline Timeline = StageCueTimeline::Build(Cues);
	TimelineScaleText->SetText(FText::Format(LOCTEXT("TimelineScale", "{0} s"), StageCuePanel::FormatSeconds(FMath::Max(Timeline.LongestSequence, 1.f))));
	for (int32 SequenceIndex = 0; SequenceIndex < Timeline.Sequences.Num(); ++SequenceIndex)
	{
		ListBody->AddChildToVerticalBox(MakeSequenceHeader(Cues, Timeline, SequenceIndex));
		const FStageCueTimelineSequence& Sequence = Timeline.Sequences[SequenceIndex];
		for (int32 EntryIndex = Sequence.FirstEntry; EntryIndex < Sequence.FirstEntry + Sequence.NumEntries; ++EntryIndex)
		{
			const int32 CueIndex = Timeline.Entries[EntryIndex].CueIndex;
			const FShowCue& Cue = Cues[CueIndex];
			const bool bActive = Active >= 0.f && FMath::IsNearlyEqual(Cue.Number, Active, StageCueRules::NumberResolution * 0.5f);
			ListBody->AddChildToVerticalBox(MakeTimelineRow(Cue, Timeline, EntryIndex, Cues.IsValidIndex(CueIndex + 1) ? &Cues[CueIndex + 1] : nullptr, bActive));
			RowCueNumbers.Add(Cue.Number);
		}
	}
}

float UStageCuePanel::GetSuggestedCueNumber() const
{
	const UShowControlSubsystem* Subsystem = ShowControl.Get();
	if (!Subsystem || Subsystem->GetCues().IsEmpty())
	{
		return 1.f;
	}
	return FMath::Min(FMath::FloorToFloat(Subsystem->GetCues().Last().Number) + 1.f, FMath::FloorToFloat(StageCueRules::MaxCueNumber));
}

void UStageCuePanel::RefreshStoreButton()
{
	const UShowControlSubsystem* Subsystem = ShowControl.Get();
	const bool bExists = Subsystem && RecordNumberField && Subsystem->FindCue(RecordNumberField->GetValue()) != nullptr;
	const bool bLook = StoreMode == EStageCueStoreMode::Look;
	if (StoreButtonText)
	{
		StoreButtonText->SetText(!bExists ? LOCTEXT("Store", "STORE") : (bLook ? LOCTEXT("ReRecord", "RE-RECORD") : LOCTEXT("Update", "UPDATE")));
	}
	if (StoreButton)
	{
		StoreButton->SetToolTipText(bLook
			? (bExists ? LOCTEXT("ReRecordTip", "Replace this cue with every fixture's current look, as a blocked cue (Ctrl+Z restores it).")
				: LOCTEXT("StoreLookTip", "Record every fixture's current look as this cue, a blocked cue."))
			: (bExists ? LOCTEXT("UpdateTip", "Add what the programmer holds to this cue (Ctrl+Z restores it).")
				: LOCTEXT("StoreTrackTip", "Record what the programmer holds as this cue; earlier cues give the rest.")));
	}
}

void UStageCuePanel::HandleCueListChanged()
{
	RequestRebuild();
}

void UStageCuePanel::HandleCueEvent(float CueNumber)
{
	RequestRebuild();
}

void UStageCuePanel::HandleControlSourceChanged(EStageControlSource NewSource)
{
	RequestRebuild();
}

void UStageCuePanel::HandleRecordNumberChanged(float InValue)
{
	RefreshStoreButton();
}

void UStageCuePanel::HandleTransportPicked(int32 ChoiceIndex)
{
	if (AModularPlayerController* Controller = GetStageController())
	{
		if (ChoiceIndex == StageCuePanel::ChoiceGo)
		{
			Controller->RequestCueGo();
		}
		else
		{
			Controller->RequestCueBack();
		}
	}
}

void UStageCuePanel::HandleViewPicked(int32 ChoiceIndex)
{
	const ECueView Picked = ChoiceIndex == StageCuePanel::ChoiceTimeline ? ECueView::Timeline : ECueView::List;
	if (Picked != CueView)
	{
		CueView = Picked;
		RequestRebuild();
	}
}

void UStageCuePanel::HandleSourcePicked(int32 ChoiceIndex)
{
	if (AModularPlayerController* Controller = GetStageController())
	{
		Controller->RequestSetControlSource(ChoiceIndex == StageCuePanel::ChoiceExternal ? EStageControlSource::External : EStageControlSource::Internal);
	}
}

void UStageCuePanel::HandleStorePicked(int32 ChoiceIndex)
{
	AModularPlayerController* Controller = GetStageController();
	if (!Controller || !RecordNumberField || !RecordFadeField || !RecordLabelField)
	{
		return;
	}
	if (Controller->RequestStoreCue(RecordNumberField->GetValue(), RecordLabelField->GetText(), RecordFadeField->GetValue(), StoreMode))
	{
		// Ready for the next cue, like a console after Record.
		RecordLabelField->SetText(FText::GetEmpty());
		RecordNumberField->SetValue(GetSuggestedCueNumber());
	}
	RefreshStoreButton();
}

void UStageCuePanel::HandleGoToPicked(int32 RowIndex)
{
	AModularPlayerController* Controller = GetStageController();
	if (Controller && RowCueNumbers.IsValidIndex(RowIndex))
	{
		Controller->RequestGoToCue(RowCueNumbers[RowIndex]);
	}
}

void UStageCuePanel::HandleDeletePicked(int32 RowIndex)
{
	AModularPlayerController* Controller = GetStageController();
	if (Controller && RowCueNumbers.IsValidIndex(RowIndex))
	{
		Controller->RequestDeleteCue(RowCueNumbers[RowIndex]);
	}
}

void UStageCuePanel::HandleLabelCommitted(float CueNumber, const FText& Label)
{
	AModularPlayerController* Controller = GetStageController();
	const UShowControlSubsystem* Subsystem = ShowControl.Get();
	const FShowCue* Cue = Subsystem ? Subsystem->FindCue(CueNumber) : nullptr;
	if (Controller && Cue && !Cue->Label.EqualTo(Label))
	{
		Controller->RequestUpdateCue(CueNumber, Label, Cue->FadeTime);
	}
	// Read back on the next tick: a refused or trimmed label shows what the cue really holds.
	RequestRebuild();
}

void UStageCuePanel::HandleTimeCommitted(float CueNumber, int32 FieldId, float Seconds)
{
	using namespace StageCuePanel;
	AModularPlayerController* Controller = GetStageController();
	const UShowControlSubsystem* Subsystem = ShowControl.Get();
	const FShowCue* Cue = Subsystem ? Subsystem->FindCue(CueNumber) : nullptr;
	if (!Controller || !Cue)
	{
		RequestRebuild();
		return;
	}
	if (FieldId == FieldIn)
	{
		if (!FMath::IsNearlyEqual(Cue->FadeTime, Seconds))
		{
			Controller->RequestUpdateCue(CueNumber, Cue->Label, Seconds);
		}
		RequestRebuild();
		return;
	}

	// Out and feature times equal to In mean "follow In": stored as no time of their own, so a later In change carries them along.
	FStageCueTiming Timing = Cue->Timing;
	const bool bSameAsIn = FMath::IsNearlyEqual(Seconds, Cue->FadeTime, 1e-3f);
	if (FieldId == FieldOut)
	{
		Timing.bHasOutTime = !bSameAsIn;
		Timing.OutTime = bSameAsIn ? 0.f : Seconds;
	}
	else if (FieldId == FieldDelay)
	{
		Timing.Delay = Seconds;
	}
	else if (FieldId == FieldWait)
	{
		Timing.WaitTime = Seconds;
	}
	else if (FieldId > FieldFeatureBase && FieldId <= FieldFeatureBase + static_cast<int32>(EStagePaletteKind::Focus))
	{
		const EStagePaletteKind Kind = static_cast<EStagePaletteKind>(FieldId - FieldFeatureBase);
		if (bSameAsIn)
		{
			Timing.FeatureTimes.Remove(Kind);
		}
		else
		{
			Timing.FeatureTimes.Add(Kind, Seconds);
		}
	}
	Controller->RequestUpdateCueTiming(CueNumber, Timing);
	// Read back on the next tick: a refused or clamped time shows what the cue really holds.
	RequestRebuild();
}

void UStageCuePanel::HandleStoreModePicked(int32 ChoiceIndex)
{
	StoreMode = static_cast<EStageCueStoreMode>(FMath::Clamp(ChoiceIndex, 0, static_cast<int32>(EStageCueStoreMode::CueOnly)));
	RequestRebuild();
}

void UStageCuePanel::HandleTriggerPicked(int32 RowIndex)
{
	AModularPlayerController* Controller = GetStageController();
	const UShowControlSubsystem* Subsystem = ShowControl.Get();
	const FShowCue* Cue = Subsystem && RowCueNumbers.IsValidIndex(RowIndex) ? Subsystem->FindCue(RowCueNumbers[RowIndex]) : nullptr;
	if (Controller && Cue)
	{
		FStageCueTiming Timing = Cue->Timing;
		Timing.Trigger = Timing.Trigger == EStageCueTrigger::Go ? EStageCueTrigger::Follow
			: (Timing.Trigger == EStageCueTrigger::Follow ? EStageCueTrigger::Wait : EStageCueTrigger::Go);
		if (Timing.Trigger == EStageCueTrigger::Wait)
		{
			ExpandedCues.Add(Cue->Number); // The wait time is set in the detail line: show it.
		}
		Controller->RequestUpdateCueTiming(Cue->Number, Timing);
	}
	RequestRebuild();
}

void UStageCuePanel::HandleBlockPicked(int32 RowIndex)
{
	AModularPlayerController* Controller = GetStageController();
	const UShowControlSubsystem* Subsystem = ShowControl.Get();
	const FShowCue* Cue = Subsystem && RowCueNumbers.IsValidIndex(RowIndex) ? Subsystem->FindCue(RowCueNumbers[RowIndex]) : nullptr;
	if (Controller && Cue)
	{
		Controller->RequestSetCueBlocked(Cue->Number, !Cue->bBlock);
	}
	RequestRebuild();
}

void UStageCuePanel::HandleCurvePicked(int32 RowIndex)
{
	AModularPlayerController* Controller = GetStageController();
	const UShowControlSubsystem* Subsystem = ShowControl.Get();
	const FShowCue* Cue = Subsystem && RowCueNumbers.IsValidIndex(RowIndex) ? Subsystem->FindCue(RowCueNumbers[RowIndex]) : nullptr;
	if (Controller && Cue)
	{
		FStageCueTiming Timing = Cue->Timing;
		Timing.Curve = Timing.Curve == EStageCueCurve::Linear ? EStageCueCurve::SCurve : EStageCueCurve::Linear;
		Controller->RequestUpdateCueTiming(Cue->Number, Timing);
	}
	RequestRebuild();
}

void UStageCuePanel::HandleDetailPicked(int32 RowIndex)
{
	if (RowCueNumbers.IsValidIndex(RowIndex))
	{
		const float Number = RowCueNumbers[RowIndex];
		if (ExpandedCues.Remove(Number) == 0)
		{
			ExpandedCues.Add(Number);
		}
	}
	RequestRebuild();
}

#undef LOCTEXT_NAMESPACE
