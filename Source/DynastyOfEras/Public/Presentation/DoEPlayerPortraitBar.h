#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "DoEPlayerPortraitBar.generated.h"

class ADoEBoardView;
class ADoEGameState;
class ADoEPlayerState;
class UHorizontalBox;

DECLARE_DELEGATE_OneParam(FDoEOnPortraitClicked, ADoEPlayerState* /*Player*/);

/** One Player's portrait in the ADoEPlayerPortraitBar: a button that reports its Player when clicked. */
UCLASS()
class DYNASTYOFERAS_API UDoEPlayerPortraitButton : public UButton
{
	GENERATED_BODY()

public:
	void SetPlayer(ADoEPlayerState* InPlayer);
	ADoEPlayerState* GetPlayer() const { return Player; }

	FDoEOnPortraitClicked OnPortraitClicked;

private:
	UFUNCTION()
	void HandleClicked();

	UPROPERTY()
	TObjectPtr<ADoEPlayerState> Player;
};

/**
 * The row of Player portraits along the top of the screen (#11), one per Player in play order. Clicking a portrait
 * moves the owning ADoEPlayerController's board camera to that Player's Territory. Until portrait art exists, a
 * portrait is the Player's name, with their Military, which every Player may see (#159). The portrait of the Player whose turn it is is marked (#128). It works as a plain C++ widget; a Widget Blueprint child may lay it out itself by
 * naming a Horizontal Box "PortraitBox".
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API UDoEPlayerPortraitBar : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The portraits drawn, in play order. */
	UFUNCTION(BlueprintPure, Category = "Portraits")
	TArray<ADoEPlayerState*> GetPortraitPlayers() const;

	/** The Player whose portrait is marked as taking the current turn; null while no turn runs (as in a Roll Gathering). */
	UFUNCTION(BlueprintPure, Category = "Portraits")
	ADoEPlayerState* GetTurnPortraitPlayer() const { return TurnPlayer; }

	/** The text drawn on Player's portrait: their name, marked while it is their turn, and their Military; empty if Player has no portrait. */
	UFUNCTION(BlueprintPure, Category = "Portraits")
	FText GetPortraitText(ADoEPlayerState* Player) const;

	/**
	 * Player's Stockpile as their portrait shows it, in its tooltip (#142): one line per slot, in Korean. Empty if
	 * Player has no portrait.
	 */
	UFUNCTION(BlueprintPure, Category = "Portraits")
	FText GetPortraitStockpileText(ADoEPlayerState* Player) const;

	/**
	 * Player's Technologies as their portrait shows them, in its tooltip under the Stockpile (story 55): the learned ones
	 * by name, in the order learned. Empty if Player has no portrait.
	 */
	UFUNCTION(BlueprintPure, Category = "Portraits")
	FText GetPortraitTechnologiesText(ADoEPlayerState* Player) const;

	/** The tooltip drawn on Player's portrait: their Stockpile, then their Technologies. Empty if Player has no portrait. */
	UFUNCTION(BlueprintPure, Category = "Portraits")
	FText GetPortraitToolTipText(ADoEPlayerState* Player) const;

	/** What a click on Player's portrait does: moves the owning player's board camera there. */
	UFUNCTION(BlueprintCallable, Category = "Portraits")
	void SelectPlayer(ADoEPlayerState* Player);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Optional in a Widget Blueprint child; the C++ widget builds its own. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> PortraitBox;

private:
	UFUNCTION()
	void Rebuild();

	/** Marks the portrait of the Player whose Territory the board camera shows. */
	UFUNCTION()
	void HighlightPortrait(ADoEPlayerState* FocusedPlayer);

	/** Marks the portrait of the GameState's active Player (#128), and unmarks the rest. */
	UFUNCTION()
	void MarkTurnPlayer();

	UFUNCTION()
	void HandleTurnStarted(ADoEPlayerState* ActivePlayer);

	/** Draws each portrait's name, marked for the turn Player, and Military. */
	void RefreshPortraitTexts();

	/** A Player's Territory, and so their Military, changed. */
	UFUNCTION()
	void HandleTerritoryChanged(ADoEPlayerState* Player);

	/** A Player learned a Technology (or it arrived on a client). */
	UFUNCTION()
	void HandleTechnologiesChanged(ADoEPlayerState* Player);

	/** Stops following the Territories and Technologies of the Players drawn. */
	void UnbindPortraitPlayers();

	UPROPERTY()
	TObjectPtr<ADoEPlayerState> TurnPlayer;

	UPROPERTY()
	TObjectPtr<ADoEBoardView> BoardView;

	UPROPERTY()
	TObjectPtr<ADoEGameState> GameState;

	UPROPERTY()
	TArray<TObjectPtr<UDoEPlayerPortraitButton>> Portraits;
};
