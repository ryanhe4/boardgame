#pragma once

#include "CoreMinimal.h"
#include "GAS/DoEActionAbility.h"
#include "DoEActionAbilities.generated.h"

/**
 * Acquire: takes MarketTile from MarketSector, which must match the Action Die value, into the Holding Area.
 * When the Holding Area is full, HoldingAreaSlot names the tile to discard first. A limited Acquire (LimitedAction,
 * ADR-0010) takes, without an Action Die, from any Sector, a tile its targets allow (TileNotAllowed otherwise).
 */
UCLASS()
class DYNASTYOFERAS_API UDoEAcquireAbility : public UDoEActionAbility
{
	GENERATED_BODY()

public:
	UDoEAcquireAbility();

protected:
	virtual EDoEActionRejection CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
		DoE::Rules::FPlayerStock& InOutCost) const override;
	virtual void ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue) override;
	virtual TOptional<DoE::Rules::FTileSpec> FindDieAdjustTarget(const ADoEPlayerState& Player, const FDoEActionTargetData& Data) const override;
};

/**
 * Build: places the tile in HoldingAreaSlot on the target hex, pays its cost, records the Action Die value as
 * its Tile Value, adds the Victory Points the Build scores (tile, Adjacency Bonus, Leader, City Completion and
 * Era Pioneer; see Rules/DoEScoring.h), moves the Leader onto the tile, gives the Free Actions and limited actions of its Build
 * Effect (a limited Acquire, limited Builds, limited Sells; ADR-0010), applies its OnBuildEffects and executes GameplayCue.Tile.Built and one GameplayCue.City.Completed per City Completion (GAS/DoEGameplayCues.h).
 * A request with bLimitedAction spends a pending limited Build instead of an Action Die (ADR-0010): the Tile Value
 * condition is skipped and the tile takes the TileValue 1-6 the request names; every other rule of a Build stands.
 */
UCLASS()
class DYNASTYOFERAS_API UDoEBuildAbility : public UDoEActionAbility
{
	GENERATED_BODY()

public:
	UDoEBuildAbility();

protected:
	virtual EDoEActionRejection CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
		DoE::Rules::FPlayerStock& InOutCost) const override;
	virtual void ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue) override;
	virtual TOptional<DoE::Rules::FTileSpec> FindDieAdjustTarget(const ADoEPlayerState& Player, const FDoEActionTargetData& Data) const override;

	/** The Build checks with DieValue as the Action Die value, or with it unset those of a limited Build (no Tile Value condition). */
	static EDoEActionRejection CheckBuild(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, TOptional<int32> DieValue,
		DoE::Rules::FPlayerStock& InOutCost);
};

/** Trade: converts up to the Action Die value in Food, Materials and Luxuries into Gold or Victory Points. */
UCLASS()
class DYNASTYOFERAS_API UDoETradeAbility : public UDoEActionAbility
{
	GENERATED_BODY()

public:
	UDoETradeAbility();

protected:
	virtual EDoEActionRejection CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
		DoE::Rules::FPlayerStock& InOutCost) const override;
	virtual void ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue) override;
};

/**
 * Grow: gains a fixed amount of Population, whatever the Action Die value, and one more for each Food it spends
 * (GrowFood, 0 to DoE::Rules::MaxGrowFood). Also the default action of a timed-out turn, which spends no Food.
 */
UCLASS()
class DYNASTYOFERAS_API UDoEGrowAbility : public UDoEActionAbility
{
	GENERATED_BODY()

public:
	UDoEGrowAbility();

protected:
	virtual EDoEActionRejection CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
		DoE::Rules::FPlayerStock& InOutCost) const override;
	virtual void ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue) override;
};

/**
 * Takes a pending Golden Age (State.GoldenAge.Pending) as 2 Gold or as a turn in this Round's Bonus Lap
 * (State.GoldenAge.BonusLap, which the GameMode passes on to the game flow), per GoldenAgeChoice. Spends no Action Die;
 * activates only while a Golden Age is pending, so a second claim in the Round is refused. It is the only action allowed
 * while the choice is pending.
 */
UCLASS()
class DYNASTYOFERAS_API UDoEClaimGoldenAgeAbility : public UDoEActionAbility
{
	GENERATED_BODY()

public:
	UDoEClaimGoldenAgeAbility();

protected:
	virtual EDoEActionRejection CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
		DoE::Rules::FPlayerStock& InOutCost) const override;
	virtual void ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue) override;
};

/**
 * Declines a pending action: discards the first of the active Player's pending actions of the kind DeclinedAction names,
 * a Free Action or a limited action (ADR-0010), without using it (NoFreeAction or NoLimitedAction when none is left).
 * Spends no Action Die and changes nothing else.
 */
UCLASS()
class DYNASTYOFERAS_API UDoEDeclinePendingActionAbility : public UDoEActionAbility
{
	GENERATED_BODY()

public:
	UDoEDeclinePendingActionAbility();

protected:
	virtual EDoEActionRejection CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
		DoE::Rules::FPlayerStock& InOutCost) const override;
	virtual void ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue) override;
};

/**
 * Decides what to do with the Great Person the active Player has to choose for (ADR-0006), per GreatPersonChoice:
 * spend it for the fixed Gold or Population of the game's rules data, keep it in the Player's Pantheon for its Passive,
 * or use its one-time effect now (UseNow), which takes it out of the game. Spends no Action Die, and is the only action
 * allowed while the choice waits. Refused with NoGreatPersonChoice when no choice is left, GreatPersonChoiceNotAllowed for
 * a choice that Great Person does not offer (keeping one without a Passive, or using one without a one-time effect), and
 * PantheonFull to keep one in a full Pantheon.
 */
UCLASS()
class DYNASTYOFERAS_API UDoEChooseGreatPersonAbility : public UDoEActionAbility
{
	GENERATED_BODY()

public:
	UDoEChooseGreatPersonAbility();

protected:
	virtual EDoEActionRejection CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
		DoE::Rules::FPlayerStock& InOutCost) const override;
	virtual void ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue) override;
};

/**
 * Learns the Technology TechnologyId (ADR-0009), one of the choices the active Player's Builds left by reaching Science
 * thresholds. Spends no Action Die, and with a Great Person choice is the only action allowed while a choice is left; a
 * Great Person choice waiting comes first. Refused with NoTechnologyChoice when no choice is left, and as
 * DoE::Rules::CheckTechnologyChoice judges otherwise. When nothing is left that can be learned, the choices left are dropped.
 */
UCLASS()
class DYNASTYOFERAS_API UDoEChooseTechnologyAbility : public UDoEActionAbility
{
	GENERATED_BODY()

public:
	UDoEChooseTechnologyAbility();

protected:
	virtual EDoEActionRejection CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
		DoE::Rules::FPlayerStock& InOutCost) const override;
	virtual void ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue) override;
};

/**
 * Purchase (GLOSSARY): takes MarketTile from the Black Market into the Holding Area for GoldPerPurchase Gold, paid as the
 * Ability Cost. Not an action: it spends no Action Die, cannot be a Free Action and does not end the turn. Once a Round
 * per Player (AlreadyPurchasedThisRound); TileNotInBlackMarket when the Black Market does not hold the tile. When the
 * Holding Area is full, HoldingAreaSlot names the tile to discard first, as for an Acquire.
 */
UCLASS()
class DYNASTYOFERAS_API UDoEPurchaseAbility : public UDoEActionAbility
{
	GENERATED_BODY()

public:
	UDoEPurchaseAbility();

protected:
	virtual EDoEActionRejection CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
		DoE::Rules::FPlayerStock& InOutCost) const override;
	virtual void ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue) override;
};

/**
 * Sell (GLOSSARY): spends an Action Die to sell every Ware of one kind (the request's SoldWareKind) whose number is the
 * die's (adjusted) value from the Stockpile at once, for the game's Victory Points per Ware (by the number of Players)
 * and DoE::Rules::GoldPerSell Gold; other kinds of that number stay. NoWaresOfNumber when the Stockpile holds none of
 * that number, InvalidSoldWareKind when the kind is not named, not held or of another number. A Bonus Lap turn may Sell; a Free Action may not (NoSellAsFreeAction).
 */
UCLASS()
class DYNASTYOFERAS_API UDoESellAbility : public UDoEActionAbility
{
	GENERATED_BODY()

public:
	UDoESellAbility();

protected:
	virtual EDoEActionRejection CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
		DoE::Rules::FPlayerStock& InOutCost) const override;
	virtual void ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue) override;
};

/**
 * Chop (GLOSSARY): spends an Action Die to clear the Forest on the request's target hex for DoE::Rules::ChopMaterials
 * Materials, turning it into Plains (DoE::Rules::CheckChop: on the Territory, Forest, next to one of the Player's tiles,
 * die value exactly its Chop number). Places no tile, takes nothing from the Holding Area and leaves the Leader where it
 * stands. A Bonus Lap turn may Chop; a Free Action may not (NoChopAsFreeAction).
 */
UCLASS()
class DYNASTYOFERAS_API UDoEChopAbility : public UDoEActionAbility
{
	GENERATED_BODY()

public:
	UDoEChopAbility();

protected:
	virtual EDoEActionRejection CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
		DoE::Rules::FPlayerStock& InOutCost) const override;
	virtual void ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue) override;
};

namespace DoE::GAS
{
	/** Every action Ability a Player is granted: the actions (Sell and Chop included), a Golden Age claim, declining a Free Action, a Great Person choice and a Purchase. */
	DYNASTYOFERAS_API TArray<TSubclassOf<UDoEActionAbility>> GetActionAbilityClasses();

	/**
	 * Why a Free Action cannot pay for the action Ability triggered by ActionEventTag, or None if it can
	 * (UDoEActionAbility::CheckFreeActionPays); NotAFreeAction for a tag no action Ability has.
	 */
	DYNASTYOFERAS_API EDoEActionRejection CheckFreeActionPays(const FGameplayTag& ActionEventTag);
}
