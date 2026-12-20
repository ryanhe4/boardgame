#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "Game/DoEPlayerState.h"
#include "DoEPlayerController.generated.h"

class ADoEBoardView;
class UDoEActionComposer;
class UDoEActionDiceWidget;
class UDoEGoldenAgeChoiceWidget;
class UDoEGreatPersonChoiceWidget;
class UDoETechnologyChoiceWidget;
class UDoEFreeActionWidget;
class UDoEPendingActionWidget;
class UDoEWareKeepWidget;
class UDoESellKindWidget;
class UDoEHudWidget;
class UDoEResultWidget;
class UDoEPlayerPortraitBar;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDoEOnActionRejected, FGameplayTag, EventTag, EDoEActionRejection, Rejection);

/**
 * PlayerController C++ base. A client sends its action requests through
 * ServerRequestAction; everything else about an action happens on the server.
 *
 * On the machine of the human it belongs to, it also puts up the board presentation (#11): an ADoEBoardView as the
 * view target, the portrait bar along the top of the screen, and the panel of the player's own Action Dice.
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API ADoEPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ADoEPlayerController();

	/** Moves this player's board camera to ShownPlayer's Territory, as a click on their portrait does. Local only. */
	UFUNCTION(BlueprintCallable, Category = "Board")
	void ViewTerritoryOf(ADoEPlayerState* ShownPlayer);

	/** The board presentation this local player sees; null on any other machine and before a local player is set. */
	UFUNCTION(BlueprintPure, Category = "Board")
	ADoEBoardView* GetBoardView() const { return BoardView; }

	/** The board presentation put up for the local player. Null puts up none. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Board")
	TSubclassOf<ADoEBoardView> BoardViewClass;

	/** The portrait bar put up for the local player. Null puts up none. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Board")
	TSubclassOf<UDoEPlayerPortraitBar> PortraitBarClass;

	/** The panel of the local player's own Action Dice (#106). Null puts up none. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Board")
	TSubclassOf<UDoEActionDiceWidget> ActionDiceClass;

	/** The local player's Action Dice panel; null on any other machine. Roll Gathering (#107) shows and hides it. */
	UFUNCTION(BlueprintPure, Category = "Board")
	UDoEActionDiceWidget* GetActionDiceWidget() const { return ActionDiceWidget; }

	/** The panel for choosing what to do with an earned Great Person (#130). Null puts up none. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Board")
	TSubclassOf<UDoEGreatPersonChoiceWidget> GreatPersonChoiceClass;

	/** The local player's Great Person choice panel; null on any other machine. */
	UFUNCTION(BlueprintPure, Category = "Board")
	UDoEGreatPersonChoiceWidget* GetGreatPersonChoiceWidget() const { return GreatPersonChoiceWidget; }

	/** The panel for choosing a Technology at a Science threshold (#167). Null puts up none. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Board")
	TSubclassOf<UDoETechnologyChoiceWidget> TechnologyChoiceClass;

	/** The local player's Technology choice panel; null on any other machine. */
	UFUNCTION(BlueprintPure, Category = "Board")
	UDoETechnologyChoiceWidget* GetTechnologyChoiceWidget() const { return TechnologyChoiceWidget; }

	/** The panel for choosing the reward of a rolled Golden Age, Gold or a Bonus Lap turn (#134). Null puts up none. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Board")
	TSubclassOf<UDoEGoldenAgeChoiceWidget> GoldenAgeChoiceClass;

	/** The local player's Golden Age choice panel; null on any other machine. */
	UFUNCTION(BlueprintPure, Category = "Board")
	UDoEGoldenAgeChoiceWidget* GetGoldenAgeChoiceWidget() const { return GoldenAgeChoiceWidget; }

	/** The panel for using or declining a Free Action (#135). Null puts up none. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Board")
	TSubclassOf<UDoEFreeActionWidget> FreeActionClass;

	/** The local player's Free Action panel; null on any other machine. */
	UFUNCTION(BlueprintPure, Category = "Board")
	UDoEFreeActionWidget* GetFreeActionWidget() const { return FreeActionWidget; }

	/** The panel for choosing the order of, or declining, the pending actions a Build Effect left (#176). Null puts up none. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Board")
	TSubclassOf<UDoEPendingActionWidget> PendingActionClass;

	/** The local player's pending action panel; null on any other machine. */
	UFUNCTION(BlueprintPure, Category = "Board")
	UDoEPendingActionWidget* GetPendingActionWidget() const { return PendingActionWidget; }

	/** The panel for choosing the three Ware kinds to keep when a Ship's Sector overflows the Stockpile (#143). Null puts up none. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Board")
	TSubclassOf<UDoEWareKeepWidget> WareKeepClass;

	/** The local player's Ware keep panel; null on any other machine. */
	UFUNCTION(BlueprintPure, Category = "Board")
	UDoEWareKeepWidget* GetWareKeepWidget() const { return WareKeepWidget; }

	/** The panel for choosing the Ware kind to sell when a Sell matches two held kinds (#144). Null puts up none. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Board")
	TSubclassOf<UDoESellKindWidget> SellKindClass;

	/** The local player's Sell kind panel; null on any other machine. */
	UFUNCTION(BlueprintPure, Category = "Board")
	UDoESellKindWidget* GetSellKindWidget() const { return SellKindWidget; }

	/** The always-on HUD of the local player's own resources, Holding Area and turn timer (#128). Null puts up none. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Board")
	TSubclassOf<UDoEHudWidget> HudClass;

	/** The result screen, shown once the game is over (#14). Null puts up none. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Board")
	TSubclassOf<UDoEResultWidget> ResultClass;

	/** The local player's HUD; null on any other machine. Its Holding Area slot clicks go out on OnHoldingAreaSlotPicked. */
	UFUNCTION(BlueprintPure, Category = "Board")
	UDoEHudWidget* GetHudWidget() const { return HudWidget; }

	/**
	 * The local player's action composer (#126), made on first use; null on any other machine. The action widgets read
	 * it and pass clicks to it.
	 */
	UFUNCTION(BlueprintCallable, Category = "Action")
	UDoEActionComposer* GetActionComposer();

	/**
	 * Asks the server to run an action for this Player (ADR-0004). Only forwards to this
	 * controller's own PlayerState's ADoEPlayerState::HandleActionOnServer, so a client can
	 * never act for another Player. TargetData normally holds one FDoEActionTargetData.
	 * A refused request is reported back with ClientActionRejected.
	 */
	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "Action")
	void ServerRequestAction(FGameplayTag EventTag, const FGameplayAbilityTargetDataHandle& TargetData);

	/** Why the server refused this client's latest refused request; None until one is refused. */
	UFUNCTION(BlueprintPure, Category = "Action")
	EDoEActionRejection GetLastActionRejection() const { return LastActionRejection; }

	/** Fires on the owning client when the server refuses one of its action requests. */
	UPROPERTY(BlueprintAssignable, Category = "Action")
	FDoEOnActionRejected OnActionRejected;

protected:
	/** A local player now uses this controller: put up its board presentation. */
	virtual void ReceivedPlayer() override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	virtual void SetupInputComponent() override;

	/** Tells the owning client the server refused its request for EventTag, and why. */
	UFUNCTION(Client, Reliable)
	void ClientActionRejected(FGameplayTag EventTag, EDoEActionRejection Rejection);

private:
	/** Puts up a panel of the action composer's tasks (UDoEComposerPanelWidget) for the local player; none without a class. */
	template<typename PanelType>
	PanelType* PutUpComposerPanel(TSubclassOf<PanelType> PanelClass);

	/** Passes the board's and HUD's clicks to the action composer, and its highlights back to the boards. */
	void ConnectActionComposer();

	/** A left click on the board: a Market Sector tile or a hex of the viewer's own Territory under the cursor goes to the action composer. */
	void HandleBoardClicked();

	/**
	 * Shows the action composer's highlights and choices: Market Sectors and the chosen tile, the viewer's own Territory
	 * hexes and the chosen hex, the chosen Holding Area slot on the HUD. Local only.
	 */
	UFUNCTION()
	void RefreshBoardHighlight();

	UPROPERTY()
	TObjectPtr<ADoEBoardView> BoardView;

	UPROPERTY()
	TObjectPtr<UDoEPlayerPortraitBar> PortraitBar;

	UPROPERTY()
	TObjectPtr<UDoEActionDiceWidget> ActionDiceWidget;

	UPROPERTY()
	TObjectPtr<UDoEGreatPersonChoiceWidget> GreatPersonChoiceWidget;

	UPROPERTY()
	TObjectPtr<UDoETechnologyChoiceWidget> TechnologyChoiceWidget;

	UPROPERTY()
	TObjectPtr<UDoEGoldenAgeChoiceWidget> GoldenAgeChoiceWidget;

	UPROPERTY()
	TObjectPtr<UDoEFreeActionWidget> FreeActionWidget;

	UPROPERTY()
	TObjectPtr<UDoEPendingActionWidget> PendingActionWidget;

	UPROPERTY()
	TObjectPtr<UDoEWareKeepWidget> WareKeepWidget;

	UPROPERTY()
	TObjectPtr<UDoESellKindWidget> SellKindWidget;

	UPROPERTY()
	TObjectPtr<UDoEActionComposer> ActionComposer;

	UPROPERTY()
	TObjectPtr<UDoEHudWidget> HudWidget;

	UPROPERTY()
	TObjectPtr<UDoEResultWidget> ResultWidget;

	/** Set once ReceivedPlayer has put up the board presentation, which happens once per controller. */
	bool bBoardPresentationShown = false;

	EDoEActionRejection LastActionRejection = EDoEActionRejection::None;
};
