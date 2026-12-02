#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DoEFreeActionWidget.generated.h"

class UButton;
class UDoEActionComposer;
class UTextBlock;

/**
 * The Free Action panel (#135): shown while the local player's action composer has a Free Action to use
 * (EDoEComposerTask::FreeAction), hidden otherwise. It shows how many Free Actions are left, offers the values 1 to 6
 * to act with in place of an Action Die (the chosen one stands out), a Decline button, and a notice that a Free Action
 * not used in time is lost; the HUD's turn timer counts each Free Action's own time. The action, its targets and
 * Confirm are chosen on the Action Dice panel as for an Action Die. A Widget Blueprint child may lay it out itself with
 * Text Blocks named "LeftText" and "TimeoutText" and Buttons named "Value1Button" to "Value6Button" and "DeclineButton".
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API UDoEFreeActionWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Makes this the panel of Composer's Free Action; null hides it. */
	UFUNCTION(BlueprintCallable, Category = "Free Action")
	void SetActionComposer(UDoEActionComposer* Composer);

	/** Whether the panel is on screen: while the local Player has a Free Action to use. */
	UFUNCTION(BlueprintPure, Category = "Free Action")
	bool IsPanelShown() const;

	/** The line now drawn with the Free Actions left; empty while hidden. */
	UFUNCTION(BlueprintPure, Category = "Free Action")
	FText GetShownLeftText() const;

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

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LeftText;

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
	void BindButtons();

	/** The button of value Value (1 to 6); null for another value or when the layout has none. */
	UButton* GetValueButton(int32 Value) const;

	/** Reads the composer's Free Action into the panel. */
	UFUNCTION()
	void RefreshComposer();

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

	UPROPERTY()
	TObjectPtr<UDoEActionComposer> ActionComposer;

	int32 ShownValue = 0;
};
