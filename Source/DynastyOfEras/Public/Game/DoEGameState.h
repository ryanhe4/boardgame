#pragma once

#include "CoreMinimal.h"
#include "Data/DoEDataTypes.h"
#include "GameFramework/GameStateBase.h"
#include "Rules/DoEWares.h"
#include "DoEGameState.generated.h"

class ADoEPlayerState;
namespace DoE::Rules { struct FPendingAction; }
class UDoEBarbarianDefinition;
class UDoELeaderDefinition;

/** Where the game as a whole stands. */
UENUM(BlueprintType)
enum class EDoEGamePhase : uint8
{
	/** Players are joining; no Era has started. */
	WaitingToStart,
	InProgress,
	/** The last Round of the last Era is over and the winners are decided. */
	GameOver,
};

/** One place of the Play Order Track. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEPlayOrderPlace
{
	GENERATED_BODY()

	/** The Players on this place, top first. */
	UPROPERTY(BlueprintReadOnly, Category = "Game")
	TArray<TObjectPtr<ADoEPlayerState>> Players;

	/** The Player a Great Person keeps on top of this place until they leave it, always Players[0]; null if none is. */
	UPROPERTY(BlueprintReadOnly, Category = "Game")
	TObjectPtr<ADoEPlayerState> KeptOnTop;
};

/** One Ware. Mirrors DoE::Rules::FWare. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEWare
{
	GENERATED_BODY()

	/** The Ware kind's id: its UDoEWareDefinition's name. */
	UPROPERTY(BlueprintReadOnly, Category = "Wares")
	FName WareType;

	/** The die number, 1 to 6, it is Sold with. */
	UPROPERTY(BlueprintReadOnly, Category = "Wares")
	int32 Number = 0;

	bool operator==(const FDoEWare& Other) const { return WareType == Other.WareType && Number == Other.Number; }

	static FDoEWare FromRules(const DoE::Rules::FWare& Ware) { return { Ware.Type, Ware.Number }; }
	DoE::Rules::FWare ToRules() const { return { WareType, Number }; }
};

/** The Wares in one Storehouse Sector, oldest first. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEStorehouseSector
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Wares")
	TArray<FDoEWare> Wares;
};

/** The kind of an action a Build Effect left waiting in the active Player's turn. Mirrors DoE::Rules::EPendingActionKind. */
UENUM(BlueprintType)
enum class EDoEPendingActionKind : uint8
{
	/** An action of any kind, with any die value the Player picks. */
	FreeAction,
	/** A Build from the Holding Area that skips only the Tile Value condition, with a Tile Value the Player picks. */
	LimitedBuild,
	/** A Sell of every Ware of one kind the Player picks, whatever its number, without an Action Die (ADR-0010). */
	LimitedSell,
	/** A limited Acquire: without an Action Die, from any Market Sector, of a tile its targets allow (ADR-0010). */
	LimitedAcquire,
};

/**
 * An action a Build Effect left waiting in the active Player's turn (ADR-0010). Mirrors DoE::Rules::FPendingAction. Its
 * targets are the tiles matching any one entry of TargetCategories, TargetTileIds or TargetTraits; with all three empty,
 * any tile its kind allows.
 */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEPendingAction
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Game")
	EDoEPendingActionKind Kind = EDoEPendingActionKind::FreeAction;

	/** The tile categories the action may target. */
	UPROPERTY(BlueprintReadOnly, Category = "Game")
	TArray<EDoETileCategory> TargetCategories;

	/** The tile ids of the tile types the action may target. */
	UPROPERTY(BlueprintReadOnly, Category = "Game")
	TArray<FName> TargetTileIds;

	/** The Tile.Trait.* tag names whose tiles the action may target. */
	UPROPERTY(BlueprintReadOnly, Category = "Game")
	TArray<FName> TargetTraits;

	/** Whether it is a limited action: every kind but a Free Action. */
	bool IsLimited() const { return Kind != EDoEPendingActionKind::FreeAction; }

	/** Whether it names no target, so it may target any tile its kind allows. */
	bool HasNoTargets() const { return TargetCategories.IsEmpty() && TargetTileIds.IsEmpty() && TargetTraits.IsEmpty(); }

	static FDoEPendingAction FromRules(const DoE::Rules::FPendingAction& Action);

	/** The rules form, for the rules core to judge a request against, as the server does. */
	DoE::Rules::FPendingAction ToRules() const;
};

/**
 * Who acts now, in which Era, Round and Lap, and until when, and the play order. Replicated as one unit so clients
 * never see half a turn change.
 */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEGameProgress
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Game")
	EDoEGamePhase Phase = EDoEGamePhase::WaitingToStart;

	UPROPERTY(BlueprintReadOnly, Category = "Game")
	EDoEEra Era = EDoEEra::Ancient;

	/** 1 to 3; 0 before the game starts. */
	UPROPERTY(BlueprintReadOnly, Category = "Game")
	int32 Round = 0;

	/** 1 or 2; 0 before the game starts. */
	UPROPERTY(BlueprintReadOnly, Category = "Game")
	int32 Lap = 0;

	/** The Player whose turn it is; null outside a game in progress. */
	UPROPERTY(BlueprintReadOnly, Category = "Game")
	TObjectPtr<ADoEPlayerState> ActivePlayer;

	/** The actions Build Effects left waiting in the active Player's turn, in the order granted; the turn does not pass while any is left. */
	UPROPERTY(BlueprintReadOnly, Category = "Game")
	TArray<FDoEPendingAction> PendingActions;

	/**
	 * The Great People the active Player earned this turn and has not chosen for yet, as tile ids in the order earned:
	 * the first is the one to choose for now. The turn does not pass while any is left.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Game")
	TArray<FName> GreatPersonChoices;

	/**
	 * How many Technologies the active Player still has to choose this turn, one for each Science threshold the turn
	 * reached (ADR-0009). Turn state, like GreatPersonChoices: the turn does not pass while any is left.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Game")
	int32 TechnologyChoices = 0;

	/**
	 * The server world time (AGameStateBase::GetServerWorldTimeSeconds) at which the turn times out; 0 when no turn is
	 * running. While the active Player's Golden Age is pending (State.GoldenAge.Pending), it is that choice's deadline.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Game")
	double TurnDeadline = 0.0;

	/** This Round's play order, set from the Play Order Track when the Round started; both Laps and the Bonus Lap follow it. */
	UPROPERTY(BlueprintReadOnly, Category = "Game")
	TArray<TObjectPtr<ADoEPlayerState>> RoundOrder;

	/** The Play Order Track now, first place first; the next Round's play order reads from it (ADR-0007). */
	UPROPERTY(BlueprintReadOnly, Category = "Game")
	TArray<FDoEPlayOrderPlace> PlayOrderTrack;

	/**
	 * Storehouse Sectors 1 to 6 at indices 0 to 5 (empty before the game starts). The Storehouse gains a Ware once per Era,
	 * as the Era's first Round is rolled, and is never emptied when an Era ends.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Wares")
	TArray<FDoEStorehouseSector> Storehouse;

	/** The Storehouse Sector, 1 to 6, this Era's Ware was placed in (last in that Sector), for the whole Era; 0 if none was. */
	UPROPERTY(BlueprintReadOnly, Category = "Wares")
	int32 StorehousePlacedSector = 0;

	/** The Player who rolled StorehousePlacedSector: the first in play order of the Era's first Round; null when it is 0. */
	UPROPERTY(BlueprintReadOnly, Category = "Wares")
	TObjectPtr<ADoEPlayerState> StorehousePlacedBy;

	/** The Victory Points one Ware sold gives in this game, for its number of Players (the game's rules data); 0 before it starts. */
	UPROPERTY(BlueprintReadOnly, Category = "Wares")
	int32 SellVictoryPointsPerWare = 0;

	/**
	 * This Era's Barbarian card, revealed to everyone when the Era starts: when it ends, the Players with the lowest
	 * Military lose its penalty. Null if the Era has none, and before the game starts.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Barbarians")
	TObjectPtr<UDoEBarbarianDefinition> BarbarianCard;

	/** The Free Actions among PendingActions. */
	int32 CountFreeActions() const;

	/** The limited actions among PendingActions: every kind but a Free Action. */
	int32 CountLimitedActions() const;
};

/** What one Player lost to a Barbarian card: each part stopped at what they held. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEBarbarianLoss
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Barbarians")
	TObjectPtr<ADoEPlayerState> Player;

	UPROPERTY(BlueprintReadOnly, Category = "Barbarians")
	FDoEStockAmounts Lost;
};

/** A Barbarian card striking at the end of an Era: which card, and who lost what. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEBarbarianStrike
{
	GENERATED_BODY()

	/** The Era that ended. */
	UPROPERTY(BlueprintReadOnly, Category = "Barbarians")
	EDoEEra Era = EDoEEra::Ancient;

	UPROPERTY(BlueprintReadOnly, Category = "Barbarians")
	TObjectPtr<UDoEBarbarianDefinition> Card;

	/** Every Player struck (those with the lowest Military); empty before any card struck. */
	UPROPERTY(BlueprintReadOnly, Category = "Barbarians")
	TArray<FDoEBarbarianLoss> Losses;
};

/** The tile ids in one Market Sector. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEMarketSector
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Market")
	TArray<FName> Tiles;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDoEOnTurnStarted, ADoEPlayerState*, ActivePlayer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDoEOnEraStarted, EDoEEra, Era);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDoEOnGameStateChanged);

/**
 * GameState C++ base (ADR-0001, ADR-0004): the replicated, read-only view of the game every client sees. The
 * GameMode is the only writer; it publishes the play order, the progress of turns and the Market here after each
 * change. Each Player's own state (Territory, Holding Area, attributes) replicates on their ADoEPlayerState.
 *
 * The events fire on the server when the GameMode publishes a change and on clients when it arrives, so
 * presentation can bind to them the same way everywhere.
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API ADoEGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	ADoEGameState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Game")
	const FDoEGameProgress& GetProgress() const { return Progress; }

	/**
	 * The Players in the first Round's play order, fixed for the whole game (it seats their boards); empty before it
	 * starts. Each Round's own play order is GetProgress().RoundOrder.
	 */
	UFUNCTION(BlueprintPure, Category = "Game")
	const TArray<ADoEPlayerState*>& GetPlayOrder() const { return ToRawPtrTArrayUnsafe(PlayOrder); }

	/** The winners once the game is over: every Player still tied after the tie-breaks. Empty until then. */
	UFUNCTION(BlueprintPure, Category = "Game")
	const TArray<ADoEPlayerState*>& GetWinners() const { return ToRawPtrTArrayUnsafe(Winners); }

	/** The tile ids in Market Sector 1 to 6; empty for any other Sector. */
	UFUNCTION(BlueprintPure, Category = "Market")
	TArray<FName> GetMarketSector(int32 Sector) const;

	/** The Wares in Storehouse Sector 1 to 6, oldest first (from the progress); empty for any other Sector. */
	UFUNCTION(BlueprintPure, Category = "Wares")
	TArray<FDoEWare> GetStorehouseSector(int32 Sector) const;

	/** The tile ids in the Black Market, dealt when each Era starts; empty before the game starts and once it is over. */
	UFUNCTION(BlueprintPure, Category = "Market")
	const TArray<FName>& GetBlackMarket() const { return BlackMarket; }

	/** The Leader look every Player's Leader is drawn with; null before the game starts or if the GameMode sets none. */
	UFUNCTION(BlueprintPure, Category = "Game")
	UDoELeaderDefinition* GetLeaderDefinition() const { return LeaderDefinition; }

	/** The last Barbarian strike, at the end of the last Era that had a card; no Losses before any. */
	UFUNCTION(BlueprintPure, Category = "Barbarians")
	const FDoEBarbarianStrike& GetBarbarianStrike() const { return BarbarianStrike; }

	/**
	 * The game's Technologies (ADR-0009), as ids in the game rules' order, so clients know what can be learned; empty
	 * before the game starts. Clients find each one's definition through the Asset Manager.
	 */
	UFUNCTION(BlueprintPure, Category = "Technologies")
	const TArray<FName>& GetTechnologies() const { return Technologies; }

	/** Seconds left in the current turn, never below 0; 0 when no turn is running. */
	UFUNCTION(BlueprintPure, Category = "Game")
	float GetTurnSecondsRemaining() const;

	/** Publishing, for the GameMode only. Each call replicates and fires the matching events on the server. */
	void SetPlayOrder(const TArray<ADoEPlayerState*>& InPlayOrder);
	void SetLeaderDefinition(UDoELeaderDefinition* InLeaderDefinition);
	void SetTechnologies(const TArray<FName>& InTechnologies);
	/**
	 * With NewMarket and NewBlackMarket, the Market and the Black Market change in the same step, before any event fires
	 * (as when a new Era starts).
	 */
	void SetProgress(const FDoEGameProgress& InProgress, const TArray<FDoEMarketSector>* NewMarket = nullptr,
		const TArray<FName>* NewBlackMarket = nullptr);
	void SetMarket(const TArray<FDoEMarketSector>& InMarket);
	void SetBlackMarket(const TArray<FName>& InBlackMarket);
	void SetWinners(const TArray<ADoEPlayerState*>& InWinners);
	void SetBarbarianStrike(const FDoEBarbarianStrike& InStrike);

	/** A new turn started, or the active Player's turn restarted its timer after an action that did not end it. */
	UPROPERTY(BlueprintAssignable, Category = "Game")
	FDoEOnTurnStarted OnTurnStarted;

	/**
	 * A new Round (the first one of an Era included) arrived with nobody active yet: its Action Dice are rolled and
	 * its Roll Gathering plays before its first turn (ADR-0008). Not for a Lap 2 or a new turn, not for a Round
	 * that arrives already under way, and not for the progress a client finds when it joins or rejoins (#104): that
	 * Round was rolled before the client was there. The exception is the game's first Round, which the last Player's
	 * login starts, so a client can find it on joining (a client rejoining within its Roll Gathering sees the scene).
	 */
	UPROPERTY(BlueprintAssignable, Category = "Game")
	FDoEOnGameStateChanged OnRoundRolled;

	/** The progress changed in any way (published on the server, arrived on a client), after the more specific events. */
	UPROPERTY(BlueprintAssignable, Category = "Game")
	FDoEOnGameStateChanged OnProgressChanged;

	/** A new Era started (also fires for the Ancient Era when the game starts). */
	UPROPERTY(BlueprintAssignable, Category = "Game")
	FDoEOnEraStarted OnEraStarted;

	UPROPERTY(BlueprintAssignable, Category = "Market")
	FDoEOnGameStateChanged OnMarketChanged;

	/** The Black Market changed: dealt for a new Era, a tile taken by a Purchase, or discarded when the game ends. */
	UPROPERTY(BlueprintAssignable, Category = "Market")
	FDoEOnGameStateChanged OnBlackMarketChanged;

	/** The play order was set: once when the game starts, or when it arrives on a client. */
	UPROPERTY(BlueprintAssignable, Category = "Game")
	FDoEOnGameStateChanged OnPlayOrderChanged;

	/** The Leader look was set, or arrived on a client (which may be after the play order). */
	UPROPERTY(BlueprintAssignable, Category = "Game")
	FDoEOnGameStateChanged OnLeaderDefinitionChanged;

	/** A Barbarian card struck at the end of an Era; GetBarbarianStrike says who lost what. */
	UPROPERTY(BlueprintAssignable, Category = "Barbarians")
	FDoEOnGameStateChanged OnBarbariansStruck;

	/** The game ended; GetWinners holds the winners. */
	UPROPERTY(BlueprintAssignable, Category = "Game")
	FDoEOnGameStateChanged OnGameOver;

	/** On a client, after the GameState's first bunch (the state it found on joining) is applied. */
	virtual void PostNetInit() override;

private:
	UFUNCTION()
	void OnRep_Progress(const FDoEGameProgress& OldProgress);

	UFUNCTION()
	void OnRep_Market();

	UFUNCTION()
	void OnRep_BlackMarket();

	UFUNCTION()
	void OnRep_PlayOrder();

	UFUNCTION()
	void OnRep_LeaderDefinition();

	UFUNCTION()
	void OnRep_BarbarianStrike();

	/**
	 * Fires the events for the change from OldProgress to the current Progress. bFoundOnJoining: the progress is what a
	 * client found on joining, which rolls no Round but the game's first.
	 */
	void NotifyProgressChanged(const FDoEGameProgress& OldProgress, bool bFoundOnJoining = false);

	/**
	 * Whether this client applied the state it found on joining (PostNetInit). Until then a received Progress is that
	 * state. Local, not replicated; the server never reads it.
	 */
	bool bJoined = false;

	UPROPERTY(ReplicatedUsing = OnRep_Progress)
	FDoEGameProgress Progress;

	UPROPERTY(ReplicatedUsing = OnRep_PlayOrder)
	TArray<TObjectPtr<ADoEPlayerState>> PlayOrder;

	UPROPERTY(Replicated)
	TArray<TObjectPtr<ADoEPlayerState>> Winners;

	UPROPERTY(ReplicatedUsing = OnRep_LeaderDefinition)
	TObjectPtr<UDoELeaderDefinition> LeaderDefinition;

	/** Set once when the game starts, before any choice can wait for it. */
	UPROPERTY(Replicated)
	TArray<FName> Technologies;

	/** Sectors 1 to 6 at indices 0 to 5. */
	UPROPERTY(ReplicatedUsing = OnRep_Market)
	TArray<FDoEMarketSector> Market;

	UPROPERTY(ReplicatedUsing = OnRep_BlackMarket)
	TArray<FName> BlackMarket;

	UPROPERTY(ReplicatedUsing = OnRep_BarbarianStrike)
	FDoEBarbarianStrike BarbarianStrike;
};
