#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "Blueprint/UserWidget.h"
#include "GameplayTagContainer.h"
#include "Rules/DoEActionDie.h"
#include "DoEActionDiceWidget.generated.h"

class ADoEBoardView;
class ADoEPlayerState;
class UTextBlock;
class UVerticalBox;

/**
 * The minimal Action Dice panel (#106): the viewer's own two Action Dice, each with its value (from the ActionDie1/2
 * attributes) and whether it has already paid for an action this Round (State.ActionDie.N.Used). The viewer is the
 * owning player's ADoEPlayerState, never another Player's. The panel follows those values as they change, and shows
 * the current ones as soon as it finds the viewer, so a late or returning player sees them at once. It works as a
 * plain C++ widget; a Widget Blueprint child may lay it out itself by naming Text Blocks "Die1Text" and "Die2Text".
 * Choosing a die to act with (#13) builds on this panel.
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

private:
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

	/** The Text Block of each Action Die, Action Die 1 first. */
	static constexpr TObjectPtr<UTextBlock> UDoEActionDiceWidget::* DieTexts[DoE::Rules::ActionDicePerPlayer] = {
		&UDoEActionDiceWidget::Die1Text, &UDoEActionDiceWidget::Die2Text };

	const FShownDie* FindShownDie(int32 DieIndex) const;
	UTextBlock* GetDieTextBlock(int32 DieIndex) const;

	UPROPERTY()
	TObjectPtr<ADoEPlayerState> Viewer;

	/** The board view whose Roll Gathering hides and shows the panel. */
	UPROPERTY()
	TObjectPtr<ADoEBoardView> FollowedView;

	FShownDie ShownActionDice[DoE::Rules::ActionDicePerPlayer];

	TArray<TPair<FGameplayAttribute, FDelegateHandle>> ValueHandles;
	TArray<TPair<FGameplayTag, FDelegateHandle>> UsedHandles;
};
