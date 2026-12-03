#pragma once

#include "CoreMinimal.h"
#include "Presentation/DoEComposerPanelWidget.h"
#include "DoESellKindWidget.generated.h"

class UDoEWareKeepButton;
class UHorizontalBox;
class UTextBlock;

/**
 * The Sell kind panel (#144): shown while a Sell in the local player's action composer matches two held Ware kinds
 * (UDoEActionComposer::NeedsSoldWareKind), hidden otherwise. It lists each matching kind, one button each with its count
 * and what selling it gains, which chooses that kind to sell, and has a Confirm button and a line with why Confirm is
 * off. A Widget Blueprint child may lay it out itself with Text Blocks named "TitleText" and "ReasonText", a Horizontal
 * Box named "ChoiceBox" (filled with the buttons) and a Button named "ConfirmButton".
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API UDoESellKindWidget : public UDoEComposerPanelWidget
{
	GENERATED_BODY()

public:
	/** Whether the panel is on screen: while the composer asks for the Ware kind to sell. */
	UFUNCTION(BlueprintPure, Category = "Sell Kind")
	bool IsKindShown() const { return IsPanelShown(); }

	/** The title drawn. */
	UFUNCTION(BlueprintPure, Category = "Sell Kind")
	FText GetShownTitle() const;

	/** How many Ware kind buttons are drawn. */
	UFUNCTION(BlueprintPure, Category = "Sell Kind")
	int32 GetShownChoiceCount() const { return ChoiceButtons.Num(); }

	/** The label of the Index-th Ware kind button (0 for the first); empty for any other Index. */
	UFUNCTION(BlueprintPure, Category = "Sell Kind")
	FText GetShownChoiceLabel(int32 Index) const;

	/** Whether the Index-th Ware kind button is drawn as the kind to sell. */
	UFUNCTION(BlueprintPure, Category = "Sell Kind")
	bool IsChoiceShownChosen(int32 Index) const;

	/** Clicks the Index-th Ware kind button, as the Player would. */
	UFUNCTION(BlueprintCallable, Category = "Sell Kind")
	void ClickChoice(int32 Index);

	/** The reason line now drawn. */
	UFUNCTION(BlueprintPure, Category = "Sell Kind")
	FText GetShownReason() const;

	/** Whether the Confirm button is on. */
	UFUNCTION(BlueprintPure, Category = "Sell Kind")
	bool IsConfirmEnabled() const;

protected:
	virtual void NativeOnInitialized() override;
	virtual EDoEComposerTask GetPanelTask() const override { return EDoEComposerTask::None; }
	virtual bool ShouldShowPanel() const override;
	virtual void RefreshPanel(bool bShown) override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> ChoiceBox;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> ConfirmButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ReasonText;

private:
	void BuildDefaultLayout();

	/** Remakes the Ware kind buttons when the listed kinds change; otherwise only redraws them. */
	void RefreshChoices(const TArray<FDoESellKindChoice>& Choices);

	void HandleWareTypeClicked(FName WareType);

	/** A Ware kind button (the keep panel's: it says which kind it stands for when clicked). */
	UPROPERTY()
	TArray<TObjectPtr<UDoEWareKeepButton>> ChoiceButtons;
};
