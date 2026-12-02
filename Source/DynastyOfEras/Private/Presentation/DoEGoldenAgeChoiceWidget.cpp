#include "Presentation/DoEGoldenAgeChoiceWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableRegistry.h"
#include "Presentation/DoEActionComposer.h"
#include "Rules/DoEActions.h"

namespace
{
	/** The Korean String Table of the panel, read from a CSV in Content so it needs no asset. */
	const FName GoldenAgeStringTable(TEXT("DoEGoldenAgeChoice"));

	const EDoEGoldenAgeChoice GoldenAgePanelChoices[] = { EDoEGoldenAgeChoice::Gold, EDoEGoldenAgeChoice::BonusLap };

	UButton* AddGoldenAgeButton(UWidgetTree& Tree, UHorizontalBox& Box, const FText& Label)
	{
		UButton* Button = Tree.ConstructWidget<UButton>(UButton::StaticClass());
		UTextBlock* Text = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Text->SetText(Label);
		Button->AddChild(Text);
		Box.AddChildToHorizontalBox(Button)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		return Button;
	}
}

FText UDoEGoldenAgeChoiceWidget::GetGoldenAgeText(const TCHAR* Key)
{
	if (!FStringTableRegistry::Get().FindStringTable(GoldenAgeStringTable).IsValid())
	{
		LOCTABLE_FROMFILE_GAME("DoEGoldenAgeChoice", "DoEGoldenAgeChoice", "Localization/StringTables/GoldenAgeChoice.csv");
	}
	return FText::FromStringTable(GoldenAgeStringTable, Key);
}

FText UDoEGoldenAgeChoiceWidget::GetChoiceLabel(EDoEGoldenAgeChoice Choice)
{
	switch (Choice)
	{
	case EDoEGoldenAgeChoice::Gold:
	{
		FFormatNamedArguments Arguments;
		Arguments.Add(TEXT("Gold"), DoE::Rules::GoldenAgeGold);
		return FText::Format(GetGoldenAgeText(TEXT("Choice.Gold")), Arguments);
	}
	case EDoEGoldenAgeChoice::BonusLap:
		return GetGoldenAgeText(TEXT("Choice.BonusLap"));
	default:
		return FText::GetEmpty();
	}
}

void UDoEGoldenAgeChoiceWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!TitleText && !GoldButton && WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	BindButtons();
	if (TitleText)
	{
		TitleText->SetText(GetGoldenAgeText(TEXT("Title")));
	}
	if (TimeoutText)
	{
		TimeoutText->SetText(GetGoldenAgeText(TEXT("TimeoutNotice")));
	}
	RefreshComposer();
}

void UDoEGoldenAgeChoiceWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (ActionComposer)
	{
		// On a client the Player and the game can arrive after the panel; the composer fires OnChanged once it binds.
		ActionComposer->TryBind();
	}
}

void UDoEGoldenAgeChoiceWidget::BuildDefaultLayout()
{
	// No Widget Blueprint layout: a box in the middle of the screen.
	UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;
	UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Frame->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.7f));
	Frame->SetPadding(FMargin(16.f));
	UVerticalBoxSlot* FrameSlot = Root->AddChildToVerticalBox(Frame);
	FrameSlot->SetHorizontalAlignment(HAlign_Center);
	FrameSlot->SetVerticalAlignment(VAlign_Center);
	FrameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Frame->SetContent(Column);
	const FMargin RowPadding(0.f, 0.f, 0.f, 8.f);
	TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Column->AddChildToVerticalBox(TitleText)->SetPadding(RowPadding);

	UHorizontalBox* ChoiceRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Column->AddChildToVerticalBox(ChoiceRow)->SetPadding(RowPadding);
	GoldButton = AddGoldenAgeButton(*WidgetTree, *ChoiceRow, GetChoiceLabel(EDoEGoldenAgeChoice::Gold));
	BonusLapButton = AddGoldenAgeButton(*WidgetTree, *ChoiceRow, GetChoiceLabel(EDoEGoldenAgeChoice::BonusLap));

	TimeoutText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Column->AddChildToVerticalBox(TimeoutText)->SetPadding(RowPadding);

	UHorizontalBox* ConfirmRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Column->AddChildToVerticalBox(ConfirmRow)->SetPadding(RowPadding);
	ConfirmButton = AddGoldenAgeButton(*WidgetTree, *ConfirmRow, UDoEActionComposer::GetComposerText(TEXT("Button.Confirm")));

	ReasonText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Column->AddChildToVerticalBox(ReasonText);
}

void UDoEGoldenAgeChoiceWidget::BindButtons()
{
	const TPair<UButton*, FName> Bindings[] = {
		{ GoldButton, GET_FUNCTION_NAME_CHECKED(UDoEGoldenAgeChoiceWidget, HandleGoldClicked) },
		{ BonusLapButton, GET_FUNCTION_NAME_CHECKED(UDoEGoldenAgeChoiceWidget, HandleBonusLapClicked) },
		{ ConfirmButton, GET_FUNCTION_NAME_CHECKED(UDoEGoldenAgeChoiceWidget, HandleConfirmClicked) } };
	for (const TPair<UButton*, FName>& Binding : Bindings)
	{
		if (Binding.Key)
		{
			FScriptDelegate Delegate;
			Delegate.BindUFunction(this, Binding.Value);
			Binding.Key->OnClicked.AddUnique(Delegate);
		}
	}
}

void UDoEGoldenAgeChoiceWidget::SetActionComposer(UDoEActionComposer* Composer)
{
	if (ActionComposer)
	{
		ActionComposer->OnChanged.RemoveDynamic(this, &UDoEGoldenAgeChoiceWidget::RefreshComposer);
	}
	ActionComposer = Composer;
	if (ActionComposer)
	{
		ActionComposer->OnChanged.AddUniqueDynamic(this, &UDoEGoldenAgeChoiceWidget::RefreshComposer);
	}
	RefreshComposer();
}

UButton* UDoEGoldenAgeChoiceWidget::GetChoiceButton(EDoEGoldenAgeChoice Choice) const
{
	switch (Choice)
	{
	case EDoEGoldenAgeChoice::Gold: return GoldButton;
	case EDoEGoldenAgeChoice::BonusLap: return BonusLapButton;
	default: return nullptr;
	}
}

void UDoEGoldenAgeChoiceWidget::RefreshComposer()
{
	const UDoEActionComposer* Composer = ActionComposer;
	const bool bShown = Composer && Composer->GetTask() == EDoEComposerTask::GoldenAge;
	SetVisibility(bShown ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

	const FDoEComposerOption Off = FDoEComposerOption::Off();
	for (const EDoEGoldenAgeChoice Choice : GoldenAgePanelChoices)
	{
		if (UButton* Button = GetChoiceButton(Choice))
		{
			const FDoEComposerOption Option = Composer ? Composer->GetGoldenAgeOption(Choice) : Off;
			Button->SetIsEnabled(Option.bEnabled && !Composer->IsAwaitingResult());
			Button->SetToolTipText(UDoEActionComposer::GetOptionReasonText(Option));
			// The chosen one stands out.
			const bool bChosen = Composer && Composer->GetChosenGoldenAgeChoice() == Choice;
			Button->SetBackgroundColor(bChosen ? FLinearColor(1.f, 0.8f, 0.3f) : FLinearColor::White);
		}
	}
	const FDoEComposerOption Confirm = Composer ? Composer->GetConfirmOption() : Off;
	if (ConfirmButton)
	{
		ConfirmButton->SetIsEnabled(Confirm.bEnabled);
		ConfirmButton->SetToolTipText(UDoEActionComposer::GetOptionReasonText(Confirm));
	}
	if (ReasonText)
	{
		FText Reason;
		if (bShown && Composer->GetLastRejection() != EDoEActionRejection::None)
		{
			Reason = Composer->GetLastRejectionText();
		}
		else if (bShown)
		{
			Reason = UDoEActionComposer::GetOptionReasonText(Confirm);
		}
		ReasonText->SetText(Reason);
	}
}

bool UDoEGoldenAgeChoiceWidget::IsChoiceShown() const
{
	// Read from the property, not the Slate widget, which does not exist until the panel is drawn.
	const ESlateVisibility Shown = GetVisibility();
	return Shown != ESlateVisibility::Collapsed && Shown != ESlateVisibility::Hidden;
}

FText UDoEGoldenAgeChoiceWidget::GetShownTitle() const
{
	return TitleText ? TitleText->GetText() : FText::GetEmpty();
}

FText UDoEGoldenAgeChoiceWidget::GetShownTimeoutNotice() const
{
	return TimeoutText ? TimeoutText->GetText() : FText::GetEmpty();
}

bool UDoEGoldenAgeChoiceWidget::IsChoiceEnabled(EDoEGoldenAgeChoice Choice) const
{
	const UButton* Button = GetChoiceButton(Choice);
	return Button && Button->GetIsEnabled();
}

FText UDoEGoldenAgeChoiceWidget::GetShownReason() const
{
	return ReasonText ? ReasonText->GetText() : FText::GetEmpty();
}

void UDoEGoldenAgeChoiceWidget::HandleGoldClicked()
{
	if (ActionComposer)
	{
		ActionComposer->ChooseGoldenAge(EDoEGoldenAgeChoice::Gold);
	}
}

void UDoEGoldenAgeChoiceWidget::HandleBonusLapClicked()
{
	if (ActionComposer)
	{
		ActionComposer->ChooseGoldenAge(EDoEGoldenAgeChoice::BonusLap);
	}
}

void UDoEGoldenAgeChoiceWidget::HandleConfirmClicked()
{
	if (ActionComposer)
	{
		ActionComposer->Confirm();
	}
}
