#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GAS/DoEActionTargetData.h"
#include "DoEGreatPersonChoiceWidget.generated.h"

class UButton;
class UDoEActionComposer;
class UTextBlock;

/**
 * The Great Person choice panel (#130): shown while the local player's action composer has a Great Person to choose
 * for (EDoEComposerTask::GreatPerson), hidden otherwise. It names the Great Person and how many wait, offers Gold,
 * Population, Pantheon and Use Now (each on exactly when the composer says so, an off one's tooltip giving the reason),
 * says that a choice not made in time takes Gold, and has a Confirm button and a line with the server's reason for a
 * refused choice. A Widget Blueprint child may lay it out itself with Text Blocks named "TitleText", "LeftText",
 * "TimeoutText" and "ReasonText" and Buttons named "GoldButton", "PopulationButton", "PantheonButton", "UseNowButton"
 * and "ConfirmButton".
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API UDoEGreatPersonChoiceWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Makes this the panel of Composer's Great Person choice; null hides it. */
	UFUNCTION(BlueprintCallable, Category = "Great Person")
	void SetActionComposer(UDoEActionComposer* Composer);

	/** Whether the panel is on screen: while a Great Person waits for the local Player's choice. */
	UFUNCTION(BlueprintPure, Category = "Great Person")
	bool IsChoiceShown() const;

	/** The title now drawn, naming the Great Person; empty while none waits. */
	UFUNCTION(BlueprintPure, Category = "Great Person")
	FText GetShownTitle() const;

	/** The timeout notice drawn. */
	UFUNCTION(BlueprintPure, Category = "Great Person")
	FText GetShownTimeoutNotice() const;

	/** Whether Choice's button is on. */
	UFUNCTION(BlueprintPure, Category = "Great Person")
	bool IsChoiceEnabled(EDoEGreatPersonChoice Choice) const;

	/** Why Choice's button is off (its tooltip); empty when it is on. */
	UFUNCTION(BlueprintPure, Category = "Great Person")
	FText GetShownChoiceReason(EDoEGreatPersonChoice Choice) const;

	/** The reason line now drawn: the server's reason for a refused choice, else why Confirm is off. */
	UFUNCTION(BlueprintPure, Category = "Great Person")
	FText GetShownReason() const;

	/** The Korean label of a choice's button, from the panel's String Table; empty for None. */
	UFUNCTION(BlueprintPure, Category = "Great Person")
	static FText GetChoiceLabel(EDoEGreatPersonChoice Choice);

	/** A Korean text of the panel's String Table by key, such as "TimeoutNotice". */
	static FText GetGreatPersonText(const TCHAR* Key);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LeftText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TimeoutText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ReasonText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> GoldButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> PopulationButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> PantheonButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> UseNowButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> ConfirmButton;

private:
	void BuildDefaultLayout();
	void BindButtons();

	/** The button of Choice; null for None or when the layout has none. */
	UButton* GetChoiceButton(EDoEGreatPersonChoice Choice) const;

	/** Reads the composer's Great Person choice into the panel. */
	UFUNCTION()
	void RefreshComposer();

	UFUNCTION()
	void HandleGoldClicked();
	UFUNCTION()
	void HandlePopulationClicked();
	UFUNCTION()
	void HandlePantheonClicked();
	UFUNCTION()
	void HandleUseNowClicked();
	UFUNCTION()
	void HandleConfirmClicked();
	void HandleChoiceClicked(EDoEGreatPersonChoice Choice);

	UPROPERTY()
	TObjectPtr<UDoEActionComposer> ActionComposer;
};
