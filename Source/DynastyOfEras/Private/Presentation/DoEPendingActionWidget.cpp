#include "Presentation/DoEPendingActionWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

FText UDoEPendingActionWidget::GetPendingActionText(const TCHAR* Key)
{
	return DoE::Presentation::FromStringTableFile(TEXT("DoEPendingAction"), TEXT("Localization/StringTables/PendingAction.csv"), Key);
}

void UDoEPendingActionWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!PendingText && !NextButton && WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	const TPair<UButton*, FName> Clicks[] = {
		{ NextButton, GET_FUNCTION_NAME_CHECKED(UDoEPendingActionWidget, ClickNext) },
		{ DeclineButton, GET_FUNCTION_NAME_CHECKED(UDoEPendingActionWidget, ClickDecline) },
		{ TileValue1Button, GET_FUNCTION_NAME_CHECKED(UDoEPendingActionWidget, HandleTileValue1Clicked) },
		{ TileValue2Button, GET_FUNCTION_NAME_CHECKED(UDoEPendingActionWidget, HandleTileValue2Clicked) },
		{ TileValue3Button, GET_FUNCTION_NAME_CHECKED(UDoEPendingActionWidget, HandleTileValue3Clicked) },
		{ TileValue4Button, GET_FUNCTION_NAME_CHECKED(UDoEPendingActionWidget, HandleTileValue4Clicked) },
		{ TileValue5Button, GET_FUNCTION_NAME_CHECKED(UDoEPendingActionWidget, HandleTileValue5Clicked) },
		{ TileValue6Button, GET_FUNCTION_NAME_CHECKED(UDoEPendingActionWidget, HandleTileValue6Clicked) } };
	DoE::Presentation::BindClicks(*this, Clicks);
	RefreshComposer();
}

void UDoEPendingActionWidget::BuildDefaultLayout()
{
	// No Widget Blueprint layout: a box near the top middle of the screen, below where the Free Action panel sits.
	UVerticalBox* Column = BuildDefaultFrame(false, 220.f);
	PendingText = AddTextLine(*Column);
	UHorizontalBox* Row = AddButtonRow(*Column);
	NextButton = DoE::Presentation::AddTextButton(*WidgetTree, *Row, GetPendingActionText(TEXT("Button.Next")));
	DeclineButton = DoE::Presentation::AddTextButton(*WidgetTree, *Row, GetPendingActionText(TEXT("Button.Decline")));
	UHorizontalBox* TileValueRow = AddButtonRow(*Column);
	TObjectPtr<UButton>* TileValueButtons[] = { &TileValue1Button, &TileValue2Button, &TileValue3Button, &TileValue4Button,
		&TileValue5Button, &TileValue6Button };
	for (int32 Value = 1; Value <= UE_ARRAY_COUNT(TileValueButtons); ++Value)
	{
		*TileValueButtons[Value - 1] = DoE::Presentation::AddTextButton(*WidgetTree, *TileValueRow, FText::AsNumber(Value));
	}
}

UButton* UDoEPendingActionWidget::GetTileValueButton(int32 Value) const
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

void UDoEPendingActionWidget::RefreshPanel(bool bShown)
{
	if (PendingText)
	{
		FFormatNamedArguments Arguments;
		Arguments.Add(TEXT("Count"), bShown ? ActionComposer->GetPendingActionPlaces().Num() : 0);
		const FString Kind = bShown ? StaticEnum<EDoEPendingActionKind>()->GetNameStringByValue(
			static_cast<int64>(ActionComposer->GetCurrentPendingActionKind())) : FString();
		Arguments.Add(TEXT("Current"), bShown ? GetPendingActionText(*(TEXT("Kind.") + Kind)) : FText::GetEmpty());
		PendingText->SetText(bShown ? FText::Format(GetPendingActionText(TEXT("Pending")), Arguments) : FText::GetEmpty());
	}
	const FDoEComposerOption Off = FDoEComposerOption::Off();
	const int32 Next = bShown ? GetNextPlace() : 0;
	DoE::Presentation::ShowOption(NextButton, Next != 0 ? ActionComposer->GetPendingActionOption(Next) : Off);
	DoE::Presentation::ShowOption(DeclineButton, bShown ? ActionComposer->GetDeclinePendingActionOption() : Off);
	for (int32 Value = 1; Value <= 6; ++Value)
	{
		// Off but for a current limited Build; the chosen one stands out.
		DoE::Presentation::ShowOption(GetTileValueButton(Value), bShown ? ActionComposer->GetTileValueOption(Value) : Off,
			bShown && ActionComposer->GetChosenTileValue() == Value);
	}
}

bool UDoEPendingActionWidget::IsTileValueEnabled(int32 Value) const
{
	const UButton* Button = GetTileValueButton(Value);
	return Button && Button->GetIsEnabled();
}

void UDoEPendingActionWidget::ClickTileValue(int32 Value)
{
	if (ActionComposer)
	{
		ActionComposer->ChooseTileValue(Value);
	}
}

int32 UDoEPendingActionWidget::GetNextPlace() const
{
	const TArray<int32> Places = ActionComposer ? ActionComposer->GetPendingActionPlaces() : TArray<int32>();
	if (Places.Num() < 2)
	{
		return 0;
	}
	const int32 Current = Places.IndexOfByKey(ActionComposer->GetCurrentPendingAction());
	return Places[Current == INDEX_NONE ? 0 : (Current + 1) % Places.Num()];
}

FText UDoEPendingActionWidget::GetShownPendingText() const
{
	return PendingText ? PendingText->GetText() : FText::GetEmpty();
}

bool UDoEPendingActionWidget::IsNextEnabled() const
{
	return NextButton && NextButton->GetIsEnabled();
}

bool UDoEPendingActionWidget::IsDeclineEnabled() const
{
	return DeclineButton && DeclineButton->GetIsEnabled();
}

void UDoEPendingActionWidget::ClickNext()
{
	if (const int32 Next = GetNextPlace())
	{
		ActionComposer->ChoosePendingAction(Next);
	}
}

void UDoEPendingActionWidget::ClickDecline()
{
	if (ActionComposer)
	{
		ActionComposer->DeclinePendingAction();
	}
}
