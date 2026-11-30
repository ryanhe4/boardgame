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

/** Grow: gains a fixed amount of Population, whatever the Action Die value. Also the default action of a timed-out turn. */
UCLASS()
class DYNASTYOFERAS_API UDoEGrowAbility : public UDoEActionAbility
{
	GENERATED_BODY()

public:
	UDoEGrowAbility();

protected:
	virtual void ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue) override;
};

/**
 * Inspire: spends one of the Player's GreatPerson to Upgrade the Development or Building on the target hex
 * (DoE::Rules::CheckInspire). Spends an Action Die but ignores its value, so a die adjustment is rejected.
 */
UCLASS()
class DYNASTYOFERAS_API UDoEInspireAbility : public UDoEActionAbility
{
	GENERATED_BODY()

public:
	UDoEInspireAbility();

protected:
	virtual EDoEActionRejection CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
		DoE::Rules::FPlayerStock& InOutCost) const override;
	virtual void ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue) override;
};

/**
 * Takes a pending Golden Age (State.GoldenAge.Pending) as Gold or as a bonus action (State.GoldenAge.BonusAction),
 * per GoldenAgeChoice. Spends no Action Die; activates only while a Golden Age is pending.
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
