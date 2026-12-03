#pragma once

#include "CoreMinimal.h"
#include "Components/Button.h"
#include "Presentation/DoEComposerPanelWidget.h"
#include "DoEWareKeepWidget.generated.h"

class UHorizontalBox;
class UTextBlock;

/** A button of the Ware keep and Sell kind panels: it says which Ware kind it stands for when clicked. */
UCLASS(NotBlueprintable)
class DYNASTYOFERAS_API UDoEWareKeepButton : public UButton
{
	GENERATED_BODY()

public:
	DECLARE_DELEGATE_OneParam(FOnWareTypeClicked, FName);

	void SetWareType(FName InWareType);
	FName GetWareType() const { return WareType; }

	FOnWareTypeClicked OnWareTypeClicked;

private:
	UFUNCTION()
	void HandleClicked();

	FName WareType;
};

/**
 * The Ware keep panel (#143): shown while a Ship's Build in the local player's action composer takes a Storehouse
 * Sector that overflows the Stockpile (UDoEActionComposer::NeedsKeptWareTypes), hidden otherwise. It lists the held
 * and incoming Ware kinds together, one button each that keeps the kind or lets it go, shows the kinds that would be
 * dropped for nothing, and has a Confirm button and a line with why Confirm is off. A Widget Blueprint child may lay it
 * out itself with Text Blocks named "TitleText", "DroppedText" and "ReasonText", a Horizontal Box named "ChoiceBox"
 * (filled with the buttons) and a Button named "ConfirmButton".
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API UDoEWareKeepWidget : public UDoEComposerPanelWidget
{
	GENERATED_BODY()

public:
	/** Whether the panel is on screen: while the composer asks for the Ware kinds to keep. */
	UFUNCTION(BlueprintPure, Category = "Ware Keep")
	bool IsKeepShown() const { return IsPanelShown(); }

	/** The title drawn. */
	UFUNCTION(BlueprintPure, Category = "Ware Keep")
	FText GetShownTitle() const;

	/** How many Ware kind buttons are drawn. */
	UFUNCTION(BlueprintPure, Category = "Ware Keep")
	int32 GetShownChoiceCount() const { return ChoiceButtons.Num(); }

	/** The label of the Index-th Ware kind button (0 for the first); empty for any other Index. */
	UFUNCTION(BlueprintPure, Category = "Ware Keep")
	FText GetShownChoiceLabel(int32 Index) const;

	/** Whether the Index-th Ware kind button is drawn as kept. */
	UFUNCTION(BlueprintPure, Category = "Ware Keep")
	bool IsChoiceShownKept(int32 Index) const;

	/** Clicks the Index-th Ware kind button, as the Player would. */
	UFUNCTION(BlueprintCallable, Category = "Ware Keep")
	void ClickChoice(int32 Index);

	/** The line of Ware kinds that would be dropped; empty until three are kept. */
	UFUNCTION(BlueprintPure, Category = "Ware Keep")
	FText GetShownDropped() const;

	/** The reason line now drawn. */
	UFUNCTION(BlueprintPure, Category = "Ware Keep")
	FText GetShownReason() const;

	/** Whether the Confirm button is on. */
	UFUNCTION(BlueprintPure, Category = "Ware Keep")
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
	TObjectPtr<UTextBlock> DroppedText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> ConfirmButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ReasonText;

private:
	void BuildDefaultLayout();

	/** Remakes the Ware kind buttons when the listed kinds change; otherwise only redraws them. */
	void RefreshChoices(const TArray<FDoEWareKeepChoice>& Choices);

	void HandleWareTypeClicked(FName WareType);

	UPROPERTY()
	TArray<TObjectPtr<UDoEWareKeepButton>> ChoiceButtons;
};
