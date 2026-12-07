#include "Presentation/DoELimitedActionWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

FText UDoELimitedActionWidget::GetLimitedActionText(const TCHAR* Key)
{
	return DoE::Presentation::FromStringTableFile(TEXT("DoELimitedAction"), TEXT("Localization/StringTables/LimitedAction.csv"), Key);
}

void UDoELimitedActionWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!PendingText && !TakeButton && WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	const TPair<UButton*, FName> Clicks[] = {
		{ TakeButton, GET_FUNCTION_NAME_CHECKED(UDoELimitedActionWidget, ClickTake) },
		{ DeclineButton, GET_FUNCTION_NAME_CHECKED(UDoELimitedActionWidget, ClickDecline) },
		{ TileValue1Button, GET_FUNCTION_NAME_CHECKED(UDoELimitedActionWidget, HandleTileValue1Clicked) },
		{ TileValue2Button, GET_FUNCTION_NAME_CHECKED(UDoELimitedActionWidget, HandleTileValue2Clicked) },
		{ TileValue3Button, GET_FUNCTION_NAME_CHECKED(UDoELimitedActionWidget, HandleTileValue3Clicked) },
		{ TileValue4Button, GET_FUNCTION_NAME_CHECKED(UDoELimitedActionWidget, HandleTileValue4Clicked) },
		{ TileValue5Button, GET_FUNCTION_NAME_CHECKED(UDoELimitedActionWidget, HandleTileValue5Clicked) },
		{ TileValue6Button, GET_FUNCTION_NAME_CHECKED(UDoELimitedActionWidget, HandleTileValue6Clicked) } };
	DoE::Presentation::BindClicks(*this, Clicks);
	RefreshComposer();
}

void UDoELimitedActionWidget::BuildDefaultLayout()
{
	// No Widget Blueprint layout: a box near the top middle of the screen, below where the Free Action panel sits.
	UVerticalBox* Column = BuildDefaultFrame(false, 220.f);
	PendingText = AddTextLine(*Column);
	UHorizontalBox* Row = AddButtonRow(*Column);
	TakeButton = DoE::Presentation::AddTextButton(*WidgetTree, *Row, GetLimitedActionText(TEXT("Button.Take")));
	DeclineButton = DoE::Presentation::AddTextButton(*WidgetTree, *Row, GetLimitedActionText(TEXT("Button.Decline")));
	UHorizontalBox* TileValueRow = AddButtonRow(*Column);
	TObjectPtr<UButton>* TileValueButtons[] = { &TileValue1Button, &TileValue2Button, &TileValue3Button, &TileValue4Button,
		&TileValue5Button, &TileValue6Button };
	for (int32 Value = 1; Value <= UE_ARRAY_COUNT(TileValueButtons); ++Value)
	{
		*TileValueButtons[Value - 1] = DoE::Presentation::AddTextButton(*WidgetTree, *TileValueRow, FText::AsNumber(Value));
	}
}

UButton* UDoELimitedActionWidget::GetTileValueButton(int32 Value) const
{
	switch (Value)
	{
	case 1: return TileValue1Button;
	case 2: return TileValue2Button;
	case 3: return TileValue3Button;
	case 4: return TileValue4Button;
	case 5: return TileValue5Button;
	case 6: return TileValue6Button;
	default: return nullptr;
	}
}

bool UDoELimitedActionWidget::ShouldShowPanel() const
{
	return ActionComposer && !ActionComposer->GetLimitedActionPlaces().IsEmpty();
}

void UDoELimitedActionWidget::RefreshPanel(bool bShown)
{
	if (PendingText)
	{
		FFormatNamedArguments Arguments;
		Arguments.Add(TEXT("Count"), bShown ? ActionComposer->GetLimitedActionPlaces().Num() : 0);
		PendingText->SetText(bShown ? FText::Format(GetLimitedActionText(TEXT("Pending")), Arguments) : FText::GetEmpty());
	}
	const FDoEComposerOption Off = FDoEComposerOption::Off();
	const int32 Next = bShown ? GetNextPlace() : 0;
	DoE::Presentation::ShowOption(TakeButton, Next != 0 ? ActionComposer->GetLimitedActionOption(Next) : Off,
		bShown && ActionComposer->GetChosenLimitedAction() != 0);
	DoE::Presentation::ShowOption(DeclineButton, bShown ? ActionComposer->GetDeclineLimitedActionOption() : Off);
	for (int32 Value = 1; Value <= 6; ++Value)
	{
		// Off but for a limited Build taken up; the chosen one stands out.
		DoE::Presentation::ShowOption(GetTileValueButton(Value), bShown ? ActionComposer->GetTileValueOption(Value) : Off,
			bShown && ActionComposer->GetChosenTileValue() == Value);
	}
}

bool UDoELimitedActionWidget::IsTileValueEnabled(int32 Value) const
{
	const UButton* Button = GetTileValueButton(Value);
	return Button && Button->GetIsEnabled();
}

void UDoELimitedActionWidget::ClickTileValue(int32 Value)
{
	if (ActionComposer)
	{
		ActionComposer->ChooseTileValue(Value);
	}
}

int32 UDoELimitedActionWidget::GetNextPlace() const
{
	const TArray<int32> Places = ActionComposer ? ActionComposer->GetLimitedActionPlaces() : TArray<int32>();
	if (Places.IsEmpty())
	{
		return 0;
	}
	const int32 Chosen = Places.IndexOfByKey(ActionComposer->GetChosenLimitedAction());
	return Places[Chosen == INDEX_NONE ? 0 : (Chosen + 1) % Places.Num()];
}

FText UDoELimitedActionWidget::GetShownPendingText() const
{
	return PendingText ? PendingText->GetText() : FText::GetEmpty();
}

bool UDoELimitedActionWidget::IsTakeEnabled() const
{
	return TakeButton && TakeButton->GetIsEnabled();
}

bool UDoELimitedActionWidget::IsDeclineEnabled() const
{
	return DeclineButton && DeclineButton->GetIsEnabled();
}

void UDoELimitedActionWidget::ClickTake()
{
	if (const int32 Next = GetNextPlace())
	{
		ActionComposer->ChooseLimitedAction(Next);
	}
}

void UDoELimitedActionWidget::ClickDecline()
{
	if (ActionComposer)
	{
		ActionComposer->DeclineLimitedAction();
	}
}
