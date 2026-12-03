#include "Presentation/DoEWareKeepWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Presentation/DoEBoardLooks.h"

void UDoEWareKeepButton::SetWareType(FName InWareType)
{
	WareType = InWareType;
	OnClicked.AddUniqueDynamic(this, &UDoEWareKeepButton::HandleClicked);
}

void UDoEWareKeepButton::HandleClicked()
{
	OnWareTypeClicked.ExecuteIfBound(WareType);
}

void UDoEWareKeepWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!TitleText && !ChoiceBox && WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	const TPair<UButton*, FName> Clicks[] = { { ConfirmButton, GET_FUNCTION_NAME_CHECKED(UDoEWareKeepWidget, HandleConfirmClicked) } };
	DoE::Presentation::BindClicks(*this, Clicks);
	if (TitleText)
	{
		TitleText->SetText(UDoEActionComposer::GetComposerText(TEXT("WareKeep.Title")));
	}
	RefreshComposer();
}

void UDoEWareKeepWidget::BuildDefaultLayout()
{
	// No Widget Blueprint layout: a box near the top of the screen, clear of the board's Storehouse.
	UVerticalBox* Column = BuildDefaultFrame(false, 80.f);
	TitleText = AddTextLine(*Column);
	ChoiceBox = AddButtonRow(*Column);
	DroppedText = AddTextLine(*Column);
	ConfirmButton = DoE::Presentation::AddTextButton(*WidgetTree, *AddButtonRow(*Column), UDoEActionComposer::GetComposerText(TEXT("Button.Confirm")));
	ReasonText = AddTextLine(*Column);
}

bool UDoEWareKeepWidget::ShouldShowPanel() const
{
	return ActionComposer && ActionComposer->GetTask() != EDoEComposerTask::None && ActionComposer->NeedsKeptWareTypes();
}

void UDoEWareKeepWidget::RefreshPanel(bool bShown)
{
	const TArray<FDoEWareKeepChoice> Choices = bShown ? ActionComposer->GetWareKeepChoices() : TArray<FDoEWareKeepChoice>();
	RefreshChoices(Choices);

	if (DroppedText)
	{
		const TArray<FDoEStockpileSlot> Dropped = bShown ? ActionComposer->GetDroppedWares() : TArray<FDoEStockpileSlot>();
		TArray<FText> Parts;
		for (const FDoEStockpileSlot& Ware : Dropped)
		{
			FFormatNamedArguments Arguments;
			Arguments.Add(TEXT("Ware"), DoE::Presentation::GetWareDisplayName(this, Ware.WareType));
			Arguments.Add(TEXT("Number"), Ware.Number);
			Arguments.Add(TEXT("Count"), Ware.Count);
			Parts.Add(FText::Format(UDoEActionComposer::GetComposerText(TEXT("WareKeep.DroppedWare")), Arguments));
		}
		FText Line;
		if (!Parts.IsEmpty())
		{
			FFormatNamedArguments Arguments;
			Arguments.Add(TEXT("Wares"), FText::Join(FText::FromString(TEXT(", ")), Parts));
			Line = FText::Format(UDoEActionComposer::GetComposerText(TEXT("WareKeep.Dropped")), Arguments);
		}
		DroppedText->SetText(Line);
	}
	RefreshConfirm(ConfirmButton, ReasonText, bShown);
}

void UDoEWareKeepWidget::RefreshChoices(const TArray<FDoEWareKeepChoice>& Choices)
{
	bool bSameTypes = ChoiceButtons.Num() == Choices.Num();
	for (int32 Index = 0; bSameTypes && Index < Choices.Num(); ++Index)
	{
		bSameTypes = ChoiceButtons[Index]->GetWareType() == Choices[Index].WareType;
	}
	// A button is remade only when the list changes, never under the click that only toggled it.
	if (!bSameTypes && WidgetTree)
	{
		if (ChoiceBox)
		{
			ChoiceBox->ClearChildren();
		}
		ChoiceButtons.Reset();
		for (const FDoEWareKeepChoice& Choice : Choices)
		{
			UDoEWareKeepButton* Button = WidgetTree->ConstructWidget<UDoEWareKeepButton>(UDoEWareKeepButton::StaticClass());
			Button->SetWareType(Choice.WareType);
			Button->OnWareTypeClicked.BindUObject(this, &UDoEWareKeepWidget::HandleWareTypeClicked);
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
		const FDoEWareKeepChoice& Choice = Choices[Index];
		FFormatNamedArguments Arguments;
		Arguments.Add(TEXT("Ware"), DoE::Presentation::GetWareDisplayName(this, Choice.WareType));
		Arguments.Add(TEXT("Number"), Choice.Number);
		Arguments.Add(TEXT("Held"), Choice.HeldCount);
		Arguments.Add(TEXT("Incoming"), Choice.IncomingCount);
		const TCHAR* Key = Choice.HeldCount > 0 && Choice.IncomingCount > 0 ? TEXT("WareKeep.Choice.Both")
			: Choice.HeldCount > 0 ? TEXT("WareKeep.Choice.Held") : TEXT("WareKeep.Choice.Incoming");
		UDoEWareKeepButton* Button = ChoiceButtons[Index];
		if (UTextBlock* Label = Cast<UTextBlock>(Button->GetChildAt(0)))
		{
			Label->SetText(FText::Format(UDoEActionComposer::GetComposerText(Key), Arguments));
		}
		DoE::Presentation::ShowOption(Button, FDoEComposerOption::On(), Choice.bKept);
	}
}

void UDoEWareKeepWidget::HandleWareTypeClicked(FName WareType)
{
	if (ActionComposer)
	{
		ActionComposer->ToggleKeptWareType(WareType);
	}
}

FText UDoEWareKeepWidget::GetShownTitle() const
{
	return TitleText ? TitleText->GetText() : FText::GetEmpty();
}

FText UDoEWareKeepWidget::GetShownChoiceLabel(int32 Index) const
{
	const UTextBlock* Label = ChoiceButtons.IsValidIndex(Index) ? Cast<UTextBlock>(ChoiceButtons[Index]->GetChildAt(0)) : nullptr;
	return Label ? Label->GetText() : FText::GetEmpty();
}

bool UDoEWareKeepWidget::IsChoiceShownKept(int32 Index) const
{
	// ShowOption tints a chosen button.
	return ChoiceButtons.IsValidIndex(Index) && ChoiceButtons[Index]->GetBackgroundColor() != FLinearColor::White;
}

void UDoEWareKeepWidget::ClickChoice(int32 Index)
{
	if (ChoiceButtons.IsValidIndex(Index))
	{
		ChoiceButtons[Index]->OnClicked.Broadcast();
	}
}

FText UDoEWareKeepWidget::GetShownDropped() const
{
	return DroppedText ? DroppedText->GetText() : FText::GetEmpty();
}

FText UDoEWareKeepWidget::GetShownReason() const
{
	return ReasonText ? ReasonText->GetText() : FText::GetEmpty();
}

bool UDoEWareKeepWidget::IsConfirmEnabled() const
{
	return ConfirmButton && ConfirmButton->GetIsEnabled();
}
