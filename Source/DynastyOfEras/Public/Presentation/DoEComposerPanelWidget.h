#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Presentation/DoEActionComposer.h"
#include "DoEComposerPanelWidget.generated.h"

class UButton;
class UHorizontalBox;
class UTextBlock;
class UVerticalBox;
class UWidgetTree;

namespace DoE::Presentation
{
	/** A button holding the text Label, added to the end of Box. */
	DYNASTYOFERAS_API UButton* AddTextButton(UWidgetTree& Tree, UHorizontalBox& Box, const FText& Label);

	/** Binds each button there is (a Widget Blueprint may leave some out) to Owner's UFUNCTION of the paired name. */
	DYNASTYOFERAS_API void BindClicks(UObject& Owner, TConstArrayView<TPair<UButton*, FName>> Bindings);

	/** Draws Option on Button: on or off, the reason as its tooltip, and a chosen one standing out. Does nothing without a button. */
	DYNASTYOFERAS_API void ShowOption(UButton* Button, const FDoEComposerOption& Option, bool bChosen = false);

	/**
	 * Builds the frame of a widget without a Widget Blueprint layout as Tree's root (a dark box, centered across the
	 * screen, at the screen's middle or TopPadding from its top) and returns the column to add the widget's rows to.
	 */
	DYNASTYOFERAS_API UVerticalBox* BuildFrame(UWidgetTree& Tree, bool bCentered, float TopPadding = 0.f);

	/** Text Key of String Table TableId, which is read on first use from CsvPath (relative to the project's Content folder). */
	DYNASTYOFERAS_API FText FromStringTableFile(FName TableId, const TCHAR* CsvPath, const TCHAR* Key);
}

/**
 * The C++ base of a panel that shows one task of the local player's action composer (#126), such as the Great Person,
 * Golden Age or Free Action panel: it follows the composer (SetActionComposer), redraws on its OnChanged, is on screen
 * only while the composer's task is the panel's own (GetPanelTask), and helps a panel without a Widget Blueprint
 * layout build its own framed column. A Confirm button and reason line, for a panel that has them, are drawn here too.
 */
UCLASS(Abstract)
class DYNASTYOFERAS_API UDoEComposerPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Makes this the panel of Composer's task; null hides it. */
	UFUNCTION(BlueprintCallable, Category = "Action Composer")
	void SetActionComposer(UDoEActionComposer* Composer);

	UFUNCTION(BlueprintPure, Category = "Action Composer")
	UDoEActionComposer* GetActionComposer() const { return ActionComposer; }

	/** Whether the panel is on screen: while the composer's task is the panel's own. */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	bool IsPanelShown() const;

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** The composer task during which the panel is on screen. */
	virtual EDoEComposerTask GetPanelTask() const PURE_VIRTUAL(UDoEComposerPanelWidget::GetPanelTask, return EDoEComposerTask::None;);

	/** Whether the panel is on screen now: by default while the composer's task is the panel's own (GetPanelTask). */
	virtual bool ShouldShowPanel() const;

	/** Reads the composer into the panel; the base has already shown or hidden it. Shown says which. */
	virtual void RefreshPanel(bool bShown) PURE_VIRTUAL(UDoEComposerPanelWidget::RefreshPanel, );

	/** Builds the frame a panel without a Widget Blueprint layout sits in (DoE::Presentation::BuildFrame). */
	UVerticalBox* BuildDefaultFrame(bool bCentered, float TopPadding = 0.f);

	/** Adds a new row to Column for buttons, with the panels' spacing. */
	UHorizontalBox* AddButtonRow(UVerticalBox& Column);

	/** Adds a new line of text to Column, with the panels' spacing. */
	UTextBlock* AddTextLine(UVerticalBox& Column);

	/** Draws the composer's Confirm on ConfirmButton and the composer's reason line on ReasonText, either of which may be null. */
	void RefreshConfirm(UButton* ConfirmButton, UTextBlock* ReasonText, bool bShown) const;

	/** A Confirm button's click: sends the composer's request. */
	UFUNCTION()
	void HandleConfirmClicked();

	/** Shows the panel while ShouldShowPanel, then redraws it (RefreshPanel). */
	UFUNCTION()
	void RefreshComposer();

	/** The local player's action composer this panel shows and passes clicks to. */
	UPROPERTY()
	TObjectPtr<UDoEActionComposer> ActionComposer;
};
