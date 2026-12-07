#pragma once

#include "CoreMinimal.h"
#include "Game/DoEGameState.h"
#include "GameFramework/GameModeBase.h"
#include "GameplayTagContainer.h"
#include "GAS/DoEActionHost.h"
#include "Rules/DoEGameFlow.h"
#include "Rules/DoEScoring.h"
#include "DoEGameMode.generated.h"

class ADoEPlayerState;
class UDoEBarbarianDefinition;
class UDoEEraDefinition;
class UDoELeaderDefinition;
class UDoEPlayerColorsDefinition;
class UDoEGameRulesDefinition;
class UDoEScoringDefinition;
class UDoETechnologyDefinition;
class UDoETerritoryMapDefinition;
class UDoETileDefinition;
class UDoEWareDefinition;

/**
 * GameMode C++ base (ADR-0001, ADR-0004): the server-only owner of one game. It runs the Era, Round and turn
 * flow from the pure FGameFlow, opens each Player's turn with State.Turn.Active, ends a turn once the active
 * Player has spent their Action Die for the Lap, and publishes every change to the ADoEGameState for clients.
 * It is also the action host (IDoEActionHost) the action Abilities read the Market and tile definitions from.
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API ADoEGameMode : public AGameModeBase, public IDoEActionHost
{
	GENERATED_BODY()

public:
	ADoEGameMode();

	/**
	 * Starts a game with the Players present (2 to 4, not spectating): stacked in random order on the first place of the
	 * Play Order Track (its length from GameRules), the Ancient Era's Market,
	 * a Territory for every Player and the first Round's roll. Returns false, changing nothing, if a game was
	 * already started, the Player count is wrong or the content below is missing or invalid.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Game")
	bool StartDynastyGame();

	/**
	 * Takes the default action for the active Player when their action time runs out. With a Great Person to choose
	 * for, it is spent for Gold, and the turn goes on to the next choice or action, or ends if nothing is left. With a Free Action left, that
	 * Free Action is discarded (no Grow) and the turn goes on to the next one, or ends if none is left and the Lap's
	 * Action Die is spent. Otherwise a pending Golden Age is taken as Gold, then they Grow with their lowest unused
	 * Action Die (FGameFlow::GetTimeoutDie), which ends the turn. The turn timer calls it; does nothing outside a game
	 * in progress.
	 */
	void HandleTurnTimeout();

	/**
	 * Gives a newly joined controller back the PlayerState its Player left behind when they disconnected during
	 * the game, matched by unique net id (the Steam ID). The controller's fresh PlayerState is destroyed. Returns
	 * false, changing nothing, if no inactive Player of this game has that id. Called from PostLogin.
	 */
	bool RestoreDisconnectedPlayer(APlayerController* Controller);

	virtual void PostLogin(APlayerController* NewPlayer) override;

	/**
	 * Starts the game on its own once this many Players have joined; 0 never does. A stand-in for the lobby (#10),
	 * for PIE and playtests.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Game", meta = (ClampMin = 0, ClampMax = 4))
	int32 AutoStartPlayerCount = 0;

	/** The five Era definitions, Ancient first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Game|Content")
	TArray<TObjectPtr<UDoEEraDefinition>> Eras;

	/** The Territory map every Player starts from. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Game|Content")
	TObjectPtr<UDoETerritoryMapDefinition> TerritoryMap;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Game|Content")
	TObjectPtr<UDoEScoringDefinition> Scoring;

	/** The Leader look every Player's Leader is drawn with. Optional: without it Leaders stand with no mesh. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Game|Content")
	TObjectPtr<UDoELeaderDefinition> LeaderDefinition;
	/** The game's Great People, outside every Era's Market: one copy of each is earned at City Completions. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Game|Content")
	TArray<TObjectPtr<UDoETileDefinition>> GreatPeople;

	/** The rule numbers that are not scoring, such as what a spent Great Person gives and the Play Order Track's length; the class defaults when unset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Game|Content")
	TObjectPtr<UDoEGameRulesDefinition> GameRules;

	/** The palette each Player's Player Color is drawn from by Seat. Optional: without it every Player is white. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Game|Content")
	TObjectPtr<UDoEPlayerColorsDefinition> PlayerColors;

	/** Seconds the active Player has for each action, on the server's clock, before the default action is taken for them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Game", meta = (ClampMin = 1))
	float ActionTimeLimitSeconds = 30.f;

	/**
	 * Seconds a Player with a pending Golden Age has to choose its reward, at the start of their turn, before their action
	 * time starts. When it runs out they get the Gold.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Game", meta = (ClampMin = 1))
	float GoldenAgeChoiceTimeLimitSeconds = 10.f;

	/**
	 * Seconds the server waits after rolling a Round, before its first turn starts, while clients show the Roll Gathering
	 * (ADR-0008). The new Round is published at once, with nobody active and no turn deadline; no action is accepted until
	 * the first turn starts. Lap 2 has no such wait. Keep it about as long as the board view's Roll Gathering scene.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Game", meta = (ClampMin = 0))
	float RollGatheringDelaySeconds = 7.6f;

	/** Seeds play order, Action Die rolls and Market shuffles; 0 picks a random seed per game. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Game")
	int32 Seed = 0;

	// IDoEActionHost
	virtual TConstArrayView<FName> GetMarketSector(int32 Sector) const override;
	virtual bool TakeMarketTile(int32 Sector, FName TileId) override;
	virtual TConstArrayView<FName> GetBlackMarket() const override;
	virtual bool HasPurchasedThisRound(const ADoEPlayerState& Player) const override;
	virtual bool TakeBlackMarketTile(const ADoEPlayerState& Player, FName TileId) override;
	virtual TConstArrayView<DoE::Rules::FWare> GetStorehouseSector(int32 Sector) const override;
	virtual TArray<DoE::Rules::FWare> TakeStorehouseSector(int32 Sector) override;
	virtual int32 GetSellVictoryPointsPerWare() const override { return SellRules.VictoryPointsPerWare(Players.Num()); }
	virtual const UDoETileDefinition* FindTileDefinition(FName TileId) const override;
	/** The definition of the game's Ware kind with this id, from the game rules (GameRules); null if they list none. */
	const UDoEWareDefinition* FindWareDefinition(FName WareId) const;
	virtual TArray<DoE::Rules::FTileSpec> GetTileSpecs() const override;
	virtual FRandomStream& GetGameRandom() override { return GameRandom; }
	virtual DoE::Rules::EEra GetEra() const override;
	virtual const DoE::Rules::FScoringRules& GetScoringRules() const override { return ScoringRules; }
	virtual int32 RecordCityCompletion(int32 PlayerId) override;
	virtual int32 GetFreeActions(const ADoEPlayerState& Player) const override;
	virtual void GrantFreeActions(const ADoEPlayerState& Player, int32 Count) override;
	virtual bool SpendFreeAction(const ADoEPlayerState& Player) override;
	virtual int32 CountPendingActions(const ADoEPlayerState& Player, DoE::Rules::EPendingActionKind Kind) const override;
	virtual TArray<DoE::Rules::FPendingAction> GetPendingActions(const ADoEPlayerState& Player) const override;
	virtual void GrantPendingAction(const ADoEPlayerState& Player, const DoE::Rules::FPendingAction& Action) override;
	virtual bool SpendPendingAction(const ADoEPlayerState& Player, DoE::Rules::EPendingActionKind Kind) override;
	virtual void AdvanceOnPlayOrderTrack(const ADoEPlayerState& Player, bool bKeepOnTop) override;
	virtual void EarnGreatPeople(const ADoEPlayerState& Player, int32 Count) override;
	virtual FName GetGreatPersonToChoose(const ADoEPlayerState& Player) const override;
	virtual bool ResolveGreatPersonChoice(const ADoEPlayerState& Player) override;
	virtual int32 GetTechnologyChoicesLeft(const ADoEPlayerState& Player) const override;
	virtual void GrantTechnologyChoices(const ADoEPlayerState& Player, int32 Count) override;
	virtual bool ResolveTechnologyChoice(const ADoEPlayerState& Player) override;
	virtual void DropTechnologyChoices(const ADoEPlayerState& Player) override;
	virtual const DoE::Rules::FGreatPersonRules& GetGreatPersonRules() const override { return GreatPersonRules; }
	virtual TConstArrayView<DoE::Rules::FTechnologySpec> GetTechnologySpecs() const override { return TechnologySpecs; }
	/** The definition of the game's Technology with this id, from the game rules (GameRules); null if they list none. */
	virtual const UDoETechnologyDefinition* FindTechnologyDefinition(FName TechnologyId) const override;

private:
	ADoEGameState* GetDoEGameState() const;

	/**
	 * Rolls every Player's Action Dice for a new Round and publishes it (with the Market when bNewMarket: the Round opens
	 * an Era) with nobody active, then starts its first turn after RollGatheringDelaySeconds.
	 */
	void StartRound(bool bNewMarket = false);
	/** Ends the Roll Gathering's wait and starts the Round's first turn. The Roll Gathering timer calls it. */
	void FinishRollGathering();
	/** Gives State.Turn.Active to the active Player only and publishes the turn. */
	void StartTurn();

	/**
	 * After any action: ends the active Player's turn once they spent the Action Die of this Lap, else restarts the turn.
	 * Leaves the turn and its timer alone after an Ability that does not affect the turn (a Purchase is not an action).
	 */
	void HandleActionActivated(ADoEPlayerState& Player, const FGameplayTag& EventTag, bool bAffectsTurn);
	/** Player's FGameFlow Player index; INDEX_NONE outside a started game or for a Player not in it. */
	int32 FindFlowPlayer(const ADoEPlayerState& Player) const;

	/**
	 * Drops the active Player's limited actions (ADR-0010) that cannot be taken: limited Acquires in a Bonus Lap turn, which
	 * takes nothing from the Market, or with no tile in any Market Sector they allow; and limited Builds once no tile held
	 * can be paid for and Built anywhere (CanTakeLimitedBuild), while no Free Action or limited Acquire is left that may
	 * bring one first. TryEndTurn calls it before ending the turn.
	 */
	void DropUntakeableLimitedActions(const ADoEPlayerState& Player);

	/** Whether Player holds a tile they can pay for and Build somewhere with a limited Build (no Tile Value condition). */
	bool CanTakeLimitedBuild(const ADoEPlayerState& Player) const;

	/** Ends the active Player's turn if their Used Action Dice allow it; returns whether it ended. */
	bool TryEndTurn(ADoEPlayerState& Player);
	/** Ends the active Player's turn if it can end (TryEndTurn); otherwise publishes the progress, restarting the turn timer. */
	void EndTurnOrPublishProgress(ADoEPlayerState& Player);
	/** Applies the Era end and end-game scoring and publishes the winners. */
	void EndGame();

	/** Draws the Barbarian card of the Era the flow is in now from its definition's candidates (none if it has none). */
	void RevealBarbarianCard();
	/**
	 * Strikes the Players with the lowest Military with the Barbarian card of the Era that is ending (the last one
	 * revealed), and publishes who lost what. Does nothing if that Era revealed no card. Call before the Era's Culture scoring.
	 */
	void StrikeWithBarbarians();

	/** The Players present to start a game with: active and not spectating. */
	TArray<ADoEPlayerState*> FindJoinedPlayers() const;
	bool IsGameInProgress() const;

	/** Seconds the active Player has for what the turn waits on now: a pending Golden Age choice, or else an action. */
	float GetTurnTimeLimit() const;

	/** Publishes the turn and restarts its timer (GetTurnTimeLimit) (or clears the timer once the game is over). */
	void PublishProgress(bool bWithMarket = false);
	/** Publishes the Market alone, after an Acquire. */
	void PublishMarket();
	TArray<FDoEMarketSector> MakeMarket() const;
	/** The game's Black Market as the GameState publishes it. */
	TArray<FName> MakeBlackMarket() const;

	FTimerHandle TurnTimer;
	FTimerHandle RollGatheringTimer;

	/** Set from a Round's roll until its first turn starts: nobody is active and no action or timeout is taken. */
	bool bInRollGathering = false;

	TOptional<DoE::Rules::FGameFlow> Flow;

	/** The Players by FGameFlow Player index. */
	UPROPERTY()
	TArray<TObjectPtr<ADoEPlayerState>> Players;

	UPROPERTY()
	TMap<FName, TObjectPtr<UDoETileDefinition>> TileDefinitions;

	/** The game's Technologies, in the game rules' order, as checked when the game started. */
	TArray<DoE::Rules::FTechnologySpec> TechnologySpecs;

	DoE::Rules::FScoringRules ScoringRules;
	DoE::Rules::FGreatPersonRules GreatPersonRules;
	DoE::Rules::FSellRules SellRules;
	DoE::Rules::FEraPioneers EraPioneers;

	/**
	 * Seeded with the game's seed: draws the starting goods, then the game's other draws outside FGameFlow (Great
	 * People, Wonder Upgrade marks, a timed-out Technology choice). One shared stream, so a new draw shifts every later one for the same seed.
	 */
	FRandomStream GameRandom;

	/** Seeded from the game's seed apart from GameRandom, so drawing Barbarian cards shifts none of its draws. */
	FRandomStream BarbarianRandom;

	/** The current Era's Barbarian card; null if it has none. */
	UPROPERTY()
	TObjectPtr<UDoEBarbarianDefinition> BarbarianCard;
	/** The Era BarbarianCard was revealed for. */
	DoE::Rules::EEra BarbarianCardEra = DoE::Rules::EEra::Ancient;
};
