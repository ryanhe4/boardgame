#include "Presentation/DoEFreeActionWidget.h"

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
	const FName FreeActionStringTable(TEXT("DoEFreeAction"));

	constexpr int32 FreeActionPanelValues = 6;

	UButton* AddFreeActionButton(UWidgetTree& Tree, UHorizontalBox& Box, const FText& Label)
	{
		UButton* Button = Tree.ConstructWidget<UButton>(UButton::StaticClass());
		UTextBlock* Text = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Text->SetText(Label);
		Button->AddChild(Text);
		Box.AddChildToHorizontalBox(Button)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		return Button;
	}
}

FText UDoEFreeActionWidget::GetFreeActionText(const TCHAR* Key)
{
	if (!FStringTableRegistry::Get().FindStringTable(FreeActionStringTable).IsValid())
	{
		LOCTABLE_FROMFILE_GAME("DoEFreeAction", "DoEFreeAction", "Localization/StringTables/FreeAction.csv");
	}
	return FText::FromStringTable(FreeActionStringTable, Key);
}

void UDoEFreeActionWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!LeftText && !Value1Button && WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	BindButtons();
	if (TimeoutText)
	{
		TimeoutText->SetText(GetFreeActionText(TEXT("TimeoutNotice")));
	}
	RefreshComposer();
}

void UDoEFreeActionWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (ActionComposer)
	{
		// On a client the Player and the game can arrive after the panel; the composer fires OnChanged once it binds.
		ActionComposer->TryBind();
	}
}

void UDoEFreeActionWidget::BuildDefaultLayout()
{
	// No Widget Blueprint layout: a box at the top middle of the screen, clear of the board and the Action Dice panel.
	UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;
	UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Frame->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.7f));
	Frame->SetPadding(FMargin(16.f));
	UVerticalBoxSlot* FrameSlot = Root->AddChildToVerticalBox(Frame);
	FrameSlot->SetHorizontalAlignment(HAlign_Center);
	FrameSlot->SetVerticalAlignment(VAlign_Top);
	FrameSlot->SetPadding(FMargin(0.f, 96.f, 0.f, 0.f));

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Frame->SetContent(Column);
	const FMargin RowPadding(0.f, 0.f, 0.f, 8.f);
	LeftText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Column->AddChildToVerticalBox(LeftText)->SetPadding(RowPadding);

	UHorizontalBox* ValueRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Column->AddChildToVerticalBox(ValueRow)->SetPadding(RowPadding);
	TObjectPtr<UButton>* ValueButtons[] = { &Value1Button, &Value2Button, &Value3Button, &Value4Button, &Value5Button, &Value6Button };
	for (int32 Value = 1; Value <= FreeActionPanelValues; ++Value)
	{
		*ValueButtons[Value - 1] = AddFreeActionButton(*WidgetTree, *ValueRow, FText::AsNumber(Value));
	}
	DeclineButton = AddFreeActionButton(*WidgetTree, *ValueRow, GetFreeActionText(TEXT("Button.Decline")));

	TimeoutText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Column->AddChildToVerticalBox(TimeoutText);
}

void UDoEFreeActionWidget::BindButtons()
{
	const TPair<UButton*, FName> Bindings[] = {
		{ Value1Button, GET_FUNCTION_NAME_CHECKED(UDoEFreeActionWidget, HandleValue1Clicked) },
		{ Value2Button, GET_FUNCTION_NAME_CHECKED(UDoEFreeActionWidget, HandleValue2Clicked) },
		{ Value3Button, GET_FUNCTION_NAME_CHECKED(UDoEFreeActionWidget, HandleValue3Clicked) },
		{ Value4Button, GET_FUNCTION_NAME_CHECKED(UDoEFreeActionWidget, HandleValue4Clicked) },
		{ Value5Button, GET_FUNCTION_NAME_CHECKED(UDoEFreeActionWidget, HandleValue5Clicked) },
		{ Value6Button, GET_FUNCTION_NAME_CHECKED(UDoEFreeActionWidget, HandleValue6Clicked) },
		{ DeclineButton, GET_FUNCTION_NAME_CHECKED(UDoEFreeActionWidget, HandleDeclineClicked) } };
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

void UDoEFreeActionWidget::SetActionComposer(UDoEActionComposer* Composer)
{
	if (ActionComposer)
	{
		ActionComposer->OnChanged.RemoveDynamic(this, &UDoEFreeActionWidget::RefreshComposer);
	}
	ActionComposer = Composer;
	if (ActionComposer)
	{
		ActionComposer->OnChanged.AddUniqueDynamic(this, &UDoEFreeActionWidget::RefreshComposer);
	}
	RefreshComposer();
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

void UDoEFreeActionWidget::RefreshComposer()
{
	const UDoEActionComposer* Composer = ActionComposer;
	const bool bShown = Composer && Composer->GetTask() == EDoEComposerTask::FreeAction;
	SetVisibility(bShown ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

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
		if (UButton* Button = GetValueButton(Value))
		{
			const FDoEComposerOption Option = Composer ? Composer->GetFreeActionValueOption(Value) : Off;
			Button->SetIsEnabled(Option.bEnabled);
			Button->SetToolTipText(UDoEActionComposer::GetOptionReasonText(Option));
			// The chosen one stands out.
			const bool bChosen = bShown && Composer->GetFreeActionValue() == Value;
			Button->SetBackgroundColor(bChosen ? FLinearColor(1.f, 0.8f, 0.3f) : FLinearColor::White);
			ShownValue = bChosen ? Value : ShownValue;
		}
	}
	if (DeclineButton)
	{
		const FDoEComposerOption Decline = Composer ? Composer->GetDeclineFreeActionOption() : Off;
		DeclineButton->SetIsEnabled(Decline.bEnabled);
		DeclineButton->SetToolTipText(UDoEActionComposer::GetOptionReasonText(Decline));
	}
}

bool UDoEFreeActionWidget::IsPanelShown() const
{
	// Read from the property, not the Slate widget, which does not exist until the panel is drawn.
	const ESlateVisibility Shown = GetVisibility();
	return Shown != ESlateVisibility::Collapsed && Shown != ESlateVisibility::Hidden;
}

FText UDoEFreeActionWidget::GetShownLeftText() const
{
	return LeftText ? LeftText->GetText() : FText::GetEmpty();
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
