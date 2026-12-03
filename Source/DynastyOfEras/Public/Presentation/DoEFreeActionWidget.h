#pragma once

#include "CoreMinimal.h"
#include "Presentation/DoEComposerPanelWidget.h"
#include "DoEFreeActionWidget.generated.h"

class UButton;
class UTextBlock;

/**
 * The Free Action panel (#135): shown while the local player's action composer has a Free Action to use
 * (EDoEComposerTask::FreeAction), hidden otherwise. It shows how many Free Actions are left and the seconds the current
 * one has left (each Free Action restarts the turn's TurnDeadline), offers the values 1 to 6 to act with in place of an
 * Action Die (the chosen one stands out), a Decline button, and a notice that a Free Action not used in time is lost.
 * The action, its targets and Confirm are chosen on the Action Dice panel as for an Action Die. A Widget Blueprint child
 * may lay it out itself with Text Blocks named "LeftText", "TimerText" and "TimeoutText" and Buttons named
 * "Value1Button" to "Value6Button" and "DeclineButton".
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API UDoEFreeActionWidget : public UDoEComposerPanelWidget
{
	GENERATED_BODY()

public:
	/** The line now drawn with the Free Actions left; empty while hidden. */
	UFUNCTION(BlueprintPure, Category = "Free Action")
	FText GetShownLeftText() const;

	/** The seconds the current Free Action has left, rounded up; 0 while hidden. */
	UFUNCTION(BlueprintPure, Category = "Free Action")
	int32 GetShownSecondsLeft() const;

	/** The timer line now drawn; empty while hidden. */
	UFUNCTION(BlueprintPure, Category = "Free Action")
	FText GetShownTimerText() const;

	/** The timeout notice drawn. */
	UFUNCTION(BlueprintPure, Category = "Free Action")
	FText GetShownTimeoutNotice() const;

	/** Whether value Value's button (1 to 6) is on. */
	UFUNCTION(BlueprintPure, Category = "Free Action")
	bool IsValueEnabled(int32 Value) const;

	/** The value whose button is drawn as chosen; 0 while none is. */
	UFUNCTION(BlueprintPure, Category = "Free Action")
	int32 GetShownValue() const { return ShownValue; }

	/** Whether the Decline button is on. */
	UFUNCTION(BlueprintPure, Category = "Free Action")
	bool IsDeclineEnabled() const;

	/** A Korean text of the panel's String Table by key, such as "Button.Decline". */
	static FText GetFreeActionText(const TCHAR* Key);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual EDoEComposerTask GetPanelTask() const override { return EDoEComposerTask::FreeAction; }
	virtual void RefreshPanel(bool bShown) override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LeftText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TimerText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TimeoutText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> Value1Button;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> Value2Button;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> Value3Button;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> Value4Button;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> Value5Button;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> Value6Button;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> DeclineButton;

private:
	void BuildDefaultLayout();

	/** The button of value Value (1 to 6); null for another value or when the layout has none. */
	UButton* GetValueButton(int32 Value) const;

	/** Draws the seconds left, when they changed since last drawn. */
	void RefreshTimer();

	UFUNCTION()
	void HandleValue1Clicked();
	UFUNCTION()
	void HandleValue2Clicked();
	UFUNCTION()
	void HandleValue3Clicked();
	UFUNCTION()
	void HandleValue4Clicked();
	UFUNCTION()
	void HandleValue5Clicked();
	UFUNCTION()
	void HandleValue6Clicked();
	UFUNCTION()
	void HandleDeclineClicked();
	void HandleValueClicked(int32 Value);

	int32 ShownValue = 0;

	/** The seconds last drawn on TimerText; -1 before any. */
	int32 DrawnSeconds = -1;
};
