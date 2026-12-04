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
#include "Presentation/DoEComposerPanelWidget.h"
#include "GameFramework/PlayerController.h"
#include "GAS/DoEAttributeSet.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableRegistry.h"
#include "Rules/DoEEconomy.h"

namespace
{
	/** The Korean String Table for the panel, read from a CSV in Content so it needs no asset. */
	const FName DiceStringTable(TEXT("DoEActionDice"));

	FText FromDiceStringTable(const TCHAR* Key)
	{
		return DoE::Presentation::FromStringTableFile(DiceStringTable, TEXT("Localization/StringTables/ActionDice.csv"), Key);
	}
}

void UDoEActionDiceWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!Die1Text && !Die2Text && WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	const TPair<UButton*, FName> Clicks[] = {
		{ Die1Button, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleDie1Clicked) },
		{ Die2Button, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleDie2Clicked) },
		{ AcquireButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleAcquireClicked) },
		{ BuildButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleBuildClicked) },
		{ TradeButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleTradeClicked) },
		{ GrowButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleGrowClicked) },
		{ SellButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleSellClicked) },
		{ PurchaseButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandlePurchaseClicked) },
		{ ConfirmButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleConfirmClicked) },
		{ BackButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleBackClicked) },
		{ CancelButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleCancelClicked) },
		{ DieDownButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleDieDownClicked) },
		{ DieUpButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleDieUpClicked) },
		{ FoodDecreaseButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleFoodDecreaseClicked) },
		{ FoodIncreaseButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleFoodIncreaseClicked) },
		{ MaterialsDecreaseButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleMaterialsDecreaseClicked) },
		{ MaterialsIncreaseButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleMaterialsIncreaseClicked) },
		{ LuxuriesDecreaseButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleLuxuriesDecreaseClicked) },
		{ LuxuriesIncreaseButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleLuxuriesIncreaseClicked) },
		{ TradeGoldButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleTradeGoldClicked) },
		{ TradeVictoryPointsButton, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleTradeVictoryPointsClicked) },
		{ GrowFood0Button, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleGrowFood0Clicked) },
		{ GrowFood1Button, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleGrowFood1Clicked) },
		{ GrowFood2Button, GET_FUNCTION_NAME_CHECKED(UDoEActionDiceWidget, HandleGrowFood2Clicked) } };
	DoE::Presentation::BindClicks(*this, Clicks);
	// Shown from the start until Roll Gathering (#107) decides when it appears.
	ShowActionDice();
	// Bound here as well as in NativeConstruct, so the panel reads the dice even before it is drawn.
	TryBindViewer();
	RefreshComposer();
}

using DoE::Presentation::AddTextButton;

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
	SellButton = AddTextButton(*WidgetTree, *ActionRow, UDoEActionComposer::GetActionLabel(EDoEComposedAction::Sell));
	// Purchase spends no die, so it stands apart at the end of the row, with its price.
	FFormatNamedArguments PurchaseArguments;
	PurchaseArguments.Add(TEXT("Action"), UDoEActionComposer::GetActionLabel(EDoEComposedAction::Purchase));
	// The price the composer judges a Purchase by (DoE::Rules::PurchaseCost), so the button and the judgement never part.
	PurchaseArguments.Add(TEXT("Gold"), DoE::Rules::PurchaseCost().Resources.Gold);
	ActionRow->AddChildToHorizontalBox(WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass()))->SetPadding(FMargin(16.f, 0.f, 0.f, 0.f));
	PurchaseButton = AddTextButton(*WidgetTree, *ActionRow,
		FText::Format(UDoEActionComposer::GetComposerText(TEXT("Button.Purchase")), PurchaseArguments));

	UHorizontalBox* ConfirmRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Root->AddChildToVerticalBox(ConfirmRow)->SetPadding(RowPadding);
	ConfirmButton = AddTextButton(*WidgetTree, *ConfirmRow, UDoEActionComposer::GetComposerText(TEXT("Button.Confirm")));
	BackButton = AddTextButton(*WidgetTree, *ConfirmRow, UDoEActionComposer::GetComposerText(TEXT("Button.Back")));
	CancelButton = AddTextButton(*WidgetTree, *ConfirmRow, UDoEActionComposer::GetComposerText(TEXT("Button.Cancel")));

	// - value (cost) +: adjusting the chosen die with Population.
	UHorizontalBox* AdjustRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Root->AddChildToVerticalBox(AdjustRow)->SetPadding(RowPadding);
	DieDownButton = AddTextButton(*WidgetTree, *AdjustRow, UDoEActionComposer::GetComposerText(TEXT("DieAdjust.Down")));
	DieAdjustText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	UHorizontalBoxSlot* AdjustTextSlot = AdjustRow->AddChildToHorizontalBox(DieAdjustText);
	AdjustTextSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	AdjustTextSlot->SetVerticalAlignment(VAlign_Center);
	DieUpButton = AddTextButton(*WidgetTree, *AdjustRow, UDoEActionComposer::GetComposerText(TEXT("DieAdjust.Up")));

	BuildDefaultTradeLayout(*Root);
	BuildDefaultGrowFoodLayout(*Root);

	TObjectPtr<UTextBlock>* Lines[] = { &GrowPreviewText, &BuildCostPreviewText, &SellPreviewText, &ReasonText, &ActionsReasonText };
	for (TObjectPtr<UTextBlock>* Line : Lines)
	{
		*Line = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		UVerticalBoxSlot* LineSlot = Root->AddChildToVerticalBox(*Line);
		LineSlot->SetHorizontalAlignment(HAlign_Left);
		LineSlot->SetPadding(RowPadding);
	}
}

void UDoEActionDiceWidget::BuildDefaultTradeLayout(UVerticalBox& Root)
{
	const FMargin RowPadding(24.f, 0.f, 24.f, 12.f);
	UVerticalBox* Choices = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Root.AddChildToVerticalBox(Choices)->SetPadding(RowPadding);
	TradeChoices = Choices;

	// One row per good: - amount +.
	UHorizontalBox* GoodsRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Choices->AddChildToVerticalBox(GoodsRow)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	for (const FTradeGoodWidgets& Widgets : TradeGoods)
	{
		this->*Widgets.Decrease = AddTextButton(*WidgetTree, *GoodsRow, FText::FromString(TEXT("-")));
		UTextBlock* Amount = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		UHorizontalBoxSlot* AmountSlot = GoodsRow->AddChildToHorizontalBox(Amount);
		AmountSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		AmountSlot->SetVerticalAlignment(VAlign_Center);
		this->*Widgets.Amount = Amount;
		this->*Widgets.Increase = AddTextButton(*WidgetTree, *GoodsRow, FText::FromString(TEXT("+")));
	}

	UHorizontalBox* ForRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Choices->AddChildToVerticalBox(ForRow)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	TradeGoldButton = AddTextButton(*WidgetTree, *ForRow, UDoEActionComposer::GetComposerText(TEXT("Trade.For.Gold")));
	TradeVictoryPointsButton = AddTextButton(*WidgetTree, *ForRow, UDoEActionComposer::GetComposerText(TEXT("Trade.For.VictoryPoints")));
	TradePreviewText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	UHorizontalBoxSlot* PreviewSlot = ForRow->AddChildToHorizontalBox(TradePreviewText);
	PreviewSlot->SetVerticalAlignment(VAlign_Center);
}

void UDoEActionDiceWidget::BuildDefaultGrowFoodLayout(UVerticalBox& Root)
{
	static_assert(UE_ARRAY_COUNT(GrowFoodButtons) == DoE::Rules::MaxGrowFood + 1, "One Grow Food button for each amount from 0 to MaxGrowFood");
	UHorizontalBox* Choices = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Root.AddChildToVerticalBox(Choices)->SetPadding(FMargin(24.f, 0.f, 24.f, 12.f));
	GrowFoodChoices = Choices;
	for (int32 Food = 0; Food < UE_ARRAY_COUNT(GrowFoodButtons); ++Food)
	{
		FFormatNamedArguments Arguments;
		Arguments.Add(TEXT("Amount"), Food);
		this->*GrowFoodButtons[Food] = AddTextButton(*WidgetTree, *Choices,
			FText::Format(UDoEActionComposer::GetComposerText(TEXT("Grow.Food")), Arguments));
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

bool UDoEActionDiceWidget::IsPurchaseShownEnabled() const
{
	return PurchaseButton && PurchaseButton->GetIsEnabled();
}

FText UDoEActionDiceWidget::GetShownPurchaseReason() const
{
	return PurchaseButton ? PurchaseButton->GetToolTipText() : FText::GetEmpty();
}

FText UDoEActionDiceWidget::GetShownActionsReason() const
{
	return ActionsReasonText ? ActionsReasonText->GetText() : FText::GetEmpty();
}

FText UDoEActionDiceWidget::GetShownBuildCostPreview() const
{
	return BuildCostPreviewText ? BuildCostPreviewText->GetText() : FText::GetEmpty();
}

FText UDoEActionDiceWidget::GetShownGrowPreview() const
{
	return GrowPreviewText ? GrowPreviewText->GetText() : FText::GetEmpty();
}

void UDoEActionDiceWidget::RefreshComposer()
{
	// The chosen die and action stand out.
	using DoE::Presentation::ShowOption;
	const UDoEActionComposer* Composer = ActionComposer;
	const FDoEComposerOption Off = FDoEComposerOption::Off();
	for (int32 DieIndex = 1; DieIndex <= DoE::Rules::ActionDicePerPlayer; ++DieIndex)
	{
		ShowOption(this->*DieButtons[DieIndex - 1], Composer ? Composer->GetDieOption(DieIndex) : Off, Composer && Composer->GetChosenDie() == DieIndex);
	}
	const TPair<UButton*, EDoEComposedAction> Actions[] = { { AcquireButton, EDoEComposedAction::Acquire },
		{ BuildButton, EDoEComposedAction::Build }, { TradeButton, EDoEComposedAction::Trade }, { GrowButton, EDoEComposedAction::Grow },
		{ SellButton, EDoEComposedAction::Sell }, { PurchaseButton, EDoEComposedAction::Purchase } };
	for (const TPair<UButton*, EDoEComposedAction>& Action : Actions)
	{
		ShowOption(Action.Key, Composer ? Composer->GetActionOption(Action.Value) : Off, Composer && Composer->GetChosenAction() == Action.Value);
	}
	const FDoEComposerOption Confirm = Composer ? Composer->GetConfirmOption() : Off;
	ShowOption(ConfirmButton, Confirm);
	const bool bHasInput = Composer && Composer->GetTask() != EDoEComposerTask::None;
	// Back and Cancel do nothing while a request is on its way.
	const bool bHasChoice = bHasInput && !Composer->IsAwaitingResult()
		&& (Composer->GetChosenDie() != 0 || Composer->GetChosenAction() != EDoEComposedAction::None || Composer->GetFreeActionValue() != 0);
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
		ReasonText->SetText(Composer ? Composer->GetReasonText() : FText::GetEmpty());
	}
	if (ActionsReasonText)
	{
		ActionsReasonText->SetText(Composer ? Composer->GetActionsReasonText() : FText::GetEmpty());
	}
	if (GrowPreviewText)
	{
		FText Preview;
		if (Composer && Composer->GetGrowPreview() != 0)
		{
			FFormatNamedArguments Arguments;
			Arguments.Add(TEXT("Amount"), Composer->GetGrowPreview());
			Preview = FText::Format(UDoEActionComposer::GetComposerText(TEXT("Grow.Preview")), Arguments);
		}
		GrowPreviewText->SetText(Preview);
	}
	if (BuildCostPreviewText)
	{
		FText Preview;
		if (Composer && Composer->GetBuildCostPreview() != 0)
		{
			FFormatNamedArguments Arguments;
			Arguments.Add(TEXT("Materials"), Composer->GetBuildCostPreview());
			Preview = FText::Format(UDoEActionComposer::GetComposerText(TEXT("Build.CostPreview")), Arguments);
		}
		BuildCostPreviewText->SetText(Preview);
	}
	if (SellPreviewText)
	{
		FText Preview;
		const FDoESellPreview Sell = Composer ? Composer->GetSellPreview() : FDoESellPreview();
		if (Sell.Wares != 0)
		{
			FFormatNamedArguments Arguments;
			Arguments.Add(TEXT("Wares"), Sell.Wares);
			Arguments.Add(TEXT("VictoryPoints"), Sell.VictoryPoints);
			Arguments.Add(TEXT("Gold"), Sell.Gold);
			Preview = FText::Format(UDoEActionComposer::GetComposerText(TEXT("Sell.Preview")), Arguments);
		}
		SellPreviewText->SetText(Preview);
	}
	RefreshTrade();
	RefreshGrowFood();
	RefreshDieAdjustment();
}

void UDoEActionDiceWidget::RefreshGrowFood()
{
	const UDoEActionComposer* Composer = ActionComposer;
	const bool bGrowing = Composer && Composer->GetChosenAction() == EDoEComposedAction::Grow;
	if (GrowFoodChoices)
	{
		GrowFoodChoices->SetVisibility(bGrowing ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	for (int32 Food = 0; Food < UE_ARRAY_COUNT(GrowFoodButtons); ++Food)
	{
		DoE::Presentation::ShowOption(this->*GrowFoodButtons[Food], Composer ? Composer->GetGrowFoodOption(Food) : FDoEComposerOption::Off(),
			bGrowing && Composer->GetGrowFood() == Food);
	}
}

bool UDoEActionDiceWidget::AreGrowFoodChoicesShown() const
{
	if (!GrowFoodChoices)
	{
		return false;
	}
	const ESlateVisibility Shown = GrowFoodChoices->GetVisibility();
	return Shown != ESlateVisibility::Collapsed && Shown != ESlateVisibility::Hidden;
}

bool UDoEActionDiceWidget::IsGrowFoodChoiceEnabled(int32 Food) const
{
	const UButton* Button = Food >= 0 && Food < UE_ARRAY_COUNT(GrowFoodButtons) ? (this->*GrowFoodButtons[Food]).Get() : nullptr;
	return Button && Button->GetIsEnabled();
}

void UDoEActionDiceWidget::HandleGrowFood0Clicked()
{
	if (ActionComposer)
	{
		ActionComposer->ChooseGrowFood(0);
	}
}

void UDoEActionDiceWidget::HandleGrowFood1Clicked()
{
	if (ActionComposer)
	{
		ActionComposer->ChooseGrowFood(1);
	}
}

void UDoEActionDiceWidget::HandleGrowFood2Clicked()
{
	if (ActionComposer)
	{
		ActionComposer->ChooseGrowFood(2);
	}
}

void UDoEActionDiceWidget::RefreshDieAdjustment()
{
	const UDoEActionComposer* Composer = ActionComposer;
	const FDoEComposerOption Off = FDoEComposerOption::Off();
	const TPair<UButton*, int32> Steps[] = { { DieDownButton, -1 }, { DieUpButton, 1 } };
	for (const TPair<UButton*, int32>& Step : Steps)
	{
		DoE::Presentation::ShowOption(Step.Key, Composer ? Composer->GetDieAdjustOption(Step.Value) : Off);
	}
	if (DieAdjustText)
	{
		FText Shown;
		if (Composer && Composer->GetActionValue() != 0)
		{
			FFormatNamedArguments Arguments;
			Arguments.Add(TEXT("Value"), Composer->GetActionValue());
			Arguments.Add(TEXT("Cost"), Composer->GetDieAdjustmentCost());
			Shown = FText::Format(UDoEActionComposer::GetComposerText(TEXT("DieAdjust.Value")), Arguments);
		}
		DieAdjustText->SetText(Shown);
	}
}

FText UDoEActionDiceWidget::GetShownDieAdjustment() const
{
	return DieAdjustText ? DieAdjustText->GetText() : FText::GetEmpty();
}

void UDoEActionDiceWidget::HandleDieDownClicked()
{
	if (ActionComposer)
	{
		ActionComposer->AdjustDie(-1);
	}
}

void UDoEActionDiceWidget::HandleDieUpClicked()
{
	if (ActionComposer)
	{
		ActionComposer->AdjustDie(1);
	}
}

void UDoEActionDiceWidget::RefreshTrade()
{
	const UDoEActionComposer* Composer = ActionComposer;
	const bool bTrading = Composer && Composer->GetChosenAction() == EDoEComposedAction::Trade;
	if (TradeChoices)
	{
		TradeChoices->SetVisibility(bTrading ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	using DoE::Presentation::ShowOption;
	const FDoEComposerOption Off = FDoEComposerOption::Off();
	for (const FTradeGoodWidgets& Widgets : TradeGoods)
	{
		ShowOption(this->*Widgets.Decrease, Composer ? Composer->GetTradeDecreaseOption(Widgets.Good) : Off, false);
		ShowOption(this->*Widgets.Increase, Composer ? Composer->GetTradeIncreaseOption(Widgets.Good) : Off, false);
		if (UTextBlock* Amount = this->*Widgets.Amount)
		{
			FFormatNamedArguments Arguments;
			Arguments.Add(TEXT("Good"), UDoEActionComposer::GetTradeGoodLabel(Widgets.Good));
			Arguments.Add(TEXT("Amount"), Composer ? Composer->GetTradeAmount(Widgets.Good) : 0);
			Amount->SetText(FText::Format(UDoEActionComposer::GetComposerText(TEXT("Trade.Amount")), Arguments));
		}
	}
	const FDoEComposerOption ForOption = Composer ? Composer->GetTradeForOption() : Off;
	const EDoETradeFor For = Composer ? Composer->GetTradeFor() : EDoETradeFor::Gold;
	ShowOption(TradeGoldButton, ForOption, bTrading && For == EDoETradeFor::Gold);
	ShowOption(TradeVictoryPointsButton, ForOption, bTrading && For == EDoETradeFor::VictoryPoints);
	if (TradePreviewText)
	{
		const FDoETradePreview Preview = Composer ? Composer->GetTradePreview() : FDoETradePreview();
		FFormatNamedArguments Arguments;
		Arguments.Add(TEXT("Amount"), For == EDoETradeFor::Gold ? Preview.Gold : Preview.VictoryPoints);
		TradePreviewText->SetText(FText::Format(UDoEActionComposer::GetComposerText(
			For == EDoETradeFor::Gold ? TEXT("Trade.Preview.Gold") : TEXT("Trade.Preview.VictoryPoints")), Arguments));
	}
}

bool UDoEActionDiceWidget::AreTradeChoicesShown() const
{
	if (!TradeChoices)
	{
		return false;
	}
	const ESlateVisibility Shown = TradeChoices->GetVisibility();
	return Shown != ESlateVisibility::Collapsed && Shown != ESlateVisibility::Hidden;
}

FText UDoEActionDiceWidget::GetShownTradeAmountText(EDoETradeGood Good) const
{
	for (const FTradeGoodWidgets& Widgets : TradeGoods)
	{
		if (Widgets.Good == Good && this->*Widgets.Amount)
		{
			return (this->*Widgets.Amount)->GetText();
		}
	}
	return FText::GetEmpty();
}

FText UDoEActionDiceWidget::GetShownTradePreview() const
{
	return TradePreviewText ? TradePreviewText->GetText() : FText::GetEmpty();
}

void UDoEActionDiceWidget::HandleFoodDecreaseClicked()
{
	if (ActionComposer)
	{
		ActionComposer->DecreaseTradeGood(EDoETradeGood::Food);
	}
}

void UDoEActionDiceWidget::HandleFoodIncreaseClicked()
{
	if (ActionComposer)
	{
		ActionComposer->IncreaseTradeGood(EDoETradeGood::Food);
	}
}

void UDoEActionDiceWidget::HandleMaterialsDecreaseClicked()
{
	if (ActionComposer)
	{
		ActionComposer->DecreaseTradeGood(EDoETradeGood::Materials);
	}
}

void UDoEActionDiceWidget::HandleMaterialsIncreaseClicked()
{
	if (ActionComposer)
	{
		ActionComposer->IncreaseTradeGood(EDoETradeGood::Materials);
	}
}

void UDoEActionDiceWidget::HandleLuxuriesDecreaseClicked()
{
	if (ActionComposer)
	{
		ActionComposer->DecreaseTradeGood(EDoETradeGood::Luxuries);
	}
}

void UDoEActionDiceWidget::HandleLuxuriesIncreaseClicked()
{
	if (ActionComposer)
	{
		ActionComposer->IncreaseTradeGood(EDoETradeGood::Luxuries);
	}
}

void UDoEActionDiceWidget::HandleTradeGoldClicked()
{
	if (ActionComposer)
	{
		ActionComposer->ChooseTradeFor(EDoETradeFor::Gold);
	}
}

void UDoEActionDiceWidget::HandleTradeVictoryPointsClicked()
{
	if (ActionComposer)
	{
		ActionComposer->ChooseTradeFor(EDoETradeFor::VictoryPoints);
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

void UDoEActionDiceWidget::HandleSellClicked()
{
	HandleActionClicked(EDoEComposedAction::Sell);
}

void UDoEActionDiceWidget::HandlePurchaseClicked()
{
	HandleActionClicked(EDoEComposedAction::Purchase);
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
