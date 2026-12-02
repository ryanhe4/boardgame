#include "Presentation/DoEGreatPersonChoiceWidget.h"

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

namespace
{
	/** The Korean String Table of the panel, read from a CSV in Content so it needs no asset. */
	const FName GreatPersonStringTable(TEXT("DoEGreatPersonChoice"));

	const EDoEGreatPersonChoice GreatPersonPanelChoices[] = { EDoEGreatPersonChoice::Gold, EDoEGreatPersonChoice::Population,
		EDoEGreatPersonChoice::Pantheon, EDoEGreatPersonChoice::UseNow };

	UButton* AddGreatPersonButton(UWidgetTree& Tree, UHorizontalBox& Box, const FText& Label)
	{
		UButton* Button = Tree.ConstructWidget<UButton>(UButton::StaticClass());
		UTextBlock* Text = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Text->SetText(Label);
		Button->AddChild(Text);
		Box.AddChildToHorizontalBox(Button)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		return Button;
	}
}

FText UDoEGreatPersonChoiceWidget::GetGreatPersonText(const TCHAR* Key)
{
	if (!FStringTableRegistry::Get().FindStringTable(GreatPersonStringTable).IsValid())
	{
		LOCTABLE_FROMFILE_GAME("DoEGreatPersonChoice", "DoEGreatPersonChoice", "Localization/StringTables/GreatPersonChoice.csv");
	}
	return FText::FromStringTable(GreatPersonStringTable, Key);
}

FText UDoEGreatPersonChoiceWidget::GetChoiceLabel(EDoEGreatPersonChoice Choice)
{
	if (Choice == EDoEGreatPersonChoice::None)
	{
		return FText::GetEmpty();
	}
	const FString Name = StaticEnum<EDoEGreatPersonChoice>()->GetNameStringByValue(static_cast<int64>(Choice));
	return GetGreatPersonText(*FString::Printf(TEXT("Choice.%s"), *Name));
}

void UDoEGreatPersonChoiceWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!TitleText && !GoldButton && WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	BindButtons();
	if (TimeoutText)
	{
		TimeoutText->SetText(GetGreatPersonText(TEXT("TimeoutNotice")));
	}
	RefreshComposer();
}

void UDoEGreatPersonChoiceWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (ActionComposer)
	{
		// On a client the Player and the game can arrive after the panel; the composer fires OnChanged once it binds.
		ActionComposer->TryBind();
	}
}

void UDoEGreatPersonChoiceWidget::BuildDefaultLayout()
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
	LeftText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Column->AddChildToVerticalBox(LeftText)->SetPadding(RowPadding);

	UHorizontalBox* ChoiceRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Column->AddChildToVerticalBox(ChoiceRow)->SetPadding(RowPadding);
	GoldButton = AddGreatPersonButton(*WidgetTree, *ChoiceRow, GetChoiceLabel(EDoEGreatPersonChoice::Gold));
	PopulationButton = AddGreatPersonButton(*WidgetTree, *ChoiceRow, GetChoiceLabel(EDoEGreatPersonChoice::Population));
	PantheonButton = AddGreatPersonButton(*WidgetTree, *ChoiceRow, GetChoiceLabel(EDoEGreatPersonChoice::Pantheon));
	UseNowButton = AddGreatPersonButton(*WidgetTree, *ChoiceRow, GetChoiceLabel(EDoEGreatPersonChoice::UseNow));

	TimeoutText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Column->AddChildToVerticalBox(TimeoutText)->SetPadding(RowPadding);

	UHorizontalBox* ConfirmRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Column->AddChildToVerticalBox(ConfirmRow)->SetPadding(RowPadding);
	ConfirmButton = AddGreatPersonButton(*WidgetTree, *ConfirmRow, UDoEActionComposer::GetComposerText(TEXT("Button.Confirm")));

	ReasonText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Column->AddChildToVerticalBox(ReasonText);
}

void UDoEGreatPersonChoiceWidget::BindButtons()
{
	const TPair<UButton*, FName> Bindings[] = {
		{ GoldButton, GET_FUNCTION_NAME_CHECKED(UDoEGreatPersonChoiceWidget, HandleGoldClicked) },
		{ PopulationButton, GET_FUNCTION_NAME_CHECKED(UDoEGreatPersonChoiceWidget, HandlePopulationClicked) },
		{ PantheonButton, GET_FUNCTION_NAME_CHECKED(UDoEGreatPersonChoiceWidget, HandlePantheonClicked) },
		{ UseNowButton, GET_FUNCTION_NAME_CHECKED(UDoEGreatPersonChoiceWidget, HandleUseNowClicked) },
		{ ConfirmButton, GET_FUNCTION_NAME_CHECKED(UDoEGreatPersonChoiceWidget, HandleConfirmClicked) } };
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

void UDoEGreatPersonChoiceWidget::SetActionComposer(UDoEActionComposer* Composer)
{
	if (ActionComposer)
	{
		ActionComposer->OnChanged.RemoveDynamic(this, &UDoEGreatPersonChoiceWidget::RefreshComposer);
	}
	ActionComposer = Composer;
	if (ActionComposer)
	{
		ActionComposer->OnChanged.AddUniqueDynamic(this, &UDoEGreatPersonChoiceWidget::RefreshComposer);
	}
	RefreshComposer();
}

UButton* UDoEGreatPersonChoiceWidget::GetChoiceButton(EDoEGreatPersonChoice Choice) const
{
	switch (Choice)
	{
	case EDoEGreatPersonChoice::Gold: return GoldButton;
	case EDoEGreatPersonChoice::Population: return PopulationButton;
	case EDoEGreatPersonChoice::Pantheon: return PantheonButton;
	case EDoEGreatPersonChoice::UseNow: return UseNowButton;
	default: return nullptr;
	}
}

void UDoEGreatPersonChoiceWidget::RefreshComposer()
{
	const UDoEActionComposer* Composer = ActionComposer;
	const bool bShown = Composer && Composer->GetTask() == EDoEComposerTask::GreatPerson;
	SetVisibility(bShown ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

	if (TitleText)
	{
		FFormatNamedArguments Arguments;
		Arguments.Add(TEXT("Name"), bShown ? Composer->GetGreatPersonName() : FText::GetEmpty());
		TitleText->SetText(bShown ? FText::Format(GetGreatPersonText(TEXT("Title")), Arguments) : FText::GetEmpty());
	}
	if (LeftText)
	{
		FFormatNamedArguments Arguments;
		Arguments.Add(TEXT("Count"), bShown ? Composer->GetGreatPeopleLeftToChoose() : 0);
		LeftText->SetText(bShown ? FText::Format(GetGreatPersonText(TEXT("Left")), Arguments) : FText::GetEmpty());
	}
	const FDoEComposerOption Off = FDoEComposerOption::Off();
	for (const EDoEGreatPersonChoice Choice : GreatPersonPanelChoices)
	{
		if (UButton* Button = GetChoiceButton(Choice))
		{
			const FDoEComposerOption Option = Composer ? Composer->GetGreatPersonOption(Choice) : Off;
			Button->SetIsEnabled(Option.bEnabled);
			Button->SetToolTipText(UDoEActionComposer::GetOptionReasonText(Option));
			// The chosen one stands out.
			const bool bChosen = Composer && Composer->GetChosenGreatPersonChoice() == Choice;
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

bool UDoEGreatPersonChoiceWidget::IsChoiceShown() const
{
	// Read from the property, not the Slate widget, which does not exist until the panel is drawn.
	const ESlateVisibility Shown = GetVisibility();
	return Shown != ESlateVisibility::Collapsed && Shown != ESlateVisibility::Hidden;
}

FText UDoEGreatPersonChoiceWidget::GetShownTitle() const
{
	return TitleText ? TitleText->GetText() : FText::GetEmpty();
}

FText UDoEGreatPersonChoiceWidget::GetShownTimeoutNotice() const
{
	return TimeoutText ? TimeoutText->GetText() : FText::GetEmpty();
}

bool UDoEGreatPersonChoiceWidget::IsChoiceEnabled(EDoEGreatPersonChoice Choice) const
{
	const UButton* Button = GetChoiceButton(Choice);
	return Button && Button->GetIsEnabled();
}

FText UDoEGreatPersonChoiceWidget::GetShownChoiceReason(EDoEGreatPersonChoice Choice) const
{
	const UButton* Button = GetChoiceButton(Choice);
	return Button ? Button->GetToolTipText() : FText::GetEmpty();
}

FText UDoEGreatPersonChoiceWidget::GetShownReason() const
{
	return ReasonText ? ReasonText->GetText() : FText::GetEmpty();
}

void UDoEGreatPersonChoiceWidget::HandleChoiceClicked(EDoEGreatPersonChoice Choice)
{
	if (ActionComposer)
	{
		ActionComposer->ChooseGreatPerson(Choice);
	}
}

void UDoEGreatPersonChoiceWidget::HandleGoldClicked()
{
	HandleChoiceClicked(EDoEGreatPersonChoice::Gold);
}

void UDoEGreatPersonChoiceWidget::HandlePopulationClicked()
{
	HandleChoiceClicked(EDoEGreatPersonChoice::Population);
}

void UDoEGreatPersonChoiceWidget::HandlePantheonClicked()
{
	HandleChoiceClicked(EDoEGreatPersonChoice::Pantheon);
}

void UDoEGreatPersonChoiceWidget::HandleUseNowClicked()
{
	HandleChoiceClicked(EDoEGreatPersonChoice::UseNow);
}

void UDoEGreatPersonChoiceWidget::HandleConfirmClicked()
{
	if (ActionComposer)
	{
		ActionComposer->Confirm();
	}
}
