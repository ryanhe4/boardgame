#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DoEResultWidget.generated.h"

class ADoEGameState;
class UButton;
class UGridPanel;
class UTextBlock;

DECLARE_MULTICAST_DELEGATE(FDoEOnQuitRequested);

/**
 * The result screen (#14): once the game is over, a table with one line per Player from the best place down, showing
 * their place, Victory Points by source and the two tie-breaks (City Completions, then Gold), and a button that quits the game.
 * It shows ADoEGameState::GetFinalResults and decides nothing itself. It works as a plain C++ widget; a Widget Blueprint
 * child may lay it out itself by naming the parts below. Its root is hidden until the game is over, so leave it visible there.
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API UDoEResultWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Whether the results are on screen: once the game is over. */
	UFUNCTION(BlueprintPure, Category = "Result")
	bool IsResultShown() const;

	/** The line that names the winner, or every winner of a shared win. */
	UFUNCTION(BlueprintPure, Category = "Result")
	FText GetWinnerText() const;

	/** The texts of one row of the table, left to right: row 0 is the header, row 1 the first Player's. Empty for no such row. */
	UFUNCTION(BlueprintPure, Category = "Result")
	TArray<FText> GetShownRow(int32 Row) const;

	/** What a click on the quit button does: reports it on OnQuitRequested. */
	UFUNCTION(BlueprintCallable, Category = "Result")
	void ClickQuit();

	/** The player asked to quit the game. The owning ADoEPlayerController listens and quits. */
	FDoEOnQuitRequested OnQuitRequested;

	/** Text Key of the result screen's String Table. */
	static FText GetResultText(const TCHAR* Key);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Optional in a Widget Blueprint child; the C++ widget builds its own. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> WinnerText;

	/** The table; its rows are filled in when the game ends. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UGridPanel> ResultGrid;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> QuitButton;

private:
	void BuildDefaultLayout();

	/** Follows the GameState, once there is one, and shows its results if the game is already over. */
	void BindGameState();

	/** Shows the results if the game is over, and nothing until then. */
	UFUNCTION()
	void Refresh();

	void AddRow(int32 Row, TConstArrayView<FText> Cells);

	UPROPERTY()
	TObjectPtr<ADoEGameState> GameState;
};
