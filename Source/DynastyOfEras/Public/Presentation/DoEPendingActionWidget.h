#pragma once

#include "CoreMinimal.h"
#include "Presentation/DoEComposerPanelWidget.h"
#include "DoEPendingActionWidget.generated.h"

class UButton;
class UTextBlock;

/**
 * The pending action panel (#176, ADR-0010): shown while the local player's turn holds pending actions (Free Actions and
 * limited actions a Build Effect left, EDoEComposerTask::PendingAction), so the Player takes them in the order they like.
 * It says how many wait and which is current; Next makes the one after the current one current (round the list), whose
 * value (a Free Action's, on the Free Action panel) or targets (on the Market or the Territory) are then chosen as for
 * any action, and a limited Build's Tile Value with the panel's Tile Value buttons (#177). Decline drops the current one.
 * A Widget Blueprint child may lay it out itself with a Text Block named "PendingText" and Buttons named "NextButton",
 * "DeclineButton" and "TileValue1Button" to "TileValue6Button".
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API UDoEPendingActionWidget : public UDoEComposerPanelWidget
{
	GENERATED_BODY()

public:
	/** The line now drawn with the pending actions waiting and the current one; empty while hidden. */
	UFUNCTION(BlueprintPure, Category = "Pending Action")
	FText GetShownPendingText() const;

	/** Whether the Next button is on: while another pending action than the current one waits. */
	UFUNCTION(BlueprintPure, Category = "Pending Action")
	bool IsNextEnabled() const;

	/** Whether the Decline button is on. */
	UFUNCTION(BlueprintPure, Category = "Pending Action")
	bool IsDeclineEnabled() const;

	/** Next's click: makes the pending action after the current one current, round the list. */
	UFUNCTION(BlueprintCallable, Category = "Pending Action")
	void ClickNext();

	/** Decline's click: declines the current pending action. */
	UFUNCTION(BlueprintCallable, Category = "Pending Action")
	void ClickDecline();

	/** Whether Tile Value Value's button (1 to 6) is on: while a limited Build is current. */
	UFUNCTION(BlueprintPure, Category = "Pending Action")
	bool IsTileValueEnabled(int32 Value) const;

	/** Tile Value Value's click (1 to 6): chooses the Tile Value of the current limited Build. */
	UFUNCTION(BlueprintCallable, Category = "Pending Action")
	void ClickTileValue(int32 Value);

	/** A Korean text of the panel's String Table by key, such as "Button.Next". */
	static FText GetPendingActionText(const TCHAR* Key);

protected:
	virtual void NativeOnInitialized() override;
	virtual EDoEComposerTask GetPanelTask() const override { return EDoEComposerTask::PendingAction; }
	virtual void RefreshPanel(bool bShown) override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> PendingText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> NextButton;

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

	/** The pending action Next makes current: the one after the current one, round the list; 0 when none other waits. */
	int32 GetNextPlace() const;
};
