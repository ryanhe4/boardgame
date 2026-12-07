#pragma once

#include "CoreMinimal.h"
#include "GAS/DoEActionAbility.h"
#include "DoEActionAbilities.generated.h"

/**
 * Acquire: takes MarketTile from MarketSector, which must match the Action Die value, into the Holding Area.
 * When the Holding Area is full, HoldingAreaSlot names the tile to discard first.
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
};

/**
 * Build: places the tile in HoldingAreaSlot on the target hex, pays its cost, records the Action Die value as
 * its Tile Value, adds the Victory Points the Build scores (tile, Adjacency Bonus, Leader, City Completion and
 * Era Pioneer; see Rules/DoEScoring.h), moves the Leader onto the tile, gives the Free Actions of its Build
 * Effect, applies its OnBuildEffects and executes GameplayCue.Tile.Built and one GameplayCue.City.Completed per City Completion (GAS/DoEGameplayCues.h).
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

	/** The Build checks with DieValue as the Action Die value, or with it unset those of a limited Build (no Tile Value condition). */
	static EDoEActionRejection CheckBuild(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, TOptional<int32> DieValue,
		DoE::Rules::FPlayerStock& InOutCost);
};

/**
 * Limited Build (ADR-0010): spends one of the Player's pending limited Builds, not an Action Die, to Build the tile in
 * HoldingAreaSlot on the target hex like a Build, except that the Tile Value condition is skipped and the tile's Tile
 * Value is the TileValue 1-6 the Player chose. Its cost, placement rules, Build Effect (chained), scoring, Leader move and
 * City Completion are a Build's.
 */
UCLASS()
class DYNASTYOFERAS_API UDoELimitedBuildAbility : public UDoEBuildAbility
{
	GENERATED_BODY()

public:
	UDoELimitedBuildAbility();

protected:
	virtual EDoEActionRejection CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
		DoE::Rules::FPlayerStock& InOutCost) const override;
	virtual void ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue) override;
};

/** Discards one of the Player's pending limited Builds without using it. Spends no Action Die. */
UCLASS()
class DYNASTYOFERAS_API UDoEDeclineLimitedBuildAbility : public UDoEActionAbility
{
	GENERATED_BODY()

public:
	UDoEDeclineLimitedBuildAbility();

protected:
	virtual EDoEActionRejection CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
		DoE::Rules::FPlayerStock& InOutCost) const override;
	virtual void ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue) override;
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
 * Declines a Free Action: discards one of the active Player's Free Actions without using it (NoFreeAction when none is
 * left). Spends no Action Die and changes nothing else; the request carries no Free Action fields.
 */
UCLASS()
class DYNASTYOFERAS_API UDoEDeclineFreeActionAbility : public UDoEActionAbility
{
	GENERATED_BODY()

public:
	UDoEDeclineFreeActionAbility();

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
