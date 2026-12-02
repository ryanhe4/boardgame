#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GAS/DoEActionTargetData.h"
#include "DoEGoldenAgeChoiceWidget.generated.h"

class UButton;
class UDoEActionComposer;
class UTextBlock;

/**
 * The Golden Age choice panel (#134): shown while the local player's action composer waits for the reward of a rolled
 * Golden Age (EDoEComposerTask::GoldenAge), hidden otherwise. It offers 2 Gold and a Bonus Lap turn, says that a choice
 * not made in time takes the Gold, and has a Confirm button and a line with why Confirm is off or the server's reason
 * for a refused claim. A Widget Blueprint child may lay it out itself with Text Blocks named "TitleText", "TimeoutText"
 * and "ReasonText" and Buttons named "GoldButton", "BonusLapButton" and "ConfirmButton".
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API UDoEGoldenAgeChoiceWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Makes this the panel of Composer's Golden Age choice; null hides it. */
	UFUNCTION(BlueprintCallable, Category = "Golden Age")
	void SetActionComposer(UDoEActionComposer* Composer);

	/** Whether the panel is on screen: while a Golden Age waits for the local Player's choice. */
	UFUNCTION(BlueprintPure, Category = "Golden Age")
	bool IsChoiceShown() const;

	/** The title drawn. */
	UFUNCTION(BlueprintPure, Category = "Golden Age")
	FText GetShownTitle() const;

	/** The timeout notice drawn. */
	UFUNCTION(BlueprintPure, Category = "Golden Age")
	FText GetShownTimeoutNotice() const;

	/** Whether Choice's button is on. */
	UFUNCTION(BlueprintPure, Category = "Golden Age")
	bool IsChoiceEnabled(EDoEGoldenAgeChoice Choice) const;

	/** The reason line now drawn: the server's reason for a refused claim, else why Confirm is off. */
	UFUNCTION(BlueprintPure, Category = "Golden Age")
	FText GetShownReason() const;

	/** The Korean label of a choice's button, from the panel's String Table; empty for None. */
	UFUNCTION(BlueprintPure, Category = "Golden Age")
	static FText GetChoiceLabel(EDoEGoldenAgeChoice Choice);

	/** A Korean text of the panel's String Table by key, such as "TimeoutNotice". */
	static FText GetGoldenAgeText(const TCHAR* Key);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TimeoutText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ReasonText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> GoldButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> BonusLapButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> ConfirmButton;

private:
	void BuildDefaultLayout();
	void BindButtons();

	/** The button of Choice; null for None or when the layout has none. */
	UButton* GetChoiceButton(EDoEGoldenAgeChoice Choice) const;

	/** Reads the composer's Golden Age choice into the panel. */
	UFUNCTION()
	void RefreshComposer();

	UFUNCTION()
	void HandleGoldClicked();
	UFUNCTION()
	void HandleBonusLapClicked();
	UFUNCTION()
	void HandleConfirmClicked();

	UPROPERTY()
	TObjectPtr<UDoEActionComposer> ActionComposer;
};
