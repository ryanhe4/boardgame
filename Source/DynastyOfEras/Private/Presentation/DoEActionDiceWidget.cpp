#include "Presentation/DoEActionDiceWidget.h"

#include "AbilitySystemComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Game/DoEPlayerState.h"
#include "Presentation/DoEBoardView.h"
#include "GameFramework/PlayerController.h"
#include "GAS/DoEAttributeSet.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableRegistry.h"

namespace
{
	/** The Korean String Table for the panel, read from a CSV in Content so it needs no asset. */
	const FName DiceStringTable(TEXT("DoEActionDice"));

	FText FromDiceStringTable(const TCHAR* Key)
	{
		if (!FStringTableRegistry::Get().FindStringTable(DiceStringTable).IsValid())
		{
			LOCTABLE_FROMFILE_GAME("DoEActionDice", "DoEActionDice", "Localization/StringTables/ActionDice.csv");
		}
		return FText::FromStringTable(DiceStringTable, Key);
	}
}

void UDoEActionDiceWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!Die1Text && !Die2Text && WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	BindButtons();
	// Shown from the start until Roll Gathering (#107) decides when it appears.
	ShowActionDice();
	// Bound here as well as in NativeConstruct, so the panel reads the dice even before it is drawn.
	TryBindViewer();
	RefreshComposer();
}

namespace
{
	/** A button holding a text, added to Box. */
	UButton* AddTextButton(UWidgetTree& Tree, UHorizontalBox& Box, const FText& Label)
	{
		UButton* Button = Tree.ConstructWidget<UButton>(UButton::StaticClass());
		UTextBlock* Text = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Text->SetText(Label);
		Button->AddChild(Text);
		Box.AddChildToHorizontalBox(Button)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		return Button;
	}
}

void UDoEActionDiceWidget::BuildDefaultLayout()
{
	// No Widget Blueprint layout: a column at the bottom left of the screen.
	UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;
	// Fills the screen above the panel, pushing it to the bottom.
	USpacer* Spacer = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
	Root->AddChildToVerticalBox(Spacer)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	const FMargin RowPadding(24.f, 0.f, 24.f, 12.f);

	// Each die is a button around its text.
	UHorizontalBox* DiceRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Root->AddChildToVerticalBox(DiceRow)->SetPadding(RowPadding);
	for (int32 Index = 0; Index < DoE::Rules::ActionDicePerPlayer; ++Index)
	{
		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		Button->AddChild(Text);
		DiceRow->AddChildToHorizontalBox(Button)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		this->*DieTexts[Index] = Text;
		this->*DieButtons[Index] = Button;
	}

	UHorizontalBox* ActionRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Root->AddChildToVerticalBox(ActionRow)->SetPadding(RowPadding);
	AcquireButton = AddTextButton(*WidgetTree, *ActionRow, UDoEActionComposer::GetActionLabel(EDoEComposedAction::Acquire));
	BuildButton = AddTextButton(*WidgetTree, *ActionRow, UDoEActionComposer::GetActionLabel(EDoEComposedAction::Build));
	TradeButton = AddTextButton(*WidgetTree, *ActionRow, UDoEActionComposer::GetActionLabel(EDoEComposedAction::Trade));
	GrowButton = AddTextButton(*WidgetTree, *ActionRow, UDoEActionComposer::GetActionLabel(EDoEComposedAction::Grow));

	UHorizontalBox* ConfirmRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Root->AddChildToVerticalBox(ConfirmRow)->SetPadding(RowPadding);
	ConfirmButton = AddTextButton(*WidgetTree, *ConfirmRow, UDoEActionComposer::GetComposerText(TEXT("Button.Confirm")));
	BackButton = AddTextButton(*WidgetTree, *ConfirmRow, UDoEActionComposer::GetComposerText(TEXT("Button.Back")));
	CancelButton = AddTextButton(*WidgetTree, *ConfirmRow, UDoEActionComposer::GetComposerText(TEXT("Button.Cancel")));

	ReasonText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	UVerticalBoxSlot* ReasonSlot = Root->AddChildToVerticalBox(ReasonText);
	ReasonSlot->SetHorizontalAlignment(HAlign_Left);
	ReasonSlot->SetPadding(RowPadding);
}

void UDoEActionDiceWidget::BindButtons()
{
	const TPair<UButton*, FName> Bindings[] = {
		{ Die1Button, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleDie1Clicked) },
		{ Die2Button, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleDie2Clicked) },
		{ AcquireButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleAcquireClicked) },
		{ BuildButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleBuildClicked) },
		{ TradeButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleTradeClicked) },
		{ GrowButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleGrowClicked) },
		{ ConfirmButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleConfirmClicked) },
		{ BackButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleBackClicked) },
		{ CancelButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleCancelClicked) } };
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

void UDoEActionDiceWidget::NativeConstruct()
{
	Super::NativeConstruct();
	TryBindViewer();
}

void UDoEActionDiceWidget::NativeDestruct()
{
	UnbindViewer();
	Super::NativeDestruct();
}

void UDoEActionDiceWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!Viewer)
	{
		// On a client the viewer's PlayerState can arrive after the widget.
		TryBindViewer();
	}
	if (ActionComposer)
	{
		// Likewise for the composer, which fires OnChanged once it binds.
		ActionComposer->TryBind();
	}
}

bool UDoEActionDiceWidget::TryBindViewer()
{
	if (Viewer)
	{
		return true;
	}
	const APlayerController* Controller = GetOwningPlayer();
	ADoEPlayerState* Player = Controller ? Controller->GetPlayerState<ADoEPlayerState>() : nullptr;
	UAbilitySystemComponent* Asc = Player ? Player->GetAbilitySystemComponent() : nullptr;
	if (!Asc)
	{
		return false;
	}
	Viewer = Player;
	for (int32 DieIndex = 1; DieIndex <= DoE::Rules::ActionDicePerPlayer; ++DieIndex)
	{
		const FDoEActionDie Die = UDoEAttributeSet::FindActionDie(DieIndex).GetValue();
		ValueHandles.Emplace(Die.Value, Asc->GetGameplayAttributeValueChangeDelegate(Die.Value).AddWeakLambda(this,
			[this](const FOnAttributeChangeData&) { Refresh(); }));
		UsedHandles.Emplace(Die.UsedTag, Asc->RegisterGameplayTagEvent(Die.UsedTag, EGameplayTagEventType::NewOrRemoved).AddWeakLambda(this,
			[this](const FGameplayTag, int32) { Refresh(); }));
	}
	Refresh();
	return true;
}

void UDoEActionDiceWidget::UnbindViewer()
{
	if (UAbilitySystemComponent* Asc = Viewer ? Viewer->GetAbilitySystemComponent() : nullptr)
	{
		for (const TPair<FGameplayAttribute, FDelegateHandle>& Handle : ValueHandles)
		{
			Asc->GetGameplayAttributeValueChangeDelegate(Handle.Key).Remove(Handle.Value);
		}
		for (const TPair<FGameplayTag, FDelegateHandle>& Handle : UsedHandles)
		{
			Asc->UnregisterGameplayTagEvent(Handle.Value, Handle.Key, EGameplayTagEventType::NewOrRemoved);
		}
	}
	ValueHandles.Reset();
	UsedHandles.Reset();
	// Cleared so a widget added again binds again.
	Viewer = nullptr;
}

void UDoEActionDiceWidget::Refresh()
{
	const UAbilitySystemComponent* Asc = Viewer ? Viewer->GetAbilitySystemComponent() : nullptr;
	if (!Asc)
	{
		return;
	}
	for (int32 DieIndex = 1; DieIndex <= DoE::Rules::ActionDicePerPlayer; ++DieIndex)
	{
		const FDoEActionDie Die = UDoEAttributeSet::FindActionDie(DieIndex).GetValue();
		FShownDie& Shown = ShownActionDice[DieIndex - 1];
		Shown.Value = FMath::RoundToInt32(Asc->GetNumericAttribute(Die.Value));
		Shown.bUsed = Asc->HasMatchingGameplayTag(Die.UsedTag);
		if (UTextBlock* Text = GetDieTextBlock(DieIndex))
		{
			FFormatNamedArguments Arguments;
			Arguments.Add(TEXT("Index"), DieIndex);
			Arguments.Add(TEXT("Value"), Shown.Value);
			Text->SetText(FText::Format(Shown.bUsed ? GetUsedDieFormat() : GetFreeDieFormat(), Arguments));
		}
	}
}

const UDoEActionDiceWidget::FShownDie* UDoEActionDiceWidget::FindShownDie(int32 DieIndex) const
{
	return DieIndex >= 1 && DieIndex <= DoE::Rules::ActionDicePerPlayer ? &ShownActionDice[DieIndex - 1] : nullptr;
}

UTextBlock* UDoEActionDiceWidget::GetDieTextBlock(int32 DieIndex) const
{
	return FindShownDie(DieIndex) ? (this->*DieTexts[DieIndex - 1]).Get() : nullptr;
}

int32 UDoEActionDiceWidget::GetShownDieValue(int32 DieIndex) const
{
	const FShownDie* Shown = FindShownDie(DieIndex);
	return Shown ? Shown->Value : 0;
}

bool UDoEActionDiceWidget::IsShownDieUsed(int32 DieIndex) const
{
	const FShownDie* Shown = FindShownDie(DieIndex);
	return Shown && Shown->bUsed;
}

FText UDoEActionDiceWidget::GetFreeDieFormat()
{
	return FromDiceStringTable(TEXT("ActionDie.Free"));
}

FText UDoEActionDiceWidget::GetUsedDieFormat()
{
	return FromDiceStringTable(TEXT("ActionDie.Used"));
}

FText UDoEActionDiceWidget::GetDieText(int32 DieIndex) const
{
	const UTextBlock* Text = GetDieTextBlock(DieIndex);
	return Text ? Text->GetText() : FText::GetEmpty();
}

void UDoEActionDiceWidget::ShowActionDice()
{
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

void UDoEActionDiceWidget::HideActionDice()
{
	SetVisibility(ESlateVisibility::Collapsed);
}

bool UDoEActionDiceWidget::AreActionDiceShown() const
{
	// Read from the property, not the Slate widget, which does not exist until the panel is drawn.
	const ESlateVisibility Shown = GetVisibility();
	return Shown != ESlateVisibility::Collapsed && Shown != ESlateVisibility::Hidden;
}

void UDoEActionDiceWidget::FollowRollGathering(ADoEBoardView* View)
{
	if (FollowedView)
	{
		FollowedView->OnRollGatheringStarted.RemoveDynamic(this, &UDoEActionDiceWidget::HideActionDice);
		FollowedView->OnRollGatheringEnded.RemoveDynamic(this, &UDoEActionDiceWidget::ShowActionDice);
	}
	FollowedView = View;
	if (!View)
	{
		return;
	}
	View->OnRollGatheringStarted.AddDynamic(this, &UDoEActionDiceWidget::HideActionDice);
	View->OnRollGatheringEnded.AddDynamic(this, &UDoEActionDiceWidget::ShowActionDice);
	if (View->IsRollGatheringPlaying())
	{
		HideActionDice();
	}
}

void UDoEActionDiceWidget::SetActionComposer(UDoEActionComposer* Composer)
{
	if (ActionComposer)
	{
		ActionComposer->OnChanged.RemoveDynamic(this, &UDoEActionDiceWidget::RefreshComposer);
	}
	ActionComposer = Composer;
	if (ActionComposer)
	{
		ActionComposer->OnChanged.AddUniqueDynamic(this, &UDoEActionDiceWidget::RefreshComposer);
	}
	RefreshComposer();
}

FText UDoEActionDiceWidget::GetShownReason() const
{
	return ReasonText ? ReasonText->GetText() : FText::GetEmpty();
}

void UDoEActionDiceWidget::RefreshComposer()
{
	auto Show = [](UButton* Button, const FDoEComposerOption& Option, bool bChosen)
	{
		if (Button)
		{
			Button->SetIsEnabled(Option.bEnabled);
			Button->SetToolTipText(UDoEActionComposer::GetOptionReasonText(Option));
			// The chosen die and action stand out.
			Button->SetBackgroundColor(bChosen ? FLinearColor(1.f, 0.8f, 0.3f) : FLinearColor::White);
		}
	};
	const UDoEActionComposer* Composer = ActionComposer;
	const FDoEComposerOption Off = FDoEComposerOption::Off();
	for (int32 DieIndex = 1; DieIndex <= DoE::Rules::ActionDicePerPlayer; ++DieIndex)
	{
		Show(this->*DieButtons[DieIndex - 1], Composer ? Composer->GetDieOption(DieIndex) : Off, Composer && Composer->GetChosenDie() == DieIndex);
	}
	const TPair<UButton*, EDoEComposedAction> Actions[] = { { AcquireButton, EDoEComposedAction::Acquire },
		{ BuildButton, EDoEComposedAction::Build }, { TradeButton, EDoEComposedAction::Trade }, { GrowButton, EDoEComposedAction::Grow } };
	for (const TPair<UButton*, EDoEComposedAction>& Action : Actions)
	{
		Show(Action.Key, Composer ? Composer->GetActionOption(Action.Value) : Off, Composer && Composer->GetChosenAction() == Action.Value);
	}
	const FDoEComposerOption Confirm = Composer ? Composer->GetConfirmOption() : Off;
	Show(ConfirmButton, Confirm, false);
	const bool bHasInput = Composer && Composer->GetTask() != EDoEComposerTask::None;
	const bool bHasChoice = bHasInput && (Composer->GetChosenDie() != 0 || Composer->GetChosenAction() != EDoEComposedAction::None);
	if (BackButton)
	{
		BackButton->SetIsEnabled(bHasChoice);
	}
	if (CancelButton)
	{
		CancelButton->SetIsEnabled(bHasChoice);
	}
	if (ReasonText)
	{
		// Off turn the whole panel is off, so the line stays quiet.
		FText Reason;
		if (Composer && Composer->GetLastRejection() != EDoEActionRejection::None)
		{
			Reason = Composer->GetLastRejectionText();
		}
		else if (bHasInput)
		{
			Reason = UDoEActionComposer::GetOptionReasonText(Confirm);
		}
		ReasonText->SetText(Reason);
	}
}

void UDoEActionDiceWidget::HandleDie1Clicked()
{
	if (ActionComposer)
	{
		ActionComposer->ChooseDie(1);
	}
}

void UDoEActionDiceWidget::HandleDie2Clicked()
{
	if (ActionComposer)
	{
		ActionComposer->ChooseDie(2);
	}
}

void UDoEActionDiceWidget::HandleActionClicked(EDoEComposedAction Action)
{
	if (ActionComposer)
	{
		ActionComposer->ChooseAction(Action);
	}
}

void UDoEActionDiceWidget::HandleAcquireClicked()
{
	HandleActionClicked(EDoEComposedAction::Acquire);
}

void UDoEActionDiceWidget::HandleBuildClicked()
{
	HandleActionClicked(EDoEComposedAction::Build);
}

void UDoEActionDiceWidget::HandleTradeClicked()
{
	HandleActionClicked(EDoEComposedAction::Trade);
}

void UDoEActionDiceWidget::HandleGrowClicked()
{
	HandleActionClicked(EDoEComposedAction::Grow);
}

void UDoEActionDiceWidget::HandleConfirmClicked()
{
	if (ActionComposer)
	{
		ActionComposer->Confirm();
	}
}

void UDoEActionDiceWidget::HandleBackClicked()
{
	if (ActionComposer)
	{
		ActionComposer->Back();
	}
}

void UDoEActionDiceWidget::HandleCancelClicked()
{
	if (ActionComposer)
	{
		ActionComposer->Cancel();
	}
}
