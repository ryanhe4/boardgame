#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "GameplayTagContainer.h"
#include "Game/DoEPlayerState.h"
#include "GAS/DoEActionTargetData.h"
#include "Rules/DoEActions.h"
#include "UObject/Object.h"
#include "DoEActionComposer.generated.h"

class ADoEGameState;
class ADoEPlayerController;

/** What the local Player has to do now, as the action composer judges it. */
UENUM(BlueprintType)
enum class EDoEComposerTask : uint8
{
	/** Nothing: another Player's turn, no game in progress, or a Roll Gathering playing. Every choice is off. */
	None,
	/** Act with one of the Player's Action Dice: choose a die, then an action and its targets, then confirm. */
	ActionDie,
	/**
	 * Choose what to do with the Great Person earned by a City Completion (Gold, Population, Pantheon or Use Now), then
	 * confirm. Comes before every other task; with several, one at a time in the order earned.
	 */
	GreatPerson,
	/**
	 * Choose the reward of the Golden Age the Player rolled, 2 Gold or a Bonus Lap turn, then confirm. Comes before every
	 * task but a Great Person choice; a choice not made in time takes the Gold.
	 */
	GoldenAge,
	/**
	 * Use or decline one of the Free Actions the turn holds: choose a value 1-6 in place of an Action Die, then Acquire,
	 * Build, Trade or Grow with it (no die adjustment), or decline. Comes after the Great Person and Golden Age choices.
	 */
	FreeAction,
};

/**
 * An action (or a choice that is not one) the composer can put together. Acquire, Build, Trade and Grow are paid by
 * an Action Die; Purchase (#121) is the place for a choice that spends no die, offered in the same step.
 */
UENUM(BlueprintType)
enum class EDoEComposedAction : uint8
{
	None,
	Acquire,
	Build,
	Trade,
	Grow,
	/** A Black Market Purchase (#121): no Action Die pays for it. */
	Purchase,
};

/** Why a choice is off for a reason of the UI's own, not one of the action rules (EDoEActionRejection). */
UENUM(BlueprintType)
enum class EDoEComposerBlock : uint8
{
	None,
	/** The composer takes no input now (see EDoEComposerTask::None). */
	NoInput,
	/** The choice needs an Action Die chosen first. */
	NoDieChosen,
	/** Confirm needs an action chosen first. */
	NoActionChosen,
	/** A request was sent and its result has not come back yet. */
	AwaitingResult,
	/** Confirm needs one of the task's choices (such as a Great Person's) made first. */
	NoChoiceMade,
	/** Trade needs some Food, Materials or Luxuries held. */
	NoGoodsToTrade,
	/** Confirming an Acquire needs a Market tile chosen first. */
	NoMarketTileChosen,
	/** The Holding Area is full: confirming an Acquire needs a slot chosen to discard. */
	NoDiscardSlotChosen,
	/** Build needs a tile in the Holding Area. */
	HoldingAreaEmpty,
	/** Build needs the Holding Area tile to Build chosen first. */
	NoBuildTileChosen,
	/** The chosen tile can be Built on no hex of the Territory with this die value. */
	NoBuildableHex,
	/** Build needs one of the highlighted hexes chosen. */
	NoHexChosen,
	/** A Free Action needs its value (1-6) chosen first. */
	NoValueChosen,
};

/** A good a Trade can pay with. */
UENUM(BlueprintType)
enum class EDoETradeGood : uint8
{
	Food,
	Materials,
	Luxuries,
};

/** What the chosen Trade gains, before it is confirmed. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoETradePreview
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	int32 Gold = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	int32 VictoryPoints = 0;
};

/**
 * Whether one choice in the composer (an Action Die, an action, Confirm, ...) is on, and if it is off, why: either a
 * rule's reason (Rejection) or the UI's own (Block). A choice can be off with neither while its ticket has yet to
 * turn it on.
 */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEComposerOption
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	bool bEnabled = false;

	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	EDoEActionRejection Rejection = EDoEActionRejection::None;

	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	EDoEComposerBlock Block = EDoEComposerBlock::None;

	static FDoEComposerOption On()
	{
		FDoEComposerOption Option;
		Option.bEnabled = true;
		return Option;
	}

	static FDoEComposerOption Off() { return FDoEComposerOption(); }

	static FDoEComposerOption Blocked(EDoEComposerBlock InBlock)
	{
		FDoEComposerOption Option;
		Option.Block = InBlock;
		return Option;
	}

	static FDoEComposerOption Rejected(EDoEActionRejection InRejection)
	{
		FDoEComposerOption Option;
		Option.Rejection = InRejection;
		return Option;
	}
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDoEOnComposerChanged);

/**
 * The action composer (#126): the local Player's turn input, kept outside UMG. It judges what the Player has to do
 * now, holds what they have chosen so far (Action Die, action, targets), says which choices are on and why the others
 * are off, and sends the finished request through ADoEPlayerController::ServerRequestAction (ADR-0004). Widgets only
 * read it and pass clicks to it; it fires OnChanged whenever they should redraw.
 *
 * It judges with the rules core and the replicated state only, so it works on a client; the server stays final. A
 * refused request (OnActionRejected) keeps the selection and its reason; an accepted one shows only as a replicated
 * change (the chosen die Used, the turn passing or restarting), which clears the selection. While a request is on its
 * way, Confirm is off. The PlayerController makes one for its local player only (GetActionComposer).
 */
UCLASS(BlueprintType)
class DYNASTYOFERAS_API UDoEActionComposer : public UObject
{
	GENERATED_BODY()

public:
	/** Ties the composer to the local player's controller. Called once by the controller that makes it. */
	void Init(ADoEPlayerController* InController);

	/** Follows the Player and the game once both are there; on a client they can arrive after the controller. Cheap to call again. */
	UFUNCTION(BlueprintCallable, Category = "Action Composer")
	bool TryBind();

	/** What the local Player has to do now. */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	EDoEComposerTask GetTask() const;

	// Choosing. Each returns whether the choice was taken; a choice that is off is refused and changes nothing.

	/** Chooses Action Die DieIndex (1 or 2) to act with. Choosing a die drops any action chosen for the last one. */
	UFUNCTION(BlueprintCallable, Category = "Action Composer")
	bool ChooseDie(int32 DieIndex);

	/** Chooses the action to take with the chosen die (or, for Purchase, without one). */
	UFUNCTION(BlueprintCallable, Category = "Action Composer")
	bool ChooseAction(EDoEComposedAction Action);

	/** Chooses what to do with the Great Person shown (GetGreatPersonToChoose); Confirm then sends it. */
	UFUNCTION(BlueprintCallable, Category = "Action Composer|Great Person")
	bool ChooseGreatPerson(EDoEGreatPersonChoice Choice);

	/** Chooses the reward of the Golden Age the Player rolled (Gold or a Bonus Lap turn); Confirm then sends it. */
	UFUNCTION(BlueprintCallable, Category = "Action Composer|Golden Age")
	bool ChooseGoldenAge(EDoEGoldenAgeChoice Choice);

	/**
	 * Free Action: chooses the value (1 to 6) to act with in place of an Action Die. A new value drops any action chosen
	 * for the last one. Refused while GetFreeActionValueOption is off.
	 */
	UFUNCTION(BlueprintCallable, Category = "Action Composer|Free Action")
	bool ChooseFreeActionValue(int32 Value);

	/** Free Action: sends the request to decline one Free Action (Event.Action.DeclineFreeAction) at once. Refused while GetDeclineFreeActionOption is off. */
	UFUNCTION(BlueprintCallable, Category = "Action Composer|Free Action")
	bool DeclineFreeAction();

	/** Trade: one more of Good. Refused while GetTradeIncreaseOption is off. */
	UFUNCTION(BlueprintCallable, Category = "Action Composer|Trade")
	bool IncreaseTradeGood(EDoETradeGood Good);

	/** Trade: one fewer of Good. Refused while GetTradeDecreaseOption is off. */
	UFUNCTION(BlueprintCallable, Category = "Action Composer|Trade")
	bool DecreaseTradeGood(EDoETradeGood Good);

	/** Trade: what the goods convert into (Gold unless chosen otherwise). Refused while Trade is not the chosen action. */
	UFUNCTION(BlueprintCallable, Category = "Action Composer|Trade")
	bool ChooseTradeFor(EDoETradeFor For);

	/**
	 * Chooses the Market tile TileId in Sector for the chosen Acquire. Only a tile of a highlighted Sector can be
	 * chosen (GetMarketTileOption). Choosing a tile drops any slot chosen to discard.
	 */
	UFUNCTION(BlueprintCallable, Category = "Action Composer")
	bool ChooseMarketTile(int32 Sector, FName TileId);

	/**
	 * Chooses Holding Area slot SlotIndex (from 1) for the chosen action, as a click on the HUD's slot does: for an
	 * Acquire into a full Holding Area, the slot whose tile is discarded; for a Build, the tile to Build, which must be
	 * there (a new tile drops the hex chosen for the last one).
	 */
	UFUNCTION(BlueprintCallable, Category = "Action Composer")
	bool ChooseHoldingAreaSlot(int32 SlotIndex);

	/** Chooses hex (Q, R) of the Player's Territory to Build on; only a highlighted hex (GetHighlightedHexes) is taken. */
	UFUNCTION(BlueprintCallable, Category = "Action Composer")
	bool ChooseHex(int32 Q, int32 R);

	/**
	 * Adjusts the chosen Action Die by Delta (+1 or -1) steps, paid with Population: at most DoE::Rules::MaxDieSteps
	 * steps either way, wrapping between 6 and 1. Refused while GetDieAdjustOption(Delta) is off. A Market tile or hex
	 * the adjusted value no longer reaches is dropped.
	 */
	UFUNCTION(BlueprintCallable, Category = "Action Composer|Die Adjustment")
	bool AdjustDie(int32 Delta);

	/**
	 * Drops the last choice made: the Great Person or Golden Age choice, the hex, the Holding Area slot, the Market tile, the action,
	 * then the die (and its adjustment).
	 */
	UFUNCTION(BlueprintCallable, Category = "Action Composer")
	void Back();

	/** Drops every choice. */
	UFUNCTION(BlueprintCallable, Category = "Action Composer")
	void Cancel();

	/** Sends the chosen request to the server. Refused while Confirm is off. */
	UFUNCTION(BlueprintCallable, Category = "Action Composer")
	bool Confirm();

	// Reading.

	/** The chosen Action Die, 1 or 2; 0 while none is. */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	int32 GetChosenDie() const { return ChosenDie; }

	UFUNCTION(BlueprintPure, Category = "Action Composer")
	EDoEComposedAction GetChosenAction() const { return ChosenAction; }

	/**
	 * The value the chosen action is judged with: during a Free Action the chosen value; otherwise the chosen Action
	 * Die's rolled value after the adjustment (GetDieSteps). 0 while none is chosen. Every highlight and limit (Market
	 * Sectors, hexes, Trade) follows this value.
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	int32 GetChosenDieValue() const;

	/** The rolled value of the chosen Action Die, before any adjustment; 0 while none is chosen. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Die Adjustment")
	int32 GetChosenDieRolledValue() const;

	/** The steps the chosen Action Die is adjusted by: + up, - down; 0 while it is not. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Die Adjustment")
	int32 GetDieSteps() const { return DieSteps; }

	/** The Population the adjustment costs (DoE::Rules::DieAdjustmentCost), paid when the request goes through. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Die Adjustment")
	int32 GetDieAdjustmentCost() const;

	/**
	 * Whether the chosen Action Die can be adjusted by Delta (+1 or -1) more, and why not: no die chosen, past
	 * MaxDieSteps (InvalidDieAdjustment), not enough Population (CannotAfford), or an action that ignores the die
	 * value (Grow, Purchase: InvalidDieAdjustment). Only an Action Die is adjusted: for any task but ActionDie (a Free
	 * Action's chosen value, a Great Person or Golden Age choice) it is off.
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Die Adjustment")
	FDoEComposerOption GetDieAdjustOption(int32 Delta) const;

	/** The Market Sector of the chosen tile, 1 to 6; 0 while none is. */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	int32 GetChosenMarketSector() const { return ChosenMarketSector; }

	/** The chosen Market tile's id; None while none is. */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	FName GetChosenMarketTile() const { return ChosenMarketTile; }

	/** The chosen Holding Area slot, from 1; 0 while none is. */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	int32 GetChosenHoldingAreaSlot() const { return ChosenHoldingAreaSlot; }

	/**
	 * The Market Sectors to highlight, ascending: while an Acquire is chosen, every Sector it may take from with the
	 * chosen die (the die value's, and its neighbors' with a Passive that reaches them); empty otherwise. Local only.
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	TArray<int32> GetHighlightedMarketSectors() const;

	/** Whether a Holding Area slot is needed and can be chosen now, and why not. */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	FDoEComposerOption GetHoldingAreaSlotOption(int32 SlotIndex) const;

	/** Whether the Market tile TileId in Sector can be chosen for the chosen Acquire, and why not. */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	FDoEComposerOption GetMarketTileOption(int32 Sector, FName TileId) const;

	UFUNCTION(BlueprintPure, Category = "Action Composer")
	bool HasChosenHex() const { return ChosenHex.IsSet(); }

	/** The chosen hex (X = Q, Y = R); (0, 0) while none is (see HasChosenHex). */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	FIntPoint GetChosenHex() const { return ChosenHex.Get(FIntPoint::ZeroValue); }

	/**
	 * The hexes of the Player's Territory to highlight (X = Q, Y = R): for a Build with its tile chosen, every hex the
	 * tile can be Built on with the chosen die's value (DoE::Rules::FindBuildableHexes); otherwise none.
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	TArray<FIntPoint> GetHighlightedHexes() const;

	/** The Great Person (tile id) the Player chooses for now: the first of those earned this turn; None when none waits. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Great Person")
	FName GetGreatPersonToChoose() const;

	/** The name of GetGreatPersonToChoose, from its definition (its id if it has no display name); empty when none waits. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Great Person")
	FText GetGreatPersonName() const;

	/** How many Great People earned this turn wait for a choice, the one shown now included. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Great Person")
	int32 GetGreatPeopleLeftToChoose() const;

	/** The choice made for the Great Person shown; None while none is. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Great Person")
	EDoEGreatPersonChoice GetChosenGreatPersonChoice() const { return ChosenGreatPersonChoice; }

	/**
	 * Whether Choice can be made for the Great Person shown, and why not, by the same rule the server judges with
	 * (Pantheon only for one with a Passive and while the Pantheon has room, Use Now only for one with a one-time effect).
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Great Person")
	FDoEComposerOption GetGreatPersonOption(EDoEGreatPersonChoice Choice) const;

	/** The reward chosen for the Golden Age; None while none is. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Golden Age")
	EDoEGoldenAgeChoice GetChosenGoldenAgeChoice() const { return ChosenGoldenAgeChoice; }

	/** Whether Choice can be chosen as the Golden Age's reward: Gold and a Bonus Lap while a Golden Age waits (GetTask). */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Golden Age")
	FDoEComposerOption GetGoldenAgeOption(EDoEGoldenAgeChoice Choice) const;

	/** Free Action: how many Free Actions the local Player's turn has left; 0 outside a Free Action. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Free Action")
	int32 GetFreeActionsLeft() const;

	/** Free Action: the chosen value, 1 to 6; 0 while none is. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Free Action")
	int32 GetFreeActionValue() const { return FreeActionValue; }

	/** Free Action: whether Value can be chosen now, and why not (InvalidFreeActionValue outside 1-6). */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Free Action")
	FDoEComposerOption GetFreeActionValueOption(int32 Value) const;

	/** Free Action: whether one can be declined now, and why not. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Free Action")
	FDoEComposerOption GetDeclineFreeActionOption() const;

	/** Whether a request was sent and neither its refusal nor its effect has come back yet. */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	bool IsAwaitingResult() const { return bAwaitingResult; }

	/** Whether Action Die DieIndex can be chosen, and why not. */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	FDoEComposerOption GetDieOption(int32 DieIndex) const;

	/** Whether Action can be chosen now, and why not. */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	FDoEComposerOption GetActionOption(EDoEComposedAction Action) const;

	/** Whether the request can be sent now, and why not. */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	FDoEComposerOption GetConfirmOption() const;

	/** Trade: how many of Good the chosen Trade pays. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Trade")
	int32 GetTradeAmount(EDoETradeGood Good) const;

	UFUNCTION(BlueprintPure, Category = "Action Composer|Trade")
	EDoETradeFor GetTradeFor() const { return TradeFor; }

	/**
	 * Trade: whether one more of Good can be chosen, and why not: the total would pass the die value
	 * (TradeExceedsActionDie) or the Player holds no more (CannotAfford).
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Trade")
	FDoEComposerOption GetTradeIncreaseOption(EDoETradeGood Good) const;

	/** Trade: whether one fewer of Good can be chosen. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Trade")
	FDoEComposerOption GetTradeDecreaseOption(EDoETradeGood Good) const;

	/** Trade: what the chosen goods gain, as the server will judge it (TradeGain). */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Trade")
	FDoETradePreview GetTradePreview() const;

	/** The Korean label of a Trade good. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Trade")
	static FText GetTradeGoodLabel(EDoETradeGood Good);

	/** Why the server refused the last request sent; None once the selection changes or is cleared. */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	EDoEActionRejection GetLastRejection() const { return LastRejection; }

	/** GetLastRejection in Korean; empty when there is none. */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	FText GetLastRejectionText() const;

	/** The Korean text for a rule's reason, from the composer's String Table; empty for None. */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	static FText GetRejectionText(EDoEActionRejection Rejection);

	/** The Korean text for a UI reason, from the composer's String Table; empty for None. */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	static FText GetBlockText(EDoEComposerBlock Block);

	/** The Korean text for why Option is off: its rule's reason, else its UI reason; empty when it is on or gives none. */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	static FText GetOptionReasonText(const FDoEComposerOption& Option);

	/** The Korean label of an action's button. */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	static FText GetActionLabel(EDoEComposedAction Action);

	/** A Korean text of the composer's String Table by key, such as "Button.Confirm". */
	static FText GetComposerText(const TCHAR* Key);

	/** Fires whenever what the composer shows may have changed: a choice, a result, or the game moving on. */
	UPROPERTY(BlueprintAssignable, Category = "Action Composer")
	FDoEOnComposerChanged OnChanged;

	/** How a request leaves the composer. */
	using FRequestSender = TFunction<void(FGameplayTag EventTag, const FGameplayAbilityTargetDataHandle& TargetData)>;

	/**
	 * Replaces how requests leave; by default they go to the controller's ServerRequestAction. Tests hold a request
	 * here to see the composer while it is on its way.
	 */
	void SetRequestSender(FRequestSender Sender) { RequestSender = MoveTemp(Sender); }

private:
	/** The local Player, once the controller has one. */
	ADoEPlayerState* GetPlayer() const;
	ADoEGameState* GetGameState() const;

	/** The definition of a Great Person: the server's own, else the one the Asset Manager has registered. */
	const class UDoETileDefinition* FindGreatPersonDefinition(FName GreatPersonId) const;

	/** Whether the action is paid by an Action Die (all but Purchase). */
	static bool SpendsActionDie(EDoEComposedAction Action);

	/** Whether the action's outcome depends on the die value, so adjusting the die means something (not Grow nor Purchase). */
	static bool UsesDieValue(EDoEComposedAction Action);

	/** After an adjustment: drops the Market tile (and discard slot) and the hex the new value no longer reaches. */
	void DropTargetsOutOfReach();

	/** The Event.Action.* tag that asks the server for Action. */
	static FGameplayTag GetEventTag(EDoEComposedAction Action);

	/** Sends a request the way requests leave (RequestSender, else ServerRequestAction), waiting for its result. */
	void SendRequest(FGameplayTag EventTag, const FDoEActionTargetData& Request);

	/** The arguments of the chosen request. */
	FDoEActionTargetData MakeRequest() const;

	/** The chosen Trade as the rules core takes it, with Delta more of Good. */
	DoE::Rules::FTradeRequest MakeTradeRequest(EDoETradeGood Good = EDoETradeGood::Food, int32 Delta = 0) const;

	/** Whether the chosen Trade, with Delta more of Good, is allowed and affordable; why not otherwise. */
	FDoEComposerOption JudgeTrade(EDoETradeGood Good = EDoETradeGood::Food, int32 Delta = 0) const;

	/** Drops the Trade amounts and what they convert into. */
	void ClearTrade();

	/** Whether the Player's Holding Area is full, so an Acquire must discard. */
	bool IsHoldingAreaFull() const;

	/** Whether the Player's Holding Area holds any tile. */
	bool HasHoldingAreaTile() const;

	/** Drops the chosen action's targets: the Market tile, the Holding Area slot, the hex and the Trade amounts. */
	void ClearTargets();

	/** Drops every choice and any reason shown, and the wait for a result. */
	void ClearSelection();

	/** A choice changed: drops the last refusal's reason, which was about the choices before. */
	void NoteChoiceChanged();

	/** Whether a choice the turn cannot go on without (a Great Person, a Golden Age) waits: every action is off until it is made. */
	FDoEComposerOption JudgePendingChoices() const;

	UFUNCTION()
	void HandleActionRejected(FGameplayTag EventTag, EDoEActionRejection Rejection);

	/** The turn passed, restarted after an action, a Round was rolled or the game ended: the selection is done with. */
	UFUNCTION()
	void HandleTurnStarted(ADoEPlayerState* ActivePlayer);

	UFUNCTION()
	void HandleGameMoved();

	void HandleDieUsedChanged(const FGameplayTag Tag, int32 Count);

	/** The Golden Age was claimed (the request went through, or the turn timed out): the choice made for it is done with. */
	void HandleGoldenAgePendingChanged(const FGameplayTag Tag, int32 Count);

	/** The progress changed: a Great Person chosen for (or newly earned) ends the choice made for the one shown before. */
	UFUNCTION()
	void HandleProgressChanged();

	UPROPERTY()
	TObjectPtr<ADoEPlayerController> Controller;

	/** The Player and GameState followed, once bound. */
	UPROPERTY()
	TObjectPtr<ADoEPlayerState> BoundPlayer;

	UPROPERTY()
	TObjectPtr<ADoEGameState> BoundGameState;

	FRequestSender RequestSender;

	int32 ChosenDie = 0;
	/** Steps the chosen Action Die is adjusted by; cleared with the die. */
	int32 DieSteps = 0;
	EDoEComposedAction ChosenAction = EDoEComposedAction::None;
	int32 ChosenMarketSector = 0;
	FName ChosenMarketTile;
	int32 ChosenHoldingAreaSlot = 0;
	TOptional<FIntPoint> ChosenHex;
	bool bAwaitingResult = false;
	EDoEGreatPersonChoice ChosenGreatPersonChoice = EDoEGreatPersonChoice::None;
	EDoEGoldenAgeChoice ChosenGoldenAgeChoice = EDoEGoldenAgeChoice::None;
	/** The value chosen for a Free Action, 1 to 6; 0 while none is. */
	int32 FreeActionValue = 0;
	/** The Free Actions left as last seen, to tell when one was used or declined. */
	int32 SeenFreeActions = 0;
	/**
	 * Whether the request awaited spends a Free Action. Its effect shows as a progress change even when the count stays
	 * (a Free Action Build of a Settlement earns the next one), so any progress change is its result.
	 */
	bool bAwaitingFreeActionResult = false;
	/** The Great People waiting as last seen, to tell when one was chosen for. */
	TArray<FName> SeenGreatPersonChoices;
	EDoEActionRejection LastRejection = EDoEActionRejection::None;

	/** Trade amounts by EDoETradeGood: Food, Materials, Luxuries. */
	int32 TradeAmounts[3] = {};
	EDoETradeFor TradeFor = EDoETradeFor::Gold;
};
