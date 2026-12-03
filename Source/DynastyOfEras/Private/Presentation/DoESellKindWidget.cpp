#include "Presentation/DoESellKindWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Presentation/DoEHudWidget.h"
#include "Presentation/DoEWareKeepWidget.h"

void UDoESellKindWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!TitleText && !ChoiceBox && WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	const TPair<UButton*, FName> Clicks[] = { { ConfirmButton, GET_FUNCTION_NAME_CHECKED(UDoESellKindWidget, HandleConfirmClicked) } };
	DoE::Presentation::BindClicks(*this, Clicks);
	if (TitleText)
	{
		TitleText->SetText(UDoEActionComposer::GetComposerText(TEXT("SellKind.Title")));
	}
	RefreshComposer();
}

void UDoESellKindWidget::BuildDefaultLayout()
{
	// No Widget Blueprint layout: a box near the top of the screen, as the Ware keep panel's.
	UVerticalBox* Column = BuildDefaultFrame(false, 80.f);
	TitleText = AddTextLine(*Column);
	ChoiceBox = AddButtonRow(*Column);
	ConfirmButton = DoE::Presentation::AddTextButton(*WidgetTree, *AddButtonRow(*Column), UDoEActionComposer::GetComposerText(TEXT("Button.Confirm")));
	ReasonText = AddTextLine(*Column);
}

bool UDoESellKindWidget::ShouldShowPanel() const
{
	return ActionComposer && ActionComposer->GetTask() != EDoEComposerTask::None && ActionComposer->NeedsSoldWareKind();
}

void UDoESellKindWidget::RefreshPanel(bool bShown)
{
	RefreshChoices(bShown ? ActionComposer->GetSoldWareKindChoices() : TArray<FDoESellKindChoice>());
	RefreshConfirm(ConfirmButton, ReasonText, bShown);
}

void UDoESellKindWidget::RefreshChoices(const TArray<FDoESellKindChoice>& Choices)
{
	bool bSameTypes = ChoiceButtons.Num() == Choices.Num();
	for (int32 Index = 0; bSameTypes && Index < Choices.Num(); ++Index)
	{
		bSameTypes = ChoiceButtons[Index]->GetWareType() == Choices[Index].WareType;
	}
	// A button is remade only when the list changes, never under the click that only chose it.
	if (!bSameTypes && WidgetTree)
	{
		if (ChoiceBox)
		{
			ChoiceBox->ClearChildren();
		}
		ChoiceButtons.Reset();
		for (const FDoESellKindChoice& Choice : Choices)
		{
			UDoEWareKeepButton* Button = WidgetTree->ConstructWidget<UDoEWareKeepButton>(UDoEWareKeepButton::StaticClass());
			Button->SetWareType(Choice.WareType);
			Button->OnWareTypeClicked.BindUObject(this, &UDoESellKindWidget::HandleWareTypeClicked);
			Button->AddChild(WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass()));
			if (ChoiceBox)
			{
				ChoiceBox->AddChildToHorizontalBox(Button)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
			}
			ChoiceButtons.Add(Button);
		}
	}
	for (int32 Index = 0; Index < Choices.Num(); ++Index)
	{
		const FDoESellKindChoice& Choice = Choices[Index];
		FFormatNamedArguments Arguments;
		Arguments.Add(TEXT("Ware"), UDoEHudWidget::FormatWare(this, Choice.WareType, Choice.Number, Choice.Count));
		Arguments.Add(TEXT("VictoryPoints"), Choice.VictoryPoints);
		Arguments.Add(TEXT("Gold"), Choice.Gold);
		UDoEWareKeepButton* Button = ChoiceButtons[Index];
		if (UTextBlock* Label = Cast<UTextBlock>(Button->GetChildAt(0)))
		{
			Label->SetText(FText::Format(UDoEActionComposer::GetComposerText(TEXT("SellKind.Choice")), Arguments));
		}
		DoE::Presentation::ShowOption(Button, FDoEComposerOption::On(), Choice.bChosen);
	}
}

void UDoESellKindWidget::HandleWareTypeClicked(FName WareType)
{
	if (ActionComposer)
	{
		ActionComposer->ChooseSoldWareKind(WareType);
	}
}

FText UDoESellKindWidget::GetShownTitle() const
{
	return TitleText ? TitleText->GetText() : FText::GetEmpty();
}

FText UDoESellKindWidget::GetShownChoiceLabel(int32 Index) const
{
	const UTextBlock* Label = ChoiceButtons.IsValidIndex(Index) ? Cast<UTextBlock>(ChoiceButtons[Index]->GetChildAt(0)) : nullptr;
	return Label ? Label->GetText() : FText::GetEmpty();
}

bool UDoESellKindWidget::IsChoiceShownChosen(int32 Index) const
{
	// ShowOption tints a chosen button.
	return ChoiceButtons.IsValidIndex(Index) && ChoiceButtons[Index]->GetBackgroundColor() != FLinearColor::White;
}

void UDoESellKindWidget::ClickChoice(int32 Index)
{
	if (ChoiceButtons.IsValidIndex(Index))
	{
		ChoiceButtons[Index]->OnClicked.Broadcast();
	}
}

FText UDoESellKindWidget::GetShownReason() const
{
	return ReasonText ? ReasonText->GetText() : FText::GetEmpty();
}

bool UDoESellKindWidget::IsConfirmEnabled() const
{
	return ConfirmButton && ConfirmButton->GetIsEnabled();
}
