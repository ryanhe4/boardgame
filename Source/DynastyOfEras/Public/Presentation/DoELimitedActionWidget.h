#pragma once

#include "CoreMinimal.h"
#include "Presentation/DoEComposerPanelWidget.h"
#include "DoELimitedActionWidget.generated.h"

class UButton;
class UTextBlock;

/**
 * The limited action panel (#176, ADR-0010): shown while the local player's turn holds a limited action (a Build
 * Effect's limited Acquire), beside the Action Dice and Free Action panels, so the Player takes the pending actions in
 * the order they like. Take chooses the next limited action in the action composer (each click the one after, round
 * the list), whose targets the Market or the Territory then highlights; the targets and Confirm are chosen as for any
 * Acquire or Build, and a limited Build's Tile Value with the panel's Tile Value buttons (#177). Decline drops the chosen
 * one. A Widget Blueprint child may lay it out itself with a Text Block named "PendingText" and Buttons named
 * "TakeButton", "DeclineButton" and "TileValue1Button" to "TileValue6Button".
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API UDoELimitedActionWidget : public UDoEComposerPanelWidget
{
	GENERATED_BODY()

public:
	/** The line now drawn with the limited actions waiting; empty while hidden. */
	UFUNCTION(BlueprintPure, Category = "Limited Action")
	FText GetShownPendingText() const;

	/** Whether the Take button is on. */
	UFUNCTION(BlueprintPure, Category = "Limited Action")
	bool IsTakeEnabled() const;

	/** Whether the Decline button is on. */
	UFUNCTION(BlueprintPure, Category = "Limited Action")
	bool IsDeclineEnabled() const;

	/** Take's click: chooses the limited action after the chosen one (the first when none is), round the list. */
	UFUNCTION(BlueprintCallable, Category = "Limited Action")
	void ClickTake();

	/** Decline's click: declines the chosen limited action. */
	UFUNCTION(BlueprintCallable, Category = "Limited Action")
	void ClickDecline();

	/** Whether Tile Value Value's button (1 to 6) is on: while a limited Build is taken up. */
	UFUNCTION(BlueprintPure, Category = "Limited Action")
	bool IsTileValueEnabled(int32 Value) const;

	/** Tile Value Value's click (1 to 6): chooses the Tile Value of the limited Build taken up. */
	UFUNCTION(BlueprintCallable, Category = "Limited Action")
	void ClickTileValue(int32 Value);

	/** A Korean text of the panel's String Table by key, such as "Button.Take". */
	static FText GetLimitedActionText(const TCHAR* Key);

protected:
	virtual void NativeOnInitialized() override;
	virtual EDoEComposerTask GetPanelTask() const override { return EDoEComposerTask::ActionDie; }
	virtual bool ShouldShowPanel() const override;
	virtual void RefreshPanel(bool bShown) override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> PendingText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> TakeButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> DeclineButton;

	/** A limited Build's Tile Value buttons, 1 to 6. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> TileValue1Button;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> TileValue2Button;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> TileValue3Button;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> TileValue4Button;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> TileValue5Button;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> TileValue6Button;

private:
	void BuildDefaultLayout();

	/** The button of Tile Value Value (1 to 6); null for another value or when the layout has none. */
	UButton* GetTileValueButton(int32 Value) const;

	UFUNCTION()
	void HandleTileValue1Clicked() { ClickTileValue(1); }
	UFUNCTION()
	void HandleTileValue2Clicked() { ClickTileValue(2); }
	UFUNCTION()
	void HandleTileValue3Clicked() { ClickTileValue(3); }
	UFUNCTION()
	void HandleTileValue4Clicked() { ClickTileValue(4); }
	UFUNCTION()
	void HandleTileValue5Clicked() { ClickTileValue(5); }
	UFUNCTION()
	void HandleTileValue6Clicked() { ClickTileValue(6); }

	/** The limited action Take chooses next: the one after the chosen one, round the list; 0 when none waits. */
	int32 GetNextPlace() const;
};
