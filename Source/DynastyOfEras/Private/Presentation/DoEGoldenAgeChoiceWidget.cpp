#include "Presentation/DoEGoldenAgeChoiceWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Rules/DoEActions.h"

namespace
{
	const EDoEGoldenAgeChoice GoldenAgePanelChoices[] = { EDoEGoldenAgeChoice::Gold, EDoEGoldenAgeChoice::BonusLap };
}

FText UDoEGoldenAgeChoiceWidget::GetGoldenAgeText(const TCHAR* Key)
{
	return DoE::Presentation::FromStringTableFile(TEXT("DoEGoldenAgeChoice"), TEXT("Localization/StringTables/GoldenAgeChoice.csv"), Key);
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
	const TPair<UButton*, FName> Clicks[] = {
		{ GoldButton, GET_FUNCTION_NAME_CHECKED(UDoEGoldenAgeChoiceWidget, HandleGoldClicked) },
		{ BonusLapButton, GET_FUNCTION_NAME_CHECKED(UDoEGoldenAgeChoiceWidget, HandleBonusLapClicked) },
		{ ConfirmButton, GET_FUNCTION_NAME_CHECKED(UDoEGoldenAgeChoiceWidget, HandleConfirmClicked) } };
	DoE::Presentation::BindClicks(*this, Clicks);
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

void UDoEGoldenAgeChoiceWidget::BuildDefaultLayout()
{
	// No Widget Blueprint layout: a box in the middle of the screen.
	UVerticalBox* Column = BuildDefaultFrame(true);
	TitleText = AddTextLine(*Column);
	UHorizontalBox* ChoiceRow = AddButtonRow(*Column);
	GoldButton = DoE::Presentation::AddTextButton(*WidgetTree, *ChoiceRow, GetChoiceLabel(EDoEGoldenAgeChoice::Gold));
	BonusLapButton = DoE::Presentation::AddTextButton(*WidgetTree, *ChoiceRow, GetChoiceLabel(EDoEGoldenAgeChoice::BonusLap));
	TimeoutText = AddTextLine(*Column);
	ConfirmButton = DoE::Presentation::AddTextButton(*WidgetTree, *AddButtonRow(*Column), UDoEActionComposer::GetComposerText(TEXT("Button.Confirm")));
	ReasonText = AddTextLine(*Column);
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

void UDoEGoldenAgeChoiceWidget::RefreshPanel(bool bShown)
{
	const UDoEActionComposer* Composer = ActionComposer;
	for (const EDoEGoldenAgeChoice Choice : GoldenAgePanelChoices)
	{
		// The chosen one stands out.
		DoE::Presentation::ShowOption(GetChoiceButton(Choice), Composer ? Composer->GetGoldenAgeOption(Choice) : FDoEComposerOption::Off(),
			Composer && Composer->GetChosenGoldenAgeChoice() == Choice);
	}
	RefreshConfirm(ConfirmButton, ReasonText, bShown);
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

void UDoEGoldenAgeChoiceWidget::HandleChoiceClicked(EDoEGoldenAgeChoice Choice)
{
	if (ActionComposer)
	{
		ActionComposer->ChooseGoldenAge(Choice);
	}
}

void UDoEGoldenAgeChoiceWidget::HandleGoldClicked()
{
	HandleChoiceClicked(EDoEGoldenAgeChoice::Gold);
}

void UDoEGoldenAgeChoiceWidget::HandleBonusLapClicked()
{
	HandleChoiceClicked(EDoEGoldenAgeChoice::BonusLap);
}
