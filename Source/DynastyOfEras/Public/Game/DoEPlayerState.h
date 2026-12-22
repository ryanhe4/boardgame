#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "GameFramework/PlayerState.h"
#include "Data/DoEDataTypes.h"
#include "Data/DoETechnologyDefinition.h"
#include "Game/DoEReplicatedTypes.h"
#include "GAS/DoEActionHost.h"
#include "Rules/DoEActions.h"
#include "DoEPlayerState.generated.h"

class UAbilitySystemComponent;
class UDoEActionAbility;
class UDoEAttributeSet;
struct FGameplayCueParameters;

/**
 * Why the server action entry point did not carry out an action. After the entry point's own reasons come
 * the action rules' reasons, in the order of DoE::Rules::EActionRejection, then the Abilities' own.
 */
UENUM(BlueprintType)
enum class EDoEActionRejection : uint8
{
	None,
	/** Called somewhere other than the server. */
	NotServer,
	/** The event tag is not a child of Event.Action. */
	NotActionEvent,
	/** An Ability handles the action, but the Player does not own State.Turn.Active. */
	TurnNotActive,
	/** No granted Ability accepted the event: none triggers on it, on turn or off, or its own activation checks failed. */
	NoAbilityActivated,

	// Action rules: the same names, in the same order, as DOE_ACTION_RULE_REJECTIONS (Rules/DoEActions.h)
	InvalidActionDie,
	ActionDieUsed,
	CannotAfford,
	GoldenAgeChoicePending,
	NoAcquireInBonusLap,
	InvalidMarketSector,
	SectorDoesNotMatchDie,
	TileNotInSector,
	TileNotAcquirable,
	HoldingAreaFull,
	InvalidDiscardSlot,
	EmptyHoldingAreaSlot,
	HexOffTerritory,
	HexOccupied,
	TileNotPlaceable,
	TerrainNotAllowed,
	SettlementTooClose,
	BuildingAlreadyInCityRing,
	LivestockInCityRing,
	CityRingHoldsLivestock,
	NoConnectingNeighbor,
	NothingToTrade,
	TradeExceedsActionDie,
	InvalidDieAdjustment,
	NoFreeAction,
	InvalidFreeActionValue,
	FreeActionAdjusted,
	NotAFreeAction,
	NoLimitedAction,
	NotALimitedAction,
	TileNotAllowed,
	NoGreatPersonChoice,
	GreatPersonChoiceNotAllowed,
	PantheonFull,
	GreatPersonChoicePending,
	AlreadyPurchasedThisRound,
	TileNotInBlackMarket,
	InvalidStorehouseSector,
	InvalidKeptWareTypes,
	NoWaresOfNumber,
	NoSellAsFreeAction,
	InvalidSoldWareKind,
	InvalidGrowFood,
	NotForest,
	ForestNotNextToTile,
	ChopNumberMismatch,
	NoChopAsFreeAction,
	TechnologyChoicePending,
	NoTechnologyChoice,
	UnknownTechnology,
	TechnologyAlreadyLearned,
	TechnologyOfLaterEra,
	TechnologyPrerequisiteNotLearned,
	InvalidTileValue,

	// Action Abilities
	/** The request carries no action target data, or lacks a field the action needs (such as Build's hex). */
	MissingActionData,
	/** The Player has no Territory, or no action host (Market and tile definitions) was set. */
	GameNotReady,
	/** The tile has no definition, or its definition is invalid. */
	UnknownTile,
	/** A Golden Age claim chose neither Gold nor a Bonus Lap turn. */
	InvalidGoldenAgeChoice,
};

/** The entry point reason for an action rules reason. */
DYNASTYOFERAS_API EDoEActionRejection ToActionRejection(DoE::Rules::EActionRejection Rejection);

/** Outcome of the server action entry point. */
USTRUCT(BlueprintType)
struct FDoEActionResult
{
	GENERATED_BODY()

	/** Why the action was not carried out; None exactly when it was (see IsActivated). */
	UPROPERTY(BlueprintReadOnly, Category = "Action")
	EDoEActionRejection Rejection = EDoEActionRejection::None;

	/** Whether an action Ability activated and carried out the action. Blueprints use ADoEPlayerState::IsActionActivated. */
	bool IsActivated() const { return Rejection == EDoEActionRejection::None; }
};

/** One Great Person kept in a Pantheon, with its Passive, so clients judge the rules without the tile definitions. */
USTRUCT(BlueprintType)
struct FDoEPantheonEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Great People")
	FName GreatPersonId;

	UPROPERTY(BlueprintReadOnly, Category = "Great People")
	FDoEGreatPersonPassive Passive;
};

/**
 * One Technology a Player learned, with its effect, so clients judge the rules (such as Chop and Ship previews) without
 * the Technology definitions, like a Pantheon entry.
 */
USTRUCT(BlueprintType)
struct FDoELearnedTechnology
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Technologies")
	FName TechnologyId;

	UPROPERTY(BlueprintReadOnly, Category = "Technologies")
	FDoETechnologyEffect Effect;
};

/** A Player's Seat and the Player Color it gives them, replicated together so a client never sees one without the other. */
USTRUCT(BlueprintType)
struct FDoEPlayerSeat
{
	GENERATED_BODY()

	/** 0 for the first Player in the starting play order and so on; INDEX_NONE before the game starts. */
	UPROPERTY(BlueprintReadOnly, Category = "Seat")
	int32 Seat = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Seat")
	FLinearColor PlayerColor = FLinearColor::White;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDoEOnPlayerHoldingsChanged, ADoEPlayerState*, Player);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDoEOnPlayerPurchasedChanged, ADoEPlayerState*, Player);

/**
 * Fired on the server after an action Ability carried out an action: the acting Player, the action's event tag, and
 * whether the action can end the turn or restart its timer (UDoEActionAbility::AffectsTurn).
 */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FDoEOnActionActivated, ADoEPlayerState& /*Player*/, const FGameplayTag& /*EventTag*/,
	bool /*bAffectsTurn*/);

/**
 * PlayerState C++ base (ADR-0004). Owns the Player's AbilitySystemComponent;
 * Owner and Avatar are both this PlayerState (the Leader pawn is never the Avatar).
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API ADoEPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	ADoEPlayerState();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	/** Keeps this PlayerState as inactive while SetKeptOnDisconnect is set; otherwise destroys it as usual. */
	virtual void OnDeactivated() override;
	/** Brings a kept PlayerState back into play under its new controller. */
	virtual void OnReactivated() override;

	/**
	 * The server action entry point: the single way an action reaches GAS, for the
	 * PlayerController Server RPC and for AI players alike. Rejects tags outside
	 * Event.Action.*, builds the gameplay event data itself (instigator and target are
	 * this PlayerState, never caller-provided) and hands the event to this Player's ASC.
	 * Only the FDoEActionTargetData entries of TargetData reach the Ability, unchanged;
	 * entries of any other target data type are dropped.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Action")
	FDoEActionResult HandleActionOnServer(FGameplayTag EventTag, const FGameplayAbilityTargetDataHandle& TargetData = FGameplayAbilityTargetDataHandle());

	/** Fires after HandleActionOnServer carried out an action, so the GameMode can end the turn. Server only. */
	FDoEOnActionActivated OnActionActivated;

	/** Whether the action described by Result activated an Ability. */
	UFUNCTION(BlueprintPure, Category = "Action")
	static bool IsActionActivated(const FDoEActionResult& Result) { return Result.IsActivated(); }

	/**
	 * Starts or ends this Player's turn by granting or removing State.Turn.Active, which action
	 * Abilities require. Server only; the tag replicates to every client. Idempotent.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Turn")
	void SetTurnActive(bool bActive);

	/**
	 * Marks Action Die 1 or 2 as having paid for an action this turn (State.ActionDie.N.Used).
	 * Server only; the tag replicates to every client. Idempotent. Returns false for any other die.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Turn")
	bool MarkActionDieUsed(int32 DieIndex);

	/** Which Action Dice have paid for an action this Round, from the State.ActionDie.N.Used tags. */
	DoE::Rules::FUsedActionDice GetUsedActionDice() const;

	/** Whether this Player rolled a Golden Age and has not claimed it yet (State.GoldenAge.Pending). */
	bool IsGoldenAgePending() const;

	/** Whether this Player took this Round's Golden Age as a Bonus Lap turn (State.GoldenAge.BonusLap). */
	UFUNCTION(BlueprintPure, Category = "Turn")
	bool HasChosenBonusLap() const;

	/** Whether this Player is taking a Bonus Lap turn (State.BonusLap.Turn): one new Action Die, and no Acquire. */
	UFUNCTION(BlueprintPure, Category = "Turn")
	bool IsBonusLapTurn() const;

	/** Frees both Action Dice for a new turn. Server only; the change replicates to every client. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Turn")
	void ClearActionDiceUsed();

	/**
	 * Starts this Player's Round with a roll (from FGameFlow::RollActionDice): sets both Action Die values,
	 * frees both Action Dice, and grants State.GoldenAge.Pending exactly when the roll is a Golden Age. A
	 * Golden Age, Bonus Lap choice or Bonus Lap turn left over from the last Round is dropped. Server only.
	 */
	void ApplyActionDiceRoll(const DoE::Rules::FActionDiceRoll& Roll);

	/**
	 * Starts this Player's Bonus Lap turn with the new Action Die the flow rolled for it (FGameFlow::RollBonusLapDie): sets
	 * Action Die 1 to DieValue and frees it, marks Action Die 2 used, and grants State.BonusLap.Turn until the next Round's
	 * roll. Judges no Golden Age. The usual die checks, adjustments, costs and Used marks then apply to the new die.
	 * Server only.
	 */
	void StartBonusLapTurn(int32 DieValue);

	/** Sets a turn-state tag (State.*) to present or absent, replicated to every client. Server only. Idempotent. */
	void SetStateTag(const FGameplayTag& Tag, bool bPresent);

	/** Gives this Player the game's Market and tile definitions, which Acquire and Build need. Server only. */
	void SetActionHost(TScriptInterface<IDoEActionHost> Host) { ActionHost = Host; }
	IDoEActionHost* GetActionHost() const { return ActionHost.GetInterface(); }

	/** Creates this Player's starting Territory, Capital at the center. Returns false, changing nothing, if the map is not a valid Territory map. */
	bool InitTerritory(const DoE::Rules::FTerritoryMap& Map);
	/**
	 * This Player's Territory; null until InitTerritory. On clients it is rebuilt from the replicated
	 * GetTerritoryState, so the same rules (such as FindBuildableHexes) work there.
	 */
	const DoE::Rules::FTerritory* GetTerritory() const { return Territory.GetPtrOrNull(); }
	/** For the action Abilities on the server. The change replicates once the action completes (HandleActionOnServer). */
	DoE::Rules::FTerritory* GetMutableTerritory() { return Territory.GetPtrOrNull(); }

	/** This Player's Holding Area; on clients, rebuilt from the replicated slots. */
	const DoE::Rules::FHoldingArea& GetHoldingArea() const { return HoldingArea; }
	/** For the action Abilities on the server. The change replicates once the action completes (HandleActionOnServer). */
	DoE::Rules::FHoldingArea& GetMutableHoldingArea() { return HoldingArea; }

	/** This Player's Stockpile of Wares; on clients, rebuilt from the replicated slots. */
	const DoE::Rules::FStockpile& GetStockpile() const { return Stockpile; }
	/** For the action Abilities on the server. The change replicates once the action completes (HandleActionOnServer). */
	DoE::Rules::FStockpile& GetMutableStockpile() { return Stockpile; }

	/**
	 * The rules that can differ for this Player, which every action rule and rule query for this Player takes: the
	 * normal rules changed by the Passives of the Great People in their Pantheon and by the Technologies they learned.
	 * Works on clients too: the Pantheon and the learned Technologies replicate with their effects.
	 */
	DoE::Rules::FRuleModifiers GetRuleModifiers() const;

	/**
	 * The Great People this Player keeps in their Pantheon (ADR-0006), as tile ids in the order kept: at most
	 * DoE::Rules::PantheonSize, never released. Replicated to every client with their Passives, so the rules read it there too.
	 */
	UFUNCTION(BlueprintPure, Category = "Great People")
	TArray<FName> GetPantheon() const;

	/**
	 * Every Great Person this Player has earned at a City Completion, as tile ids in the order earned, whatever they
	 * chose for it: spent, kept or used now. Replicated to every client, so other Players see who received whom.
	 */
	UFUNCTION(BlueprintPure, Category = "Great People")
	const TArray<FName>& GetReceivedGreatPeople() const { return ReceivedGreatPeople; }

	/** Records that this Player earned a Great Person. Returns false, changing nothing, off the server or for None. Server only. */
	bool AddReceivedGreatPerson(FName GreatPersonId);

	/**
	 * Every Ware kind this Player has Sold this game, each once, in the order first Sold. Replicated to every client,
	 * like the Stockpile it came from; end-game scoring Passives count it.
	 */
	UFUNCTION(BlueprintPure, Category = "Wares")
	const TArray<FName>& GetSoldWareKinds() const { return SoldWareKinds; }

	/** How many Wares this Player has Sold this game, of every kind. Replicated to every client; end-game scoring Passives count it. */
	UFUNCTION(BlueprintPure, Category = "Wares")
	int32 GetSoldWares() const { return SoldWares; }

	/**
	 * This Player's Victory Points so far, by source. Kept on the server only: clients get it with the final results
	 * (ADoEGameState::GetFinalResults).
	 */
	const FDoEVictoryPointBreakdown& GetVictoryPointBreakdown() const { return VictoryPointBreakdown; }

	/** Counts Amount (negative for a loss) under Source. Call it with every change of the VictoryPoints attribute. Server only. */
	void RecordVictoryPoints(EDoEVictoryPointSource Source, int32 Amount) { VictoryPointBreakdown.Add(Source, Amount); }

	/** Tallies a Sell of NumWares Wares of Kind (GetSoldWareKinds, GetSoldWares). Does nothing off the server, for None or for no Wares. Server only. */
	void RecordSell(FName Kind, int32 NumWares);

	/**
	 * Keeps a Great Person in this Player's Pantheon for good, with its Passive, which applies from now on. Returns
	 * false, changing nothing, off the server, for None, or if the Pantheon is full. Does not judge whether the Great
	 * Person has a Passive: the choice Ability does. Server only.
	 */
	bool KeepInPantheon(FName GreatPersonId, const FDoEGreatPersonPassive& Passive = FDoEGreatPersonPassive());

	/**
	 * Whether this Player has Purchased from the Black Market this Round: at most once a Round. Replicated to every
	 * client, so the UI can tell whether a Purchase is still open. The GameMode sets it, and clears it when a Round starts.
	 */
	UFUNCTION(BlueprintPure, Category = "Black Market")
	bool HasPurchasedThisRound() const { return bPurchasedThisRound; }

	/** Sets HasPurchasedThisRound. Server only. */
	void SetPurchasedThisRound(bool bPurchased);

	/** HasPurchasedThisRound changed: set by a Purchase, cleared when a Round starts. Fires on the server and on every client. */
	UPROPERTY(BlueprintAssignable, Category = "Black Market")
	FDoEOnPlayerPurchasedChanged OnPurchasedThisRoundChanged;

	/** This Player's Seat (GLOSSARY): 0 for the first Player in the starting play order and so on; INDEX_NONE before the game starts. */
	UFUNCTION(BlueprintPure, Category = "Seat")
	int32 GetSeat() const { return SeatState.Seat; }

	/** This Player's Player Color, drawn from the palette by Seat; white before the game starts. */
	UFUNCTION(BlueprintPure, Category = "Seat")
	FLinearColor GetPlayerColor() const { return SeatState.PlayerColor; }

	/**
	 * Gives this Player their Seat and Player Color for the whole game. Returns false, changing nothing, off the server,
	 * for a negative Seat, or if this Player already has a Seat. Server only.
	 */
	bool AssignSeat(int32 Seat, const FLinearColor& PlayerColor);

	/** The Seat and Player Color were set: fires on the server when assigned and on clients when they arrive. */
	UPROPERTY(BlueprintAssignable, Category = "Seat")
	FDoEOnPlayerHoldingsChanged OnSeatChanged;

	/** The replicated Territory, for Blueprints and presentation. Empty until InitTerritory. */
	UFUNCTION(BlueprintPure, Category = "Territory")
	const FDoETerritoryState& GetTerritoryState() const { return TerritoryState; }

	/**
	 * The Military on this Player's Territory: every placed tile's, added up (DoE::Rules::TerritoryMilitary). Kept by
	 * the server whenever the Territory is published and replicated to every client, since every Player's is public.
	 * 0 until the Player has an action host to name the tiles' rules.
	 */
	UFUNCTION(BlueprintPure, Category = "Territory")
	int32 GetMilitary() const { return Military; }

	/**
	 * The Science on this Player's Territory: every placed tile's, added up (DoE::Rules::TerritoryScience), which earns
	 * Technologies at the thresholds (DoE::Rules::ScienceThresholds). Kept and replicated like GetMilitary.
	 */
	UFUNCTION(BlueprintPure, Category = "Territory")
	int32 GetScience() const { return Science; }

	/**
	 * The Technologies this Player has learned (ADR-0009), as ids in the order learned. Replicated to every client, since
	 * every Player's are public, and kept across a reconnect.
	 */
	UFUNCTION(BlueprintPure, Category = "Technologies")
	TArray<FName> GetLearnedTechnologies() const;

	/**
	 * Learns TechnologyId, whose effect is Effect (applied from now on, also in clients' rules). Returns false, changing
	 * nothing, off the server, for None, or for one already learned. Does not judge whether it can be learned, nor use up
	 * the choice: the choice Ability does both. The choices left are turn state (FGameFlow::GetTechnologyChoices). Server only.
	 */
	bool LearnTechnology(FName TechnologyId, const FDoETechnologyEffect& Effect);

	/** The learned Technologies changed: fires on the server and on every client. */
	UPROPERTY(BlueprintAssignable, Category = "Technologies")
	FDoEOnPlayerHoldingsChanged OnTechnologiesChanged;

	/** The replicated Holding Area: the tile id in slot 1 at index 0 and so on, one entry per slot, None for an empty slot. */
	UFUNCTION(BlueprintPure, Category = "Territory")
	const TArray<FName>& GetHoldingAreaSlots() const { return HoldingAreaSlots; }

	/**
	 * While set (the GameMode sets it for a game in progress), a disconnect keeps this PlayerState as inactive
	 * instead of destroying it, so the Player can reconnect into it. Server only.
	 */
	void SetKeptOnDisconnect(bool bKeep) { bKeptOnDisconnect = bKeep; }

	/**
	 * Executes a presentation GameplayCue about a change to this Player's Territory (such as a Build) once the
	 * change has gone out to clients: publishes the Territory and Holding Area now and executes the cue on the next
	 * server frame, so a client's cue Notify already finds the new state in GetTerritory. Server only.
	 */
	void ExecuteTerritoryCue(const FGameplayTag& CueTag, const FGameplayCueParameters& Parameters);

	/**
	 * The replicated Stockpile: slot 1 at index 0 and so on, DoE::Rules::FStockpile::NumSlots entries, an empty slot
	 * with Count 0. Public information, like the Holding Area.
	 */
	UFUNCTION(BlueprintPure, Category = "Wares")
	const TArray<FDoEStockpileSlot>& GetStockpileSlots() const { return StockpileSlots; }

	/** Republishes this Player's replicated mirrors (Territory, Holding Area, Stockpile) after a server-side change. Server only. */
	void PublishPlayerMirrors();

	/** The Territory changed: fires on the server when published and on clients when it arrives. */
	UPROPERTY(BlueprintAssignable, Category = "Territory")
	FDoEOnPlayerHoldingsChanged OnTerritoryChanged;

	/** The Holding Area changed: fires on the server when published and on clients when it arrives. */
	UPROPERTY(BlueprintAssignable, Category = "Territory")
	FDoEOnPlayerHoldingsChanged OnHoldingAreaChanged;

	/** The Stockpile may have changed: fires on the server when published and on clients when it arrives. */
	UPROPERTY(BlueprintAssignable, Category = "Wares")
	FDoEOnPlayerHoldingsChanged OnStockpileChanged;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Called by an action Ability that refuses the action it was triggered for, so the entry point can report why. */
	void RejectCurrentAction(EDoEActionRejection Rejection) { CurrentActionRejection = Rejection; }
	/** Called by an action Ability that carried out the action it was triggered for, with its AffectsTurn. */
	void CompleteCurrentAction(bool bAffectsTurn) { bCurrentActionAffectsTurn = bAffectsTurn; }

	/** Action Abilities granted to this Player when it begins play on the server. By default every C++ action Ability. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Action")
	TArray<TSubclassOf<UDoEActionAbility>> ActionAbilities;

protected:
	virtual void PostInitializeComponents() override;

	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UDoEAttributeSet> AttributeSet;

	UPROPERTY()
	TScriptInterface<IDoEActionHost> ActionHost;

	UFUNCTION()
	void OnRep_TerritoryState();

	UFUNCTION()
	void OnRep_HoldingAreaSlots();

	UFUNCTION()
	void OnRep_StockpileSlots();

	TOptional<DoE::Rules::FTerritory> Territory;
	DoE::Rules::FHoldingArea HoldingArea;
	DoE::Rules::FStockpile Stockpile;

	UPROPERTY(ReplicatedUsing = OnRep_StockpileSlots)
	TArray<FDoEStockpileSlot> StockpileSlots;

	UPROPERTY(ReplicatedUsing = OnRep_TerritoryState)
	FDoETerritoryState TerritoryState;

	/** Arrives with the Territory it is counted from, and is announced the same way, on OnTerritoryChanged. */
	UPROPERTY(ReplicatedUsing = OnRep_Military)
	int32 Military = 0;

	UFUNCTION()
	void OnRep_Military();

	/** Arrives with the Territory it is counted from, and is announced the same way, on OnTerritoryChanged. */
	UPROPERTY(ReplicatedUsing = OnRep_Science)
	int32 Science = 0;

	UFUNCTION()
	void OnRep_Science();

	UFUNCTION()
	void OnRep_Technologies();

	UPROPERTY(ReplicatedUsing = OnRep_Technologies)
	TArray<FDoELearnedTechnology> LearnedTechnologies;

	UPROPERTY(ReplicatedUsing = OnRep_HoldingAreaSlots)
	TArray<FName> HoldingAreaSlots;

	UFUNCTION()
	void OnRep_SeatState();

	UPROPERTY(ReplicatedUsing = OnRep_SeatState)
	FDoEPlayerSeat SeatState;

	UPROPERTY(Replicated)
	TArray<FDoEPantheonEntry> Pantheon;

	UPROPERTY(Replicated)
	TArray<FName> ReceivedGreatPeople;

	UPROPERTY(Replicated)
	TArray<FName> SoldWareKinds;

	UPROPERTY(Replicated)
	int32 SoldWares = 0;

	/** Not replicated (GetVictoryPointBreakdown). */
	UPROPERTY()
	FDoEVictoryPointBreakdown VictoryPointBreakdown;

	UFUNCTION()
	void OnRep_PurchasedThisRound();

	UPROPERTY(ReplicatedUsing = OnRep_PurchasedThisRound)
	bool bPurchasedThisRound = false;

	bool bKeptOnDisconnect = false;

	/** Whether a granted action Ability triggers on EventTag, whether or not it may activate now. */
	bool HasActionAbilityFor(const FGameplayTag& EventTag) const;

	/** The refusal an action Ability reported while HandleActionOnServer dispatched the current action. */
	TOptional<EDoEActionRejection> CurrentActionRejection;

	/** The AffectsTurn the action Ability reported while HandleActionOnServer dispatched the current action. */
	bool bCurrentActionAffectsTurn = true;
};
