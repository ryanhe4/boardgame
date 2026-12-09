#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "GameplayTagContainer.h"
#include "Game/DoEPendingActionKind.h"
#include "Game/DoEPlayerState.h"
#include "GAS/DoEActionTargetData.h"
#include "Rules/DoEActions.h"
#include "Rules/DoEGameFlow.h"
#include "Rules/DoETechnologies.h"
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
	 * Use or decline the pending actions Build Effects left in the turn (Free Actions and limited actions, ADR-0010), one
	 * at a time in the order the Player likes: the current one is the one chosen (ChoosePendingAction), else the first
	 * granted. A Free Action takes a value 1-6 in place of an Action Die, then Acquire, Build, Trade or Grow with it (no die
	 * adjustment); a limited Acquire, Build or Sell takes its own action, without an Action Die. Comes after the Great
	 * Person, Technology and Golden Age choices; the Action Dice wait until no pending action is left.
	 */
	PendingAction,
	/**
	 * Choose a Technology to learn for a Science threshold a Build reached (ADR-0009), then confirm. Comes after a Great
	 * Person choice and before every other task; with several, one at a time. A choice not made in time learns one at random.
	 */
	Technology,
};

/**
 * An action (or a choice that is not one) the composer can put together. Acquire, Build, Trade, Grow and Sell are paid by
 * an Action Die; Purchase (#121) is not an action: it spends neither a die nor a Free Action, only Gold, and is offered
 * in the same step, beside them.
 */
UENUM(BlueprintType)
enum class EDoEComposedAction : uint8
{
	None,
	Acquire,
	Build,
	Trade,
	Grow,
	/** A Black Market Purchase (#121): no Action Die or Free Action pays for it, so it needs neither chosen. */
	Purchase,
	/**
	 * Sell (#144): every Ware of one kind whose number is the Action Die value, chosen when two kinds match. Needs a real
	 * Action Die, so never a Free Action.
	 */
	Sell,
	/**
	 * Chop (#163): clears one highlighted Forest next to the Player's tiles whose Chop number is the Action Die value.
	 * Needs a real Action Die, so never a Free Action.
	 */
	Chop,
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
	/** A Ship's Build needs the Storehouse Sector it takes chosen. */
	NoStorehouseSectorChosen,
	/** Only a Ship's Build takes a Storehouse Sector. */
	NotAShip,
	/** The Ship's Sector overflows the Stockpile: confirming needs exactly three Ware kinds chosen to keep. */
	KeptWareTypesNotChosen,
	/** Two held Ware kinds match the Sell's value: confirming needs the one to sell chosen. */
	SoldWareKindNotChosen,
	/** Confirming a Purchase (#121) needs a Black Market tile chosen first. */
	NoBlackMarketTileChosen,
	/** The Black Market holds no tile (all bought this Era): Purchase is off until the next Era deals it again. */
	BlackMarketEmpty,
	/** No Market Sector in reach of the action value holds a tile that can be Acquired: Acquire is off. */
	NoAcquirableTile,
	/** No Forest next to the Player's tiles has the action value as its Chop number: Chop is off. */
	NoChoppableHex,
	/** No pending action (a Free Action or a limited action) waits at the place chosen. */
	NoPendingAction,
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
};

/** What the chosen Sell sells and gains, before it is confirmed. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoESellPreview
{
	GENERATED_BODY()

	/** How many Wares it sells. */
	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	int32 Wares = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	int32 Gold = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	int32 VictoryPoints = 0;
};

/** Some Wares of one kind: the kind, its die number and how many. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEWareCount
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	FName WareType;

	/** The kind's die number, 1 to 6. */
	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	int32 Number = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	int32 Count = 0;
};

/** One Ware kind a Sell can sell (a held kind of the action value's number): how many and what selling it gains. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoESellKindChoice
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	FName WareType;

	/** The kind's die number, 1 to 6. */
	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	int32 Number = 0;

	/** How many the Stockpile holds: all of them are sold. */
	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	int32 Count = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	int32 VictoryPoints = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	int32 Gold = 0;

	/** Whether it is the kind to sell (GetChosenSoldWareKind). */
	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	bool bChosen = false;
};

/**
 * One Ware kind a Player can keep when a Ship's Sector overflows the Stockpile (GLOSSARY: Stockpile): a kind held, one
 * arriving, or both, with how many of each.
 */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEWareKeepChoice
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	FName WareType;

	/** The type's die number, 1 to 6. */
	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	int32 Number = 0;

	/** How many the Stockpile holds now. */
	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	int32 HeldCount = 0;

	/** How many the chosen Sector brings. */
	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	int32 IncomingCount = 0;

	/** Whether the Player has chosen to keep it. */
	UPROPERTY(BlueprintReadOnly, Category = "Action Composer")
	bool bKept = false;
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
 * change (the request's die Used, the turn passing or restarting), which clears the selection. While a request is on
 * its way every choice is frozen (each reports AwaitingResult, Back and Cancel do nothing), so the result, whichever
 * comes back, belongs to the selection it was sent from. The PlayerController makes one for its local player only
 * (GetActionComposer).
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
	 * Free Action: chooses the value (1 to 6) the current pending action, a Free Action, acts with in place of an Action
	 * Die. A new value drops any action chosen for the last one. Refused while GetFreeActionValueOption is off.
	 */
	UFUNCTION(BlueprintCallable, Category = "Action Composer|Free Action")
	bool ChooseFreeActionValue(int32 Value);

	/**
	 * Pending action: makes the one at Place (from 1) of the turn's pending actions the current one, so the Player takes
	 * them in the order they like. A limited action comes with its action (a limited Acquire's is Acquire, a limited
	 * Build's Build, a limited Sell's Sell), whose targets are then chosen as for that action, and only those it allows are
	 * highlighted: a limited Acquire's from any Market Sector, a limited Build's hexes without the Tile Value condition,
	 * with a Tile Value chosen (ChooseTileValue). A Free Action takes its value next (ChooseFreeActionValue). Drops any
	 * value or action chosen before. Refused while GetPendingActionOption is off.
	 */
	UFUNCTION(BlueprintCallable, Category = "Action Composer|Pending Action")
	bool ChoosePendingAction(int32 Place);

	/**
	 * Pending action: sends the request to decline the current one (Event.Action.DeclinePendingAction, DeclinedAction its
	 * kind) at once. Refused while GetDeclinePendingActionOption is off.
	 */
	UFUNCTION(BlueprintCallable, Category = "Action Composer|Pending Action")
	bool DeclinePendingAction();

	/** Limited Build: chooses the Tile Value, 1 to 6, the Built tile takes. Refused while GetTileValueOption is off. */
	UFUNCTION(BlueprintCallable, Category = "Action Composer|Pending Action")
	bool ChooseTileValue(int32 Value);

	/** Trade: one more of Good. Refused while GetTradeIncreaseOption is off. */
	UFUNCTION(BlueprintCallable, Category = "Action Composer|Trade")
	bool IncreaseTradeGood(EDoETradeGood Good);

	/** Trade: one fewer of Good. Refused while GetTradeDecreaseOption is off. */
	UFUNCTION(BlueprintCallable, Category = "Action Composer|Trade")
	bool DecreaseTradeGood(EDoETradeGood Good);


	/** Grow: the Food the chosen Grow spends, each for one more Population (0 unless chosen). Refused while GetGrowFoodOption is off. */
	UFUNCTION(BlueprintCallable, Category = "Action Composer|Grow")
	bool ChooseGrowFood(int32 Food);

	/**
	 * Chooses the Market tile TileId in Sector for the chosen Acquire. Only a tile of a highlighted Sector can be
	 * chosen (GetMarketTileOption); a refused click's reason is shown (GetReasonText). Choosing a tile drops any slot
	 * chosen to discard.
	 */
	UFUNCTION(BlueprintCallable, Category = "Action Composer")
	bool ChooseMarketTile(int32 Sector, FName TileId);

	/**
	 * Chooses the Black Market tile TileId for the chosen Purchase (#121), as a click on the Black Market does. Only a
	 * tile the Black Market holds can be chosen (GetBlackMarketTileOption); a refused click's reason is shown
	 * (GetReasonText). Choosing a tile drops any slot chosen to discard. The chosen tile is GetChosenBlackMarketTile.
	 */
	UFUNCTION(BlueprintCallable, Category = "Action Composer|Purchase")
	bool ChooseBlackMarketTile(FName TileId);

	/**
	 * Whether the Black Market tile TileId can be chosen for the chosen Purchase, and why not: Purchase not chosen (or
	 * off, with its reason), or a tile the Black Market does not hold (TileNotInBlackMarket).
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Purchase")
	FDoEComposerOption GetBlackMarketTileOption(FName TileId) const;

	/**
	 * Chooses Holding Area slot SlotIndex (from 1) for the chosen action, as a click on the HUD's slot does: for an
	 * Acquire or a Purchase into a full Holding Area, the slot whose tile is discarded; for a Build, the tile to Build, which must be
	 * there (a new tile drops the hex chosen for the last one). A refused click's reason is shown (GetReasonText).
	 */
	UFUNCTION(BlueprintCallable, Category = "Action Composer")
	bool ChooseHoldingAreaSlot(int32 SlotIndex);

	/**
	 * Chooses hex (Q, R) of the Player's Territory to Build on, or the Forest to Chop; only a highlighted hex (GetHighlightedHexes) is taken,
	 * and a refused click's reason is shown (GetReasonText).
	 */
	UFUNCTION(BlueprintCallable, Category = "Action Composer")
	bool ChooseHex(int32 Q, int32 R);

	/**
	 * Chooses Storehouse Sector 1 to 6 for a Ship's Build to take into the Stockpile, the step after its hex; a refused
	 * click's reason is shown (GetReasonText). Any Sector whose Wares the Stockpile can take is allowed, an empty one too.
	 */
	UFUNCTION(BlueprintCallable, Category = "Action Composer|Ship")
	bool ChooseStorehouseSector(int32 Sector);

	/**
	 * Whether Storehouse Sector 1 to 6 can be chosen now, and why not: a Build of a Ship with its hex chosen, and a
	 * Sector 1 to 6 (InvalidStorehouseSector). A Sector that overflows the Stockpile is allowed: the next step keeps
	 * three kinds (NeedsKeptWareTypes).
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Ship")
	FDoEComposerOption GetStorehouseSectorOption(int32 Sector) const;

	/** Whether the chosen Build's tile is a Ship, which takes a Storehouse Sector after its hex. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Ship")
	bool NeedsStorehouseSector() const;

	/**
	 * Whether the step being composed is a choice made on the Market board actor: an Acquire's Market tile, a Black
	 * Market Purchase's tile, or, for a Ship's Build once its hex is chosen, the Storehouse Sector. The Storehouse is
	 * separate from the Market but drawn on the same board actor (ADoEMarketBoard). False while nothing is being composed.
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	bool IsChoosingOnMarketBoard() const;

	/** The Storehouse Sector chosen for a Ship's Build, 1 to 6; 0 while none is. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Ship")
	int32 GetChosenStorehouseSector() const { return ChosenStorehouseSector; }

	/**
	 * Whether the Ship's chosen Sector and the Stockpile together make more than three Ware kinds, so the step after
	 * the Sector chooses exactly three to keep (GetWareKeepChoices, ToggleKeptWareType) before Confirm.
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Ship")
	bool NeedsKeptWareTypes() const;

	/** Every Ware kind the Player can keep, held ones first, then the incoming ones; empty unless NeedsKeptWareTypes. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Ship")
	TArray<FDoEWareKeepChoice> GetWareKeepChoices() const;

	/**
	 * Keeps a listed Ware kind, or lets a kept one go. Refused when no keep step is asked (NeedsKeptWareTypes), for a
	 * kind not listed (GetWareKeepChoices), and for a fourth kind while three are kept.
	 */
	UFUNCTION(BlueprintCallable, Category = "Action Composer|Ship")
	bool ToggleKeptWareType(FName WareType);

	/** The Ware kinds chosen to keep, in the order chosen. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Ship")
	TArray<FName> GetKeptWareTypes() const { return KeptWareTypes; }

	/**
	 * The Ware kinds the Build would drop for nothing, held and incoming together, with how many: shown before Confirm.
	 * Empty until exactly three kinds are kept, and when no keep step is asked.
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Ship")
	TArray<FDoEWareCount> GetDroppedWares() const;

	/**
	 * Sell: every held Ware kind whose number is the action value, in Stockpile slot order, with what selling it gains;
	 * empty unless Sell is the chosen action and is on.
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Sell")
	TArray<FDoESellKindChoice> GetSoldWareKindChoices() const;

	/** Sell: whether two held kinds match the action value, so the Player chooses which to sell (ChooseSoldWareKind) before Confirm. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Sell")
	bool NeedsSoldWareKind() const;

	/** Sell: chooses the Ware kind to sell. Refused for a kind not listed (GetSoldWareKindChoices) and while a request is on its way. */
	UFUNCTION(BlueprintCallable, Category = "Action Composer|Sell")
	bool ChooseSoldWareKind(FName WareType);

	/**
	 * Sell: the Ware kind to sell: the one chosen, or the only one listed when just one matches the action value; None
	 * while none is (or Sell is not chosen).
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Sell")
	FName GetChosenSoldWareKind() const;

	/**
	 * Adjusts the chosen Action Die by Delta (+1 or -1) steps, paid with Population: at most DoE::Rules::MaxDieSteps
	 * steps either way, wrapping between 6 and 1. Refused while GetDieAdjustOption(Delta) is off. A Market tile or hex
	 * the adjusted value no longer reaches is dropped.
	 */
	UFUNCTION(BlueprintCallable, Category = "Action Composer|Die Adjustment")
	bool AdjustDie(int32 Delta);

	/**
	 * Drops the last choice made: the Great Person or Golden Age choice, the Ware kind to sell (when two match), the hex, the Holding Area slot, the Market tile,
	 * the action, then the Free Action value or the die (and its adjustment). Does nothing while a request is on its way.
	 */
	UFUNCTION(BlueprintCallable, Category = "Action Composer")
	void Back();

	/** Drops every choice. Does nothing while a request is on its way: its result still belongs to them. */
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
	int32 GetActionValue() const;

	/** The rolled value of the chosen Action Die, before any adjustment; 0 while none is chosen. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Die Adjustment")
	int32 GetChosenDieRolledValue() const;

	/** The steps the chosen Action Die is adjusted by: + up, - down; 0 while it is not. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Die Adjustment")
	int32 GetDieSteps() const { return DieSteps; }

	/**
	 * The Population the adjustment costs (DoE::Rules::DieAdjustmentCost), paid when the request goes through: steps
	 * the Player's die-adjust Passives make free for the chosen action and tile cost nothing.
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Die Adjustment")
	int32 GetDieAdjustmentCost() const;

	/**
	 * Whether the chosen Action Die can be adjusted by Delta (+1 or -1) more, and why not: no die chosen, past
	 * MaxDieSteps (InvalidDieAdjustment), not enough Population (CannotAfford), or an action that ignores the die
	 * value (Grow, Purchase: InvalidDieAdjustment). Only a rolled Action Die is adjusted: a Free Action's chosen value
	 * never is (FreeActionAdjusted), and while a Great Person or Golden Age choice waits it is off with that reason.
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Die Adjustment")
	FDoEComposerOption GetDieAdjustOption(int32 Delta) const;

	/** The Market Sector of the chosen tile, 1 to 6; 0 while none is. */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	int32 GetChosenMarketSector() const { return ChosenMarketSector; }

	/** The chosen Market tile's id (an Acquire's); None while none is. */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	FName GetChosenMarketTile() const { return ChosenMarketTile; }

	/** The chosen Black Market tile's id (a Purchase's); None while none is. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Purchase")
	FName GetChosenBlackMarketTile() const { return ChosenBlackMarketTile; }

	/** The chosen Holding Area slot, from 1; 0 while none is. */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	int32 GetChosenHoldingAreaSlot() const { return ChosenHoldingAreaSlot; }

	/**
	 * The Market Sectors to highlight, ascending: while an Acquire is chosen, every Sector it may take from with the
	 * action value (the value's, and its neighbors' with a Passive that reaches them); empty otherwise. Local only.
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	TArray<int32> GetHighlightedMarketSectors() const;

	/**
	 * The tiles of Market Sector Sector to highlight one by one, each once: while a limited Acquire is chosen, those it may
	 * take (ADR-0010); empty otherwise, when whole Sectors are highlighted instead. Local only.
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	TArray<FName> GetHighlightedMarketTiles(int32 Sector) const;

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
	 * tile can be Built on with the action value (DoE::Rules::FindBuildableHexes); for a Chop, every Forest it can clear
	 * with the action value (DoE::Rules::FindChoppableHexes); otherwise none.
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	TArray<FIntPoint> GetHighlightedHexes() const;

	/**
	 * Whether hex (Q, R) can be chosen for the chosen Build, and why not: the rule's reason the tile cannot be Built
	 * there with the action value (DoE::Rules::CheckBuildPlacement), or the choice still missing before it.
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	FDoEComposerOption GetHexOption(int32 Q, int32 R) const;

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

	/**
	 * The Technologies offered while one waits (GetTask is Technology): the game's Technologies of the current or an earlier
	 * Era not yet learned, in the game's order, those whose prerequisite is not learned included (off, saying why). Empty otherwise.
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Technology")
	TArray<FName> GetTechnologiesShown() const;

	/** How many Technologies wait to be chosen this turn, the one being chosen now included; 0 unless GetTask is Technology. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Technology")
	int32 GetTechnologiesLeftToChoose() const;

	/** The name of a Technology, from its definition (its id if it has no display name). */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Technology")
	FText GetTechnologyName(FName TechnologyId) const;

	/** What a Technology does, in words, from its definition; empty if it has none. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Technology")
	FText GetTechnologyDescription(FName TechnologyId) const;

	/** Whether TechnologyId can be chosen now, and why not, by the same rule the server judges with (DoE::Rules::CheckTechnologyChoice). */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Technology")
	FDoEComposerOption GetTechnologyOption(FName TechnologyId) const;

	/** Chooses the Technology to learn; Confirm then sends it. Refused while GetTechnologyOption is off. */
	UFUNCTION(BlueprintCallable, Category = "Action Composer|Technology")
	bool ChooseTechnology(FName TechnologyId);

	/** The Technology chosen to learn; None while none is. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Technology")
	FName GetChosenTechnology() const { return ChosenTechnology; }

	/** The reward chosen for the Golden Age; None while none is. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Golden Age")
	EDoEGoldenAgeChoice GetChosenGoldenAgeChoice() const { return ChosenGoldenAgeChoice; }

	/** Whether Choice can be chosen as the Golden Age's reward: Gold and a Bonus Lap while a Golden Age waits (GetTask). */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Golden Age")
	FDoEComposerOption GetGoldenAgeOption(EDoEGoldenAgeChoice Choice) const;

	/** Free Action: how many Free Actions the local Player's turn has left; 0 outside the pending actions. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Free Action")
	int32 GetFreeActionsLeft() const;

	/** Free Action: the chosen value, 1 to 6; 0 while none is. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Free Action")
	int32 GetFreeActionValue() const { return FreeActionValue; }

	/**
	 * Free Action: whether Value can be chosen now, and why not: NotAFreeAction while the current pending action is a
	 * limited one, InvalidFreeActionValue outside 1-6.
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Free Action")
	FDoEComposerOption GetFreeActionValueOption(int32 Value) const;

	/** Pending action: the places (from 1) of every action waiting in the turn, Free Actions and limited ones, ascending; empty outside the pending actions. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Pending Action")
	TArray<int32> GetPendingActionPlaces() const;

	/** Pending action: whether the one at Place (from 1) can be made the current one now, and why not (NoPendingAction when none waits there). */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Pending Action")
	FDoEComposerOption GetPendingActionOption(int32 Place) const;

	/** Pending action: the place (from 1) of the current one: the one chosen, else the first; 0 outside the pending actions. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Pending Action")
	int32 GetCurrentPendingAction() const;

	/** Pending action: the kind of the current one; a Free Action outside the pending actions too (see GetCurrentPendingAction). */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Pending Action")
	EDoEPendingActionKind GetCurrentPendingActionKind() const;

	/** Pending action: whether the current one can be declined now, and why not (NoPendingAction outside the pending actions). */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Pending Action")
	FDoEComposerOption GetDeclinePendingActionOption() const;

	/** Limited Build: whether Tile Value Value can be chosen now, and why not (NotALimitedAction unless the current pending action is a limited Build, InvalidTileValue outside 1-6). */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Pending Action")
	FDoEComposerOption GetTileValueOption(int32 Value) const;

	/** Limited Build: the chosen Tile Value, 1 to 6; 0 while none is. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Pending Action")
	int32 GetChosenTileValue() const { return ChosenTileValue; }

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

	/** Grow: the Population the chosen Grow gains with its Food (DoE::Rules::GrowGain); 0 while Grow is not the chosen action. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Grow")
	int32 GetGrowPreview() const;

	/**
	 * Build: the Materials the chosen tile costs to Build (only a Wonder or a tile with Military costs any, #160); 0 while
	 * Build is not the chosen action or no tile is chosen yet. Confirm is off (CannotAfford) while the Player holds less.
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Build")
	int32 GetBuildCostPreview() const;

	/** Grow: the Food the chosen Grow spends. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Grow")
	int32 GetGrowFood() const { return GrowFood; }

	/**
	 * Grow: whether the chosen Grow can spend Food Food, and why not: Grow is not chosen (NoActionChosen), a request is
	 * on its way, it is more than a Grow may spend (InvalidGrowFood), or the Player holds too little (CannotAfford).
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Grow")
	FDoEComposerOption GetGrowFoodOption(int32 Food) const;

	/**
	 * Sell: what the chosen Sell sells and gains with the action value and the kind to sell (GetChosenSoldWareKind), as
	 * the server will judge it (CheckSell, SellGain with the game's Victory Points per Ware); all 0 while Sell is not the
	 * chosen action, no kind is chosen yet, or it would be refused.
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Sell")
	FDoESellPreview GetSellPreview() const;

	/** Trade: how many of Good the chosen Trade pays. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Trade")
	int32 GetTradeAmount(EDoETradeGood Good) const;


	/**
	 * Trade: whether one more of Good can be chosen, and why not: the total would pass the action value
	 * (TradeExceedsActionDie) or the Player holds no more (CannotAfford).
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Trade")
	FDoEComposerOption GetTradeIncreaseOption(EDoETradeGood Good) const;

	/** Trade: whether one fewer of Good can be chosen. */
	UFUNCTION(BlueprintPure, Category = "Action Composer|Trade")
	FDoEComposerOption GetTradeDecreaseOption(EDoETradeGood Good) const;

	/** Trade: the Gold the chosen goods gain, as the server will judge it (TradeGain). */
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

	/**
	 * The reason line the panels show, in Korean: the server's reason for the last refused request, else why the last
	 * board or Holding Area click was refused, else why Confirm is off; empty when none of them, or when the composer
	 * takes no input.
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	FText GetReasonText() const;

	/**
	 * Why the Action Dice and actions are off, in Korean, one line each, for what GetReasonText does not already say: a
	 * Great Person or Golden Age choice the dice wait for, and each action off for a reason of its own (such as Acquire
	 * in a Bonus Lap, or Build with an empty Holding Area), prefixed with its label. Empty when there is none.
	 */
	UFUNCTION(BlueprintPure, Category = "Action Composer")
	FText GetActionsReasonText() const;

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
	/** How many of each good the chosen Trade pays. */
	struct FTradeAmounts
	{
		int32 Food = 0;
		int32 Materials = 0;
		int32 Luxuries = 0;

		int32& operator[](EDoETradeGood Good);
		int32 operator[](EDoETradeGood Good) const;
	};

	/** The local Player, once the controller has one. */
	ADoEPlayerState* GetPlayer() const;
	ADoEGameState* GetGameState() const;

	/** The local Player's resources and Victory Points. Only while GetPlayer is set. */
	DoE::Rules::FPlayerStock GetStock() const;

	/** A tile's definition: the server's own (a listen server, offline), else the asset the Asset Manager has registered. */
	const class UDoETileDefinition* FindTileDefinition(FName TileId) const;
	/** A tile type's rules, from FindTileDefinition; unset for an unknown type (as for the Capital). */
	TOptional<DoE::Rules::FTileSpec> FindTileSpec(FName TileId) const;

	/**
	 * The checks every choice of Task opens with: off with NoInput when the composer takes no input or Task is not the
	 * one now; a Great Person or Golden Age choice waiting comes first (for the tasks after it) with its reason; off with
	 * AwaitingResult while a request is on its way.
	 */
	FDoEComposerOption JudgeInputFor(EDoEComposerTask Task) const;

	/** The task the action choices (actions, their targets) belong to now: a pending action, else an Action Die. */
	EDoEComposerTask GetActionTask() const;

	/** Whether a choice the turn cannot go on without (a Great Person, a Golden Age) waits: every action is off until it is made. */
	FDoEComposerOption JudgePendingChoices() const;

	/**
	 * Whether a Purchase is open now, by the replicated state, judged as the server does (UDoEPurchaseAbility): the
	 * Player's turn (TurnNotActive otherwise), no Great Person or Golden Age choice waiting, no request on its way, no
	 * Purchase yet this Round, a tile in the Black Market and the Gold (DoE::Rules::PurchaseCost). Needs no die or value.
	 */
	FDoEComposerOption JudgePurchaseOpen() const;

	/**
	 * Whether the chosen Acquire or Purchase has its tile: a Market tile (NoMarketTileChosen) or a Black Market tile
	 * (NoBlackMarketTileChosen).
	 */
	FDoEComposerOption JudgeTileChosen() const;

	/** Whether the Black Market tile TileId can be Purchased, discarding DiscardSlot from HoldingArea (CheckPurchase). */
	FDoEComposerOption JudgePurchase(FName TileId, int32 DiscardSlot, const DoE::Rules::FHoldingArea& HoldingArea) const;

	/** Whether the Market tile TileId in Sector can be Acquired with the action value, discarding DiscardSlot from HoldingArea. */
	FDoEComposerOption JudgeAcquire(int32 Sector, FName TileId, int32 DiscardSlot, const DoE::Rules::FHoldingArea& HoldingArea) const;

	/** The Market Sectors, ascending, that an Acquire with action value Value may take from (AcquireSectorReach); none for 0. */
	TArray<int32> GetMarketSectorsInReach(int32 Value) const;

	/** Whether some Market tile in reach of the action value can be Acquired (a Great Person cannot, an empty Sector holds none). */
	bool HasAcquirableMarketTile() const;

	/**
	 * The current pending action, in the rules' form: the first waiting of the current one's kind, as the server spends
	 * and judges by the first of a kind (SpendPendingAction); unset outside the pending actions.
	 */
	TOptional<DoE::Rules::FPendingAction> FindCurrentPendingAction() const;

	/** Whether the current pending action is a limited one (ADR-0010), which pays only for its own action. */
	bool IsLimitedActionCurrent() const;

	/** Whether the current pending action is a Free Action. */
	bool IsFreeActionCurrent() const;

	/** Whether the current pending action is a limited Build. */
	bool IsLimitedBuildCurrent() const;

	/** The action a pending action of Kind is taken as: a limited Acquire's is Acquire, a limited Build's Build, a limited Sell's Sell; None for a Free Action, which takes any. */
	static EDoEComposedAction GetPendingActionComposedAction(EDoEPendingActionKind Kind);

	/** The opening checks of a Trade choice: Trade chosen, no request on its way. */
	FDoEComposerOption JudgeTradeInput() const;

	/** Whether a Grow may spend Food Food, by the rules and the Player's holdings. */
	FDoEComposerOption JudgeGrowFood(int32 Food) const;

	/** Whether the action is paid by an Action Die (all but Purchase). */
	static bool SpendsActionDie(EDoEComposedAction Action);


	/** Whether the action takes a Holding Area slot: the slot to discard for an Acquire or a Purchase, the tile for a Build. */
	static bool UsesHoldingAreaSlot(EDoEComposedAction Action);

	/** The Event.Action.* tag of the action Ability that carries out Action; empty for None. */
	static FGameplayTag GetActionEventTag(EDoEComposedAction Action);

	/** Whether the action's outcome depends on the die value, so adjusting the die means something (not Grow nor Purchase). */
	static bool UsesDieValue(EDoEComposedAction Action);

	/** After an adjustment: drops the Market tile (and discard slot) and the hex the new value no longer reaches. */
	void DropTargetsOutOfReach();

	/** The Event.Action.* tag that asks the server for what Confirm sends now: the task's choice, else the chosen action. */
	FGameplayTag GetConfirmEventTag() const;

	/** Sends a request the way requests leave (RequestSender, else ServerRequestAction), waiting for its result. */
	void SendRequest(FGameplayTag EventTag, const FDoEActionTargetData& Request);

	/** The arguments of the chosen request. */
	FDoEActionTargetData MakeRequest() const;

	/** The chosen Trade as the rules core takes it, with Delta more of Good. */
	DoE::Rules::FTradeRequest MakeTradeRequest(EDoETradeGood Good = EDoETradeGood::Food, int32 Delta = 0) const;

	/** Whether the chosen Trade, with Delta more of Good, is allowed and affordable; why not otherwise. */
	FDoEComposerOption JudgeTrade(EDoETradeGood Good = EDoETradeGood::Food, int32 Delta = 0) const;

	/** Whether the Player's Holding Area is full, so an Acquire or a Purchase must discard. */
	bool IsHoldingAreaFull() const;

	/** The rules of the tile in the chosen Holding Area slot; unset while none is chosen or it has no valid definition. */
	TOptional<DoE::Rules::FTileSpec> GetChosenBuildTileSpec() const;

	/**
	 * The die steps the Player's die-adjust Passives make free for the chosen action and its chosen tile
	 * (DoE::Rules::FreeDieSteps). While the tile, or the action itself, is not chosen yet, the most any choice could get.
	 */
	int32 GetFreeDieSteps() const;

	/** The Wares of the chosen Storehouse Sector, from the replicated Storehouse; empty while none is chosen. */
	TArray<DoE::Rules::FWare> GetChosenSectorWares() const;

	/** The kept Ware kinds a request names: the chosen ones while a keep step is asked, none otherwise. */
	TArray<FName> GetRequestKeptWareTypes() const;

	/** The first held Ware kind the Sell can sell (IsSellable); None when none is. */
	FName FindFirstSellableKind() const;
	/** Whether the Sell being put together can sell the held Wares of Held: any kind for a limited Sell, else those of the action value's number. */
	bool IsSellable(const DoE::Rules::FStockpileSlot& Held) const;
	/** The Sell rule for selling Kind: CheckLimitedSell for a limited Sell, else CheckSell with the action value. */
	DoE::Rules::EActionRejection CheckSellOf(FName Kind) const;
	/** Every Forest a Chop with the action value can clear (DoE::Rules::FindChoppableHexes), X = Q, Y = R; none without a value. */
	TArray<FIntPoint> FindChoppableHexes() const;

	/** Whether the Player's Holding Area holds any tile. */
	bool HasHoldingAreaTile() const;

	/** Drops the chosen action's targets: the Market or Black Market tile, the Holding Area slot, the hex and the Trade. */
	void ClearTargets();

	/** Drops every choice and any reason shown, and the wait for a result. */
	void ClearSelection();

	/** A choice changed: drops the last refusal's reason and the refused click's, which were about the choices before. */
	void NoteChoiceChanged();

	/** A board or Holding Area click was refused: keeps why, to show it (GetReasonText). */
	void NoteClickRefused(const FDoEComposerOption& Refused);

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

	/** The Player learned a Technology or has a new one to choose: what was chosen is done with. */
	UFUNCTION()
	void HandleTechnologiesChanged(ADoEPlayerState* Player);

	/** The game's Technologies, from their definitions (the server's own, else the Asset Manager's); unknown ones are left out. */
	TArray<DoE::Rules::FTechnologySpec> GetTechnologySpecs() const;

	/** A Technology's definition: the server's own (a listen server, offline), else the asset the Asset Manager has registered. */
	const class UDoETechnologyDefinition* FindTechnologyDefinition(FName TechnologyId) const;

	/** The progress changed: a Great Person chosen for (or newly earned) ends the choice made for the one shown before. */
	UFUNCTION()
	void HandleProgressChanged();

	/**
	 * The Market, the Player's Holding Area or Territory changed (on a client it can arrive after the result that caused
	 * it): what is on and the highlights may have changed with it.
	 */
	UFUNCTION()
	void HandleBoardChanged();

	UFUNCTION()
	void HandleHoldingsChanged(ADoEPlayerState* Player);

	/** The Player's Gold changed: whether a Purchase (and a Trade's or adjustment's cost) is affordable may have changed. */
	void HandleGoldChanged(const struct FOnAttributeChangeData& Change);

	/**
	 * Whether the Player has Purchased this Round changed: a Purchase that went through (the request's effect, as it
	 * spends no die) ends the Purchase chosen. The die (or Free Action value) chosen before it stays, so the turn goes on
	 * from there.
	 */
	UFUNCTION()
	void HandlePurchasedChanged(ADoEPlayerState* Player);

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
	FName ChosenBlackMarketTile;
	int32 ChosenHoldingAreaSlot = 0;
	TOptional<FIntPoint> ChosenHex;
	/** The Storehouse Sector a Ship's Build takes, 1 to 6; 0 while none is chosen. */
	int32 ChosenStorehouseSector = 0;
	/** The Ware kinds a Ship's Build keeps when its Sector overflows the Stockpile, in the order chosen. */
	TArray<FName> KeptWareTypes;
	/** The Ware kind chosen to sell when two match; None while none is (GetChosenSoldWareKind fills in a lone match). */
	FName ChosenSoldWareKind;
	bool bAwaitingResult = false;
	/** The Action Die the request awaited pays with; 0 for one that spends none. Its Used tag is the request's effect. */
	int32 AwaitedDie = 0;
	EDoEGreatPersonChoice ChosenGreatPersonChoice = EDoEGreatPersonChoice::None;
	EDoEGoldenAgeChoice ChosenGoldenAgeChoice = EDoEGoldenAgeChoice::None;
	/** The Technology chosen to learn; None while none is. */
	FName ChosenTechnology;
	/** The value chosen for a Free Action, 1 to 6; 0 while none is. */
	int32 FreeActionValue = 0;
	/** The place (from 1) of the pending action chosen as the current one; 0 while none is (the first is then current). */
	int32 ChosenPendingAction = 0;
	/** The Tile Value chosen for a limited Build, 1 to 6; 0 while none is. */
	int32 ChosenTileValue = 0;
	/** The pending actions (Free Actions and limited ones) left as last seen, to tell when one was used or declined. */
	int32 SeenPendingActions = 0;
	/** The Technology choices left as last seen, to tell when one was made or a Build left one. */
	int32 SeenTechnologyChoices = 0;
	/**
	 * Whether the request awaited uses or declines a pending action. Its effect shows as a progress change even when the
	 * count stays (a Free Action Build of a Settlement earns the next one), so any progress change is its result.
	 */
	bool bAwaitingPendingActionResult = false;
	/** The Great People waiting as last seen, to tell when one was chosen for. */
	TArray<FName> SeenGreatPersonChoices;
	EDoEActionRejection LastRejection = EDoEActionRejection::None;
	/** Why the last board or Holding Area click was refused; on (no reason) once a choice is taken. */
	FDoEComposerOption RefusedClick = FDoEComposerOption::On();

	FTradeAmounts TradeAmounts;
	int32 GrowFood = 0;
};
