#include "Presentation/DoEGreatPersonChoiceWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

namespace
{
	const EDoEGreatPersonChoice GreatPersonPanelChoices[] = { EDoEGreatPersonChoice::Gold, EDoEGreatPersonChoice::Population,
		EDoEGreatPersonChoice::Pantheon, EDoEGreatPersonChoice::UseNow };
}

FText UDoEGreatPersonChoiceWidget::GetGreatPersonText(const TCHAR* Key)
{
	return DoE::Presentation::FromStringTableFile(TEXT("DoEGreatPersonChoice"), TEXT("Localization/StringTables/GreatPersonChoice.csv"), Key);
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
	const TPair<UButton*, FName> Clicks[] = {
		{ GoldButton, GET_FUNCTION_NAME_CHECKED(UDoEGreatPersonChoiceWidget, HandleGoldClicked) },
		{ PopulationButton, GET_FUNCTION_NAME_CHECKED(UDoEGreatPersonChoiceWidget, HandlePopulationClicked) },
		{ PantheonButton, GET_FUNCTION_NAME_CHECKED(UDoEGreatPersonChoiceWidget, HandlePantheonClicked) },
		{ UseNowButton, GET_FUNCTION_NAME_CHECKED(UDoEGreatPersonChoiceWidget, HandleUseNowClicked) },
		{ ConfirmButton, GET_FUNCTION_NAME_CHECKED(UDoEGreatPersonChoiceWidget, HandleConfirmClicked) } };
	DoE::Presentation::BindClicks(*this, Clicks);
	if (TimeoutText)
	{
		TimeoutText->SetText(GetGreatPersonText(TEXT("TimeoutNotice")));
	}
	RefreshComposer();
}

void UDoEGreatPersonChoiceWidget::BuildDefaultLayout()
{
	// No Widget Blueprint layout: a box in the middle of the screen.
	UVerticalBox* Column = BuildDefaultFrame(true);
	TitleText = AddTextLine(*Column);
	LeftText = AddTextLine(*Column);
	UHorizontalBox* ChoiceRow = AddButtonRow(*Column);
	GoldButton = DoE::Presentation::AddTextButton(*WidgetTree, *ChoiceRow, GetChoiceLabel(EDoEGreatPersonChoice::Gold));
	PopulationButton = DoE::Presentation::AddTextButton(*WidgetTree, *ChoiceRow, GetChoiceLabel(EDoEGreatPersonChoice::Population));
	PantheonButton = DoE::Presentation::AddTextButton(*WidgetTree, *ChoiceRow, GetChoiceLabel(EDoEGreatPersonChoice::Pantheon));
	UseNowButton = DoE::Presentation::AddTextButton(*WidgetTree, *ChoiceRow, GetChoiceLabel(EDoEGreatPersonChoice::UseNow));
	TimeoutText = AddTextLine(*Column);
	ConfirmButton = DoE::Presentation::AddTextButton(*WidgetTree, *AddButtonRow(*Column), UDoEActionComposer::GetComposerText(TEXT("Button.Confirm")));
	ReasonText = AddTextLine(*Column);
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

void UDoEGreatPersonChoiceWidget::RefreshPanel(bool bShown)
{
	const UDoEActionComposer* Composer = ActionComposer;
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
	for (const EDoEGreatPersonChoice Choice : GreatPersonPanelChoices)
	{
		// The chosen one stands out.
		DoE::Presentation::ShowOption(GetChoiceButton(Choice), Composer ? Composer->GetGreatPersonOption(Choice) : FDoEComposerOption::Off(),
			Composer && Composer->GetChosenGreatPersonChoice() == Choice);
	}
	RefreshConfirm(ConfirmButton, ReasonText, bShown);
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
