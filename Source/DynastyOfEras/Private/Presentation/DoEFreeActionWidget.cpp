#include "Presentation/DoEFreeActionWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/World.h"
#include "Game/DoEGameState.h"

namespace
{
	constexpr int32 FreeActionPanelValues = 6;
}

FText UDoEFreeActionWidget::GetFreeActionText(const TCHAR* Key)
{
	return DoE::Presentation::FromStringTableFile(TEXT("DoEFreeAction"), TEXT("Localization/StringTables/FreeAction.csv"), Key);
}

void UDoEFreeActionWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!LeftText && !Value1Button && WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	const TPair<UButton*, FName> Clicks[] = {
		{ Value1Button, GET_FUNCTION_NAME_CHECKED(UDoEFreeActionWidget, HandleValue1Clicked) },
		{ Value2Button, GET_FUNCTION_NAME_CHECKED(UDoEFreeActionWidget, HandleValue2Clicked) },
		{ Value3Button, GET_FUNCTION_NAME_CHECKED(UDoEFreeActionWidget, HandleValue3Clicked) },
		{ Value4Button, GET_FUNCTION_NAME_CHECKED(UDoEFreeActionWidget, HandleValue4Clicked) },
		{ Value5Button, GET_FUNCTION_NAME_CHECKED(UDoEFreeActionWidget, HandleValue5Clicked) },
		{ Value6Button, GET_FUNCTION_NAME_CHECKED(UDoEFreeActionWidget, HandleValue6Clicked) },
		{ DeclineButton, GET_FUNCTION_NAME_CHECKED(UDoEFreeActionWidget, HandleDeclineClicked) } };
	DoE::Presentation::BindClicks(*this, Clicks);
	if (TimeoutText)
	{
		TimeoutText->SetText(GetFreeActionText(TEXT("TimeoutNotice")));
	}
	RefreshComposer();
}

void UDoEFreeActionWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	RefreshTimer();
}

void UDoEFreeActionWidget::BuildDefaultLayout()
{
	// No Widget Blueprint layout: a box at the top middle of the screen, clear of the board and the Action Dice panel.
	UVerticalBox* Column = BuildDefaultFrame(false, 96.f);
	LeftText = AddTextLine(*Column);
	TimerText = AddTextLine(*Column);
	UHorizontalBox* ValueRow = AddButtonRow(*Column);
	TObjectPtr<UButton>* ValueButtons[] = { &Value1Button, &Value2Button, &Value3Button, &Value4Button, &Value5Button, &Value6Button };
	for (int32 Value = 1; Value <= FreeActionPanelValues; ++Value)
	{
		*ValueButtons[Value - 1] = DoE::Presentation::AddTextButton(*WidgetTree, *ValueRow, FText::AsNumber(Value));
	}
	DeclineButton = DoE::Presentation::AddTextButton(*WidgetTree, *ValueRow, GetFreeActionText(TEXT("Button.Decline")));
	TimeoutText = AddTextLine(*Column);
}

UButton* UDoEFreeActionWidget::GetValueButton(int32 Value) const
{
	switch (Value)
	{
	case 1: return Value1Button;
	case 2: return Value2Button;
	case 3: return Value3Button;
	case 4: return Value4Button;
	case 5: return Value5Button;
	case 6: return Value6Button;
	default: return nullptr;
	}
}

void UDoEFreeActionWidget::RefreshPanel(bool bShown)
{
	const UDoEActionComposer* Composer = ActionComposer;
	if (LeftText)
	{
		FFormatNamedArguments Arguments;
		Arguments.Add(TEXT("Count"), bShown ? Composer->GetFreeActionsLeft() : 0);
		LeftText->SetText(bShown ? FText::Format(GetFreeActionText(TEXT("Left")), Arguments) : FText::GetEmpty());
	}
	const FDoEComposerOption Off = FDoEComposerOption::Off();
	ShownValue = 0;
	for (int32 Value = 1; Value <= FreeActionPanelValues; ++Value)
	{
		// The chosen one stands out.
		const bool bChosen = bShown && Composer->GetFreeActionValue() == Value;
		DoE::Presentation::ShowOption(GetValueButton(Value), Composer ? Composer->GetFreeActionValueOption(Value) : Off, bChosen);
		ShownValue = bChosen && GetValueButton(Value) ? Value : ShownValue;
	}
	DoE::Presentation::ShowOption(DeclineButton, Composer ? Composer->GetDeclineFreeActionOption() : Off);
	// A new Free Action restarts the time: draw it now, not on the next tick.
	DrawnSeconds = -1;
	RefreshTimer();
}

int32 UDoEFreeActionWidget::GetShownSecondsLeft() const
{
	const UWorld* World = GetWorld();
	const ADoEGameState* GameState = World ? World->GetGameState<ADoEGameState>() : nullptr;
	// Each Free Action restarts the turn's TurnDeadline, so the turn's time left is the Free Action's.
	return IsPanelShown() && GameState ? FMath::CeilToInt32(GameState->GetTurnSecondsRemaining()) : 0;
}

void UDoEFreeActionWidget::RefreshTimer()
{
	const int32 Seconds = GetShownSecondsLeft();
	if (!TimerText || Seconds == DrawnSeconds)
	{
		return;
	}
	DrawnSeconds = Seconds;
	FFormatNamedArguments Arguments;
	Arguments.Add(TEXT("Seconds"), Seconds);
	TimerText->SetText(IsPanelShown() ? FText::Format(GetFreeActionText(TEXT("Timer")), Arguments) : FText::GetEmpty());
}

FText UDoEFreeActionWidget::GetShownLeftText() const
{
	return LeftText ? LeftText->GetText() : FText::GetEmpty();
}

FText UDoEFreeActionWidget::GetShownTimerText() const
{
	return TimerText ? TimerText->GetText() : FText::GetEmpty();
}

FText UDoEFreeActionWidget::GetShownTimeoutNotice() const
{
	return TimeoutText ? TimeoutText->GetText() : FText::GetEmpty();
}

bool UDoEFreeActionWidget::IsValueEnabled(int32 Value) const
{
	const UButton* Button = GetValueButton(Value);
	return Button && Button->GetIsEnabled();
}

bool UDoEFreeActionWidget::IsDeclineEnabled() const
{
	return DeclineButton && DeclineButton->GetIsEnabled();
}

void UDoEFreeActionWidget::HandleValueClicked(int32 Value)
{
	if (ActionComposer)
	{
		ActionComposer->ChooseFreeActionValue(Value);
	}
}

void UDoEFreeActionWidget::HandleValue1Clicked()
{
	HandleValueClicked(1);
}

void UDoEFreeActionWidget::HandleValue2Clicked()
{
	HandleValueClicked(2);
}

void UDoEFreeActionWidget::HandleValue3Clicked()
{
	HandleValueClicked(3);
}

void UDoEFreeActionWidget::HandleValue4Clicked()
{
	HandleValueClicked(4);
}

void UDoEFreeActionWidget::HandleValue5Clicked()
{
	HandleValueClicked(5);
}

void UDoEFreeActionWidget::HandleValue6Clicked()
{
	HandleValueClicked(6);
}

void UDoEFreeActionWidget::HandleDeclineClicked()
{
	if (ActionComposer)
	{
		ActionComposer->DeclineFreeAction();
	}
}
