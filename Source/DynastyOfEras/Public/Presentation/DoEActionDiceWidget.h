#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "Blueprint/UserWidget.h"
#include "GameplayTagContainer.h"
#include "Presentation/DoEActionComposer.h"
#include "Rules/DoEActionDie.h"
#include "DoEActionDiceWidget.generated.h"

class ADoEBoardView;
class ADoEPlayerState;
class UButton;
class UTextBlock;
class UVerticalBox;
class UWidget;

/**
 * The minimal Action Dice panel (#106): the viewer's own two Action Dice, each with its value (from the ActionDie1/2
 * attributes) and whether it has already paid for an action this Round (State.ActionDie.N.Used). The viewer is the
 * owning player's ADoEPlayerState, never another Player's. The panel follows those values as they change, and shows
 * the current ones as soon as it finds the viewer, so a late or returning player sees them at once. It works as a
 * plain C++ widget; a Widget Blueprint child may lay it out itself by naming Text Blocks "Die1Text" and "Die2Text".
 *
 * Given the local player's action composer (#126), it is also the action panel: each die is a button that chooses it,
 * then come the action buttons (Acquire, Build, Trade, Grow), Confirm, Back and Cancel, and a line with the server's
 * reason for a refused request or why Confirm is off. Each button is on exactly when the composer says so, and an off
 * button's tooltip gives the reason. A Widget Blueprint child may lay these out itself with Buttons named "Die1Button",
 * "Die2Button", "AcquireButton", "BuildButton", "TradeButton", "GrowButton", "SellButton", "ConfirmButton", "BackButton",
 * "CancelButton" and a Text Block named "ReasonText". Below the actions, "DieDownButton" and "DieUpButton" adjust
 * the chosen die by one step and "DieAdjustText" shows its adjusted value and Population cost (#133). A Text Block
 * named "ActionsReasonText" lists why the dice and actions are off (UDoEActionComposer::GetActionsReasonText), and
 * "GrowPreviewText" what a chosen Grow gains, "BuildCostPreviewText" the Materials the tile chosen to Build costs,
 * "SellPreviewText" what a chosen Sell sells and gains. "GrowFoodChoices",
 * shown only while Grow is chosen, holds "GrowFood0Button" to "GrowFood2Button", choosing the Food the Grow spends.
 *
 * Beside the actions, "PurchaseButton" chooses a Black Market Purchase (#121), which spends no die: it is on only while
 * a Purchase is open (the Player's turn, no Purchase yet this Round, the Gold to pay), and its tooltip says why not.
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API UDoEActionDiceWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The value (1-6) Action Die DieIndex (1 or 2) shows; 0 while there is no viewer or for any other die. */
	UFUNCTION(BlueprintPure, Category = "Action Dice")
	int32 GetShownDieValue(int32 DieIndex) const;

	/** Whether Action Die DieIndex (1 or 2) is shown as used this Round. */
	UFUNCTION(BlueprintPure, Category = "Action Dice")
	bool IsShownDieUsed(int32 DieIndex) const;

	/** The text drawn for Action Die DieIndex (1 or 2); empty for any other die. */
	UFUNCTION(BlueprintPure, Category = "Action Dice")
	FText GetDieText(int32 DieIndex) const;

	/** Puts the panel on screen. Roll Gathering (#107) calls this once its scene ends. */
	UFUNCTION(BlueprintCallable, Category = "Action Dice")
	void ShowActionDice();

	/** Takes the panel off screen while it keeps following the dice. Roll Gathering (#107) calls this as its scene starts. */
	UFUNCTION(BlueprintCallable, Category = "Action Dice")
	void HideActionDice();

	UFUNCTION(BlueprintPure, Category = "Action Dice")
	bool AreActionDiceShown() const;

	/**
	 * Hides the panel while View's Roll Gathering plays and shows it once the scene ends (#107). A panel that starts
	 * following in the middle of a game, as on a late join, stays shown.
	 */
	UFUNCTION(BlueprintCallable, Category = "Action Dice")
	void FollowRollGathering(ADoEBoardView* View);

	/** Makes this the panel of Composer's choices; null leaves every action button off. */
	UFUNCTION(BlueprintCallable, Category = "Action Dice")
	void SetActionComposer(UDoEActionComposer* Composer);

	UFUNCTION(BlueprintPure, Category = "Action Dice")
	UDoEActionComposer* GetActionComposer() const { return ActionComposer; }

	/**
	 * The reason line now drawn (UDoEActionComposer::GetReasonText): the server's reason for a refused request, else
	 * why the last board click was refused, else why Confirm is off; empty when none.
	 */
	UFUNCTION(BlueprintPure, Category = "Action Dice")
	FText GetShownReason() const;

	/** Whether the Purchase button is now drawn on (UDoEActionComposer::GetActionOption for Purchase). */
	UFUNCTION(BlueprintPure, Category = "Action Dice|Purchase")
	bool IsPurchaseShownEnabled() const;

	/** Why the Purchase button is now drawn off, as its tooltip gives it; empty while it is on. */
	UFUNCTION(BlueprintPure, Category = "Action Dice|Purchase")
	FText GetShownPurchaseReason() const;

	/** The lines now drawn with why the dice and actions are off (UDoEActionComposer::GetActionsReasonText). */
	UFUNCTION(BlueprintPure, Category = "Action Dice")
	FText GetShownActionsReason() const;

	/** The Grow line now drawn: the Population a chosen Grow gains; empty while Grow is not chosen. */
	UFUNCTION(BlueprintPure, Category = "Action Dice")
	FText GetShownGrowPreview() const;

	/** The Build cost line now drawn: the Materials the chosen tile costs; empty while no tile with a cost is chosen to Build. */
	UFUNCTION(BlueprintPure, Category = "Action Dice")
	FText GetShownBuildCostPreview() const;

	/** Whether the Grow Food choices are shown: only while Grow is the chosen action. */
	UFUNCTION(BlueprintPure, Category = "Action Dice|Grow")
	bool AreGrowFoodChoicesShown() const;

	/** Whether the button choosing Food Food (0-2) for the Grow is now drawn on. */
	UFUNCTION(BlueprintPure, Category = "Action Dice|Grow")
	bool IsGrowFoodChoiceEnabled(int32 Food) const;

	/** Whether the Trade choices (amounts, Gold or Victory Points, preview) are shown: only while Trade is the chosen action. */
	UFUNCTION(BlueprintPure, Category = "Action Dice|Trade")
	bool AreTradeChoicesShown() const;

	/** The amount line now drawn for Good. */
	UFUNCTION(BlueprintPure, Category = "Action Dice|Trade")
	FText GetShownTradeAmountText(EDoETradeGood Good) const;

	/** The die adjustment line now drawn: the chosen die's adjusted value and its Population cost; empty with no die chosen. */
	UFUNCTION(BlueprintPure, Category = "Action Dice|Die Adjustment")
	FText GetShownDieAdjustment() const;

	/** The Trade preview line now drawn: what the chosen goods gain. */
	UFUNCTION(BlueprintPure, Category = "Action Dice|Trade")
	FText GetShownTradePreview() const;

	/** The Korean String Table format for a free die, with {Index} and {Value}. */
	static FText GetFreeDieFormat();

	/** The Korean String Table format for a used die, with {Index} and {Value}. */
	static FText GetUsedDieFormat();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Optional in a Widget Blueprint child; the C++ widget builds its own. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Die1Text;

	/** Optional in a Widget Blueprint child; the C++ widget builds its own. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Die2Text;

	/** Optional in a Widget Blueprint child, as are the other buttons; the C++ widget builds its own around Die1Text. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> Die1Button;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> Die2Button;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> AcquireButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> BuildButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> TradeButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> GrowButton;

	/** Optional in a Widget Blueprint child: chooses Sell (#144). */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> SellButton;

	/** Optional in a Widget Blueprint child: chooses a Black Market Purchase (#121), which spends no die. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> PurchaseButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> ConfirmButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> BackButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> CancelButton;

	/** Optional in a Widget Blueprint child: adjusts the chosen die one step down. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> DieDownButton;

	/** Optional in a Widget Blueprint child: the chosen die's adjusted value and the Population it costs. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DieAdjustText;

	/** Optional in a Widget Blueprint child: adjusts the chosen die one step up. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> DieUpButton;

	/** Optional in a Widget Blueprint child: the reason a request was refused or Confirm is off. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ReasonText;

	/** Optional in a Widget Blueprint child: why the dice and actions are off, one line each. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ActionsReasonText;

	/** Optional in a Widget Blueprint child: the Population a chosen Grow gains. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> GrowPreviewText;

	/** Optional in a Widget Blueprint child: the Grow Food choices, shown only while Grow is chosen. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> GrowFoodChoices;

	/** Optional in a Widget Blueprint child: the Grow spends no Food. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> GrowFood0Button;

	/** Optional in a Widget Blueprint child: the Grow spends 1 Food. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> GrowFood1Button;

	/** Optional in a Widget Blueprint child: the Grow spends 2 Food. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> GrowFood2Button;

	/** Optional in a Widget Blueprint child: the Materials the tile chosen to Build costs. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> BuildCostPreviewText;

	/** Optional in a Widget Blueprint child: the Wares a chosen Sell sells and what it gains. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SellPreviewText;

	/**
	 * Optional in a Widget Blueprint child: the Trade choices, shown only while Trade is chosen. Inside it, per good a
	 * "<Good>DecreaseButton", "<Good>AmountText" and "<Good>IncreaseButton" (Good: Food, Materials, Luxuries),
	 * "TradeGoldButton", "TradeVictoryPointsButton" and "TradePreviewText".
	 */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> TradeChoices;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> FoodDecreaseButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> FoodAmountText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> FoodIncreaseButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> MaterialsDecreaseButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> MaterialsAmountText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> MaterialsIncreaseButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> LuxuriesDecreaseButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LuxuriesAmountText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> LuxuriesIncreaseButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> TradeGoldButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> TradeVictoryPointsButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TradePreviewText;

private:
	/** The Trade widgets of one good. */
	struct FTradeGoodWidgets
	{
		EDoETradeGood Good;
		TObjectPtr<UButton> UDoEActionDiceWidget::* Decrease;
		TObjectPtr<UTextBlock> UDoEActionDiceWidget::* Amount;
		TObjectPtr<UButton> UDoEActionDiceWidget::* Increase;
	};

	static constexpr FTradeGoodWidgets TradeGoods[] = {
		{ EDoETradeGood::Food, &UDoEActionDiceWidget::FoodDecreaseButton, &UDoEActionDiceWidget::FoodAmountText, &UDoEActionDiceWidget::FoodIncreaseButton },
		{ EDoETradeGood::Materials, &UDoEActionDiceWidget::MaterialsDecreaseButton, &UDoEActionDiceWidget::MaterialsAmountText,
			&UDoEActionDiceWidget::MaterialsIncreaseButton },
		{ EDoETradeGood::Luxuries, &UDoEActionDiceWidget::LuxuriesDecreaseButton, &UDoEActionDiceWidget::LuxuriesAmountText,
			&UDoEActionDiceWidget::LuxuriesIncreaseButton } };

	/** The Grow Food buttons, by the Food each chooses. */
	static constexpr TObjectPtr<UButton> UDoEActionDiceWidget::* GrowFoodButtons[] = {
		&UDoEActionDiceWidget::GrowFood0Button, &UDoEActionDiceWidget::GrowFood1Button, &UDoEActionDiceWidget::GrowFood2Button };

	/** Builds the C++ Grow Food choices into Root when no Widget Blueprint lays them out. */
	void BuildDefaultGrowFoodLayout(UVerticalBox& Root);

	/** Reads the composer's Grow Food into its buttons. */
	void RefreshGrowFood();

	UFUNCTION()
	void HandleGrowFood0Clicked();
	UFUNCTION()
	void HandleGrowFood1Clicked();
	UFUNCTION()
	void HandleGrowFood2Clicked();

	/** Builds the C++ Trade choices into Root when no Widget Blueprint lays them out. */
	void BuildDefaultTradeLayout(UVerticalBox& Root);

	/** Reads the composer's Trade into the Trade choices. */
	void RefreshTrade();

	/** Reads the composer's die adjustment into its buttons and line. */
	void RefreshDieAdjustment();

	UFUNCTION()
	void HandleDieDownClicked();
	UFUNCTION()
	void HandleDieUpClicked();

	UFUNCTION()
	void HandleFoodDecreaseClicked();
	UFUNCTION()
	void HandleFoodIncreaseClicked();
	UFUNCTION()
	void HandleMaterialsDecreaseClicked();
	UFUNCTION()
	void HandleMaterialsIncreaseClicked();
	UFUNCTION()
	void HandleLuxuriesDecreaseClicked();
	UFUNCTION()
	void HandleLuxuriesIncreaseClicked();
	UFUNCTION()
	void HandleTradeGoldClicked();
	UFUNCTION()
	void HandleTradeVictoryPointsClicked();

	struct FShownDie
	{
		int32 Value = 0;
		bool bUsed = false;
	};

	/** Finds the viewer's Player and follows their dice; true once following them. */
	bool TryBindViewer();
	void UnbindViewer();

	/** Reads the viewer's dice into the panel. */
	void Refresh();

	/** Builds the C++ layout when no Widget Blueprint lays the panel out. */
	void BuildDefaultLayout();

	/** Reads the composer's choices into the buttons and the reason line. */
	UFUNCTION()
	void RefreshComposer();

	// Clicks, passed on to the composer.
	UFUNCTION()
	void HandleDie1Clicked();
	UFUNCTION()
	void HandleDie2Clicked();
	UFUNCTION()
	void HandleAcquireClicked();
	UFUNCTION()
	void HandleBuildClicked();
	UFUNCTION()
	void HandleTradeClicked();
	UFUNCTION()
	void HandleGrowClicked();
	UFUNCTION()
	void HandleSellClicked();
	UFUNCTION()
	void HandlePurchaseClicked();
	UFUNCTION()
	void HandleConfirmClicked();
	UFUNCTION()
	void HandleBackClicked();
	UFUNCTION()
	void HandleCancelClicked();
	void HandleActionClicked(EDoEComposedAction Action);

	/** The Text Block of each Action Die, Action Die 1 first. */
	static constexpr TObjectPtr<UTextBlock> UDoEActionDiceWidget::* DieTexts[DoE::Rules::ActionDicePerPlayer] = {
		&UDoEActionDiceWidget::Die1Text, &UDoEActionDiceWidget::Die2Text };

	/** The Button of each Action Die, Action Die 1 first. */
	static constexpr TObjectPtr<UButton> UDoEActionDiceWidget::* DieButtons[DoE::Rules::ActionDicePerPlayer] = {
		&UDoEActionDiceWidget::Die1Button, &UDoEActionDiceWidget::Die2Button };

	const FShownDie* FindShownDie(int32 DieIndex) const;
	UTextBlock* GetDieTextBlock(int32 DieIndex) const;

	UPROPERTY()
	TObjectPtr<ADoEPlayerState> Viewer;

	/** The local player's action composer this panel shows and passes clicks to. */
	UPROPERTY()
	TObjectPtr<UDoEActionComposer> ActionComposer;

	/** The board view whose Roll Gathering hides and shows the panel. */
	UPROPERTY()
	TObjectPtr<ADoEBoardView> FollowedView;

	FShownDie ShownActionDice[DoE::Rules::ActionDicePerPlayer];

	TArray<TPair<FGameplayAttribute, FDelegateHandle>> ValueHandles;
	TArray<TPair<FGameplayTag, FDelegateHandle>> UsedHandles;
};
