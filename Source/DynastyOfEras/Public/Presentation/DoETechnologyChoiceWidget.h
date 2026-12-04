#pragma once

#include "CoreMinimal.h"
#include "Components/Button.h"
#include "Presentation/DoEComposerPanelWidget.h"
#include "DoETechnologyChoiceWidget.generated.h"

class UHorizontalBox;
class UTextBlock;

DECLARE_DELEGATE_OneParam(FDoEOnTechnologyButtonClicked, FName /*TechnologyId*/);

/** One Technology in the UDoETechnologyChoiceWidget: a button that reports its Technology's id when clicked. */
UCLASS()
class DYNASTYOFERAS_API UDoETechnologyButton : public UButton
{
	GENERATED_BODY()

public:
	void SetTechnology(FName InTechnologyId);
	FName GetTechnology() const { return TechnologyId; }

	FDoEOnTechnologyButtonClicked OnTechnologyClicked;

private:
	UFUNCTION()
	void HandleClicked();

	FName TechnologyId;
};

/**
 * The Technology choice panel (#167, after the Great Person panel): shown while the local player's action composer has a
 * Technology to choose (EDoEComposerTask::Technology), hidden otherwise. It says how many wait, offers one button per
 * Technology the composer shows (each on exactly when the composer says so, an off one's tooltip giving the reason, such
 * as a prerequisite not learned), says that a choice not made in time learns one at random, and has a Confirm button and
 * a line with the server's reason for a refused choice. A Widget Blueprint child may lay it out itself with Text Blocks
 * named "TitleText", "TimeoutText" and "ReasonText", a Horizontal Box named "TechnologyBox" for the buttons and a Button
 * named "ConfirmButton".
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API UDoETechnologyChoiceWidget : public UDoEComposerPanelWidget
{
	GENERATED_BODY()

public:
	/** Whether the panel is on screen: while a Technology waits for the local Player's choice. */
	UFUNCTION(BlueprintPure, Category = "Technology")
	bool IsChoiceShown() const { return IsPanelShown(); }

	/** The Technologies a button is drawn for, in order. */
	UFUNCTION(BlueprintPure, Category = "Technology")
	TArray<FName> GetShownTechnologies() const;

	/** Whether TechnologyId's button is on; false when none is drawn for it. */
	UFUNCTION(BlueprintPure, Category = "Technology")
	bool IsTechnologyEnabled(FName TechnologyId) const;

	/** Why TechnologyId's button is off (its tooltip); empty when it is on or not drawn. */
	UFUNCTION(BlueprintPure, Category = "Technology")
	FText GetShownTechnologyReason(FName TechnologyId) const;

	/** The title now drawn, with how many Technologies wait; empty while none does. */
	UFUNCTION(BlueprintPure, Category = "Technology")
	FText GetShownTitle() const;

	/** The timeout notice drawn. */
	UFUNCTION(BlueprintPure, Category = "Technology")
	FText GetShownTimeoutNotice() const;

	/** The reason line now drawn: the server's reason for a refused choice, else why Confirm is off. */
	UFUNCTION(BlueprintPure, Category = "Technology")
	FText GetShownReason() const;

	/** What a click on TechnologyId's button does: chooses it in the composer. */
	UFUNCTION(BlueprintCallable, Category = "Technology")
	void ClickTechnology(FName TechnologyId);

	/** What a click on Confirm does: sends the composer's request. */
	UFUNCTION(BlueprintCallable, Category = "Technology")
	void ClickConfirm() { HandleConfirmClicked(); }

	/** A Korean text of the panel's String Table by key, such as "TimeoutNotice". */
	static FText GetTechnologyText(const TCHAR* Key);

protected:
	virtual void NativeOnInitialized() override;
	virtual EDoEComposerTask GetPanelTask() const override { return EDoEComposerTask::Technology; }
	virtual void RefreshPanel(bool bShown) override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> TechnologyBox;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TimeoutText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ReasonText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> ConfirmButton;

private:
	void BuildDefaultLayout();

	/** The button drawn for TechnologyId; null when there is none. */
	UDoETechnologyButton* FindTechnologyButton(FName TechnologyId) const;

	/** Makes one button per Technology in Shown, in order, unless they are already drawn. */
	void RebuildTechnologyButtons(const TArray<FName>& Shown);

	UPROPERTY()
	TArray<TObjectPtr<UDoETechnologyButton>> TechnologyButtons;
};
