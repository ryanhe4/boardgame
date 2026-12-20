#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Rules/DoEActions.h"
#include "Rules/DoEEraSpec.h"
#include "Rules/DoETileSpec.h"
#include "DoEDataTypes.generated.h"

class UDoETileDefinition;

/**
 * Editor-facing mirrors of rule-core types, for content DataAssets (ADR-0002).
 * The rule core stays free of UObjects, so DataAssets use these and convert with DoE::Data::ToRules.
 */

/** The land type of a Territory hex. Mirrors DoE::Rules::ETerrain. */
UENUM(BlueprintType)
enum class EDoETerrain : uint8
{
	Plains,
	Hills,
	River,
	Coast,
	Mountain,
	/** Last, so saved values of the Terrains before it keep their meaning. */
	Forest,
};

/** The kind of a tile. Mirrors DoE::Rules::ETileCategory. */
UENUM(BlueprintType)
enum class EDoETileCategory : uint8
{
	Settlement,
	Development,
	Building,
	Wonder,
	GreatPerson,
	Ship,
};

/** An Era. Mirrors DoE::Rules::EEra. */
UENUM(BlueprintType)
enum class EDoEEra : uint8
{
	Ancient,
	Classical,
	Medieval,
	Renaissance,
	Industrial,
};

/** A Great Person's one-time effect, used at once instead of keeping it (ADR-0006). Mirrors DoE::Rules::EGreatPersonOneShot. */
UENUM(BlueprintType)
enum class EDoEGreatPersonOneShot : uint8
{
	/** No one-time effect. */
	None,
	/** Advances the Player one place on the Play Order Track and keeps them on top of it until they leave it (ADR-0007). */
	AdvanceAndKeepOnTop,
};

/** A Territory total a tile adds to: the mirror of DoE::Rules::ETerritoryStat. */
UENUM(BlueprintType)
enum class EDoETerritoryStat : uint8
{
	Culture,
	Science,
	Military,
};

/** What an Adjacency Bonus counts among the Built tile's neighbors. */
UENUM(BlueprintType)
enum class EDoEAdjacencyNeighbor : uint8
{
	Terrain,
	TileCategory,
	/** One specific tile type. */
	TileType,
	/**
	 * The Built tile's Pasture rather than a neighbor: VictoryPointsEach for each base Victory Point of the other tiles of
	 * its animal (its Tile.Trait.Livestock.* Trait) in its Pasture. A Livestock's bonus.
	 */
	SameAnimalInPasture,
};

/** The kind of a tile's Passive (ADR-0005). */
UENUM(BlueprintType)
enum class EDoEPassiveKind : uint8
{
	/** The tile has no Passive. */
	None,
	/** Victory Points at the end of the game, per matching tile or fixed. */
	EndGameScore,
	/** Resources, Population or Victory Points more each time its Player takes one action. */
	ActionBonus,
	/** Free steps of the Action Die for one action (Acquire, Build or Trade), on top of any paid with Population. */
	DieAdjust,
	/** Resources or Population at the end of every Era for each matching tile, paid with Production. */
	EraEndIncome,
};

/** The action an action bonus or die-adjust Passive applies to: the mirror of DoE::Rules::EBonusAction. */
UENUM(BlueprintType)
enum class EDoEBonusAction : uint8
{
	Acquire,
	Build,
	Trade,
	Grow,
	Sell,
};

/** What of its Player a Passive counts: placed tiles, or what they Sold. */
UENUM(BlueprintType)
enum class EDoEPassiveCondition : uint8
{
	/** No condition: the Passive applies once, such as a Wonder's fixed Victory Points. */
	None,
	/** Tiles of one category. */
	TileCategory,
	/** One specific tile type. */
	TileType,
	/** Tiles with one Trait, a Tile.Trait.* tag. */
	Trait,
	/** Not tiles: each Ware kind the Player has Sold this game, counted once. */
	SoldWareKind,
	/** Not tiles: each Ware the Player has Sold this game. */
	SoldWare,
	/** Not tiles: the different Livestock animals (Traits below Tile.Trait.Livestock) among the Player's placed tiles. */
	LivestockKinds,
	/** Not tiles: the Player's City Completions. */
	CityCompletions,
};

/** An amount of each resource. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEResourceAmounts
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 0))
	int32 Gold = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 0))
	int32 Food = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 0))
	int32 Materials = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 0))
	int32 Luxuries = 0;

	DoE::Rules::FResources ToRules() const;
};

/**
 * Resources and Victory Points together, the content and replicated form of DoE::Rules::FPlayerStock without Population:
 * what a Barbarian card takes, and what a struck Player lost.
 */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEStockAmounts
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FDoEResourceAmounts Resources;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 0))
	int32 VictoryPoints = 0;

	/** The stock for the rule core, with no Population. */
	DoE::Rules::FPlayerStock ToRules() const;

	/** Stock's resources and Victory Points; its Population is left out. */
	static FDoEStockAmounts FromRules(const DoE::Rules::FPlayerStock& Stock);
};

/**
 * Extra Victory Points when the tile is Built: for each neighbor of a given Terrain, tile category or tile type, or for
 * each base Victory Point of the other tiles of its animal in its Pasture.
 */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEAdjacencyBonus
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EDoEAdjacencyNeighbor NeighborKind = EDoEAdjacencyNeighbor::Terrain;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "NeighborKind == EDoEAdjacencyNeighbor::Terrain", EditConditionHides))
	EDoETerrain NeighborTerrain = EDoETerrain::Plains;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "NeighborKind == EDoEAdjacencyNeighbor::TileCategory", EditConditionHides))
	EDoETileCategory NeighborCategory = EDoETileCategory::Development;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "NeighborKind == EDoEAdjacencyNeighbor::TileType", EditConditionHides))
	TObjectPtr<UDoETileDefinition> NeighborTile;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 1))
	int32 VictoryPointsEach = 1;

	/** Unset if the bonus counts a tile type but names no tile, or is worth less than 1 Victory Point. */
	TOptional<DoE::Rules::FAdjacencyBonus> ToRules() const;
};

/**
 * What a placed tile adds to its Player's Culture, Science or Military for each neighboring hex of a Terrain, on top of
 * its own value: an Observatory's Science per neighboring Mountain. Unlike an Adjacency Bonus it is not Victory Points,
 * and it counts the board as it stands whenever the total is counted.
 */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoENeighborTerrainValue
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EDoETerrain Terrain = EDoETerrain::Mountain;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EDoETerritoryStat Stat = EDoETerritoryStat::Science;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 1))
	int32 AmountEach = 1;

	/** Unset if the value is less than 1 for each neighboring hex. */
	TOptional<DoE::Rules::FNeighborTerrainValue> ToRules() const;
};

/**
 * A rule change or scoring condition a placed tile applies to its Player from the moment it is placed (ADR-0005): a
 * kind, a condition and an amount. Several tiles of one type apply it only once.
 */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEPassive
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EDoEPassiveKind Kind = EDoEPassiveKind::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "Kind != EDoEPassiveKind::None", EditConditionHides))
	EDoEPassiveCondition Condition = EDoEPassiveCondition::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "Kind != EDoEPassiveKind::None && Condition == EDoEPassiveCondition::TileCategory", EditConditionHides))
	EDoETileCategory ConditionCategory = EDoETileCategory::Development;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "Kind != EDoEPassiveKind::None && Condition == EDoEPassiveCondition::TileType", EditConditionHides))
	TObjectPtr<UDoETileDefinition> ConditionTile;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (Categories = "Tile.Trait", EditCondition = "Kind != EDoEPassiveKind::None && Condition == EDoEPassiveCondition::Trait", EditConditionHides))
	FGameplayTag ConditionTrait;

	/** For an end-game scoring Passive: Victory Points for each tile the condition counts, or once with no condition. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 1, EditCondition = "Kind == EDoEPassiveKind::EndGameScore", EditConditionHides))
	int32 VictoryPoints = 1;

	/**
	 * For an action bonus Passive: the action it rewards; for a die-adjust Passive: the action whose Action Die it moves
	 * (Acquire, Build or Trade only). A condition, for Acquire or Build only, limits it to taking or Building a matching
	 * tile.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "Kind == EDoEPassiveKind::ActionBonus || Kind == EDoEPassiveKind::DieAdjust", EditConditionHides))
	EDoEBonusAction BonusAction = EDoEBonusAction::Build;

	/** For a die-adjust Passive: how many steps either way, wrapping 6 and 1, the Action Die may move for free. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 1, EditCondition = "Kind == EDoEPassiveKind::DieAdjust", EditConditionHides))
	int32 DieSteps = 1;

	/**
	 * For a die-adjust Passive with a condition: Traits (Tile.Trait.*) whose tiles it also applies to, besides those the
	 * condition matches. An Observatory's "Ship or Livestock Build" is the Ship category and Tile.Trait.Livestock here.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (Categories = "Tile.Trait", EditCondition = "Kind == EDoEPassiveKind::DieAdjust", EditConditionHides))
	FGameplayTagContainer AlsoTargetTraits;

	/** The resources its Player gains: with each such action (action bonus), or for each tile the condition counts (Era-end income). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "Kind == EDoEPassiveKind::ActionBonus || Kind == EDoEPassiveKind::EraEndIncome", EditConditionHides))
	FDoEResourceAmounts BonusResources;

	/** The Population its Player gains: with each such action (action bonus), or for each tile the condition counts (Era-end income). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 0, EditCondition = "Kind == EDoEPassiveKind::ActionBonus || Kind == EDoEPassiveKind::EraEndIncome", EditConditionHides))
	int32 BonusPopulation = 0;

	/** For an action bonus Passive: the Victory Points its Player gains with each such action. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 0, EditCondition = "Kind == EDoEPassiveKind::ActionBonus", EditConditionHides))
	int32 BonusVictoryPoints = 0;

	/**
	 * Whether the Passive is valid; if it is, Out is set to its rules, or unset for Kind None. Invalid: an amount below
	 * 1, a tile type condition naming no tile, or a Trait condition naming no Tile.Trait.* tag. An action bonus is also
	 * invalid with a negative reward, no reward at all, or a condition on an action other than Acquire or Build. A
	 * die-adjust Passive is also invalid for an action that reads no die value (Grow, Sell), with a condition on Trade,
	 * or with an also-target tag that is not a Trait. An Era-end income is also invalid with a negative amount, no income
	 * at all, or without a condition that counts tiles.
	 */
	bool ToRules(TOptional<DoE::Rules::FPassive>& Out) const;
};

/** The kind of a Great Person's Passive: which rule exception it is (ADR-0005, ADR-0006). A closed list. */
UENUM(BlueprintType)
enum class EDoEGreatPersonPassiveKind : uint8
{
	/** The Great Person has no Passive, so it cannot be kept in a Pantheon. */
	None,
	/** Acquire also from a Market Sector one away from the Action Die value, 6 and 1 next to each other. */
	AcquireFromNeighboringSector,
	/** One more Holding Area slot. */
	ExtraHoldingAreaSlot,
	/** One tile category may also be Built on one Terrain its tiles do not allow. */
	TerrainException,
	/** A Golden Age also when the two Action Dice are one apart, 6 and 1 next to each other. */
	GoldenAgeOnNeighboringDice,
	/** Settlements need be only two hexes apart instead of three. */
	SettlementsTwoApart,
};

/**
 * A Great Person's Passive (ADR-0006): an exception to a rule it applies while kept in its Player's Pantheon, its kind
 * and that kind's arguments. Only a Great Person with one can be kept there.
 */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEGreatPersonPassive
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EDoEGreatPersonPassiveKind Kind = EDoEGreatPersonPassiveKind::None;

	/** For a Terrain exception: the tile category it lets onto TerrainExceptionTerrain. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "Kind == EDoEGreatPersonPassiveKind::TerrainException", EditConditionHides))
	EDoETileCategory TerrainExceptionCategory = EDoETileCategory::Development;

	/** For a Terrain exception: the Terrain TerrainExceptionCategory may also be Built on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "Kind == EDoEGreatPersonPassiveKind::TerrainException", EditConditionHides))
	EDoETerrain TerrainExceptionTerrain = EDoETerrain::Mountain;

	/**
	 * Whether the Passive is valid; if it is, Out is set to its rules, or unset for Kind None. Invalid: a Terrain
	 * exception for Great People, which are never Built.
	 */
	bool ToRules(TOptional<DoE::Rules::FGreatPersonPassive>& Out) const;
};

namespace DoE::Data
{
	DYNASTYOFERAS_API DoE::Rules::ETerrain ToRules(EDoETerrain Terrain);
	DYNASTYOFERAS_API DoE::Rules::ETileCategory ToRules(EDoETileCategory Category);
	DYNASTYOFERAS_API DoE::Rules::EEra ToRules(EDoEEra Era);
	/** Unset for None. */
	DYNASTYOFERAS_API TOptional<DoE::Rules::EGreatPersonOneShot> ToRules(EDoEGreatPersonOneShot OneShot);

	/** The editor-facing mirror of a rule-core value, for replicated state and Blueprints. */
	DYNASTYOFERAS_API EDoETerrain FromRules(DoE::Rules::ETerrain Terrain);
	DYNASTYOFERAS_API EDoETileCategory FromRules(DoE::Rules::ETileCategory Category);
	DYNASTYOFERAS_API EDoEEra FromRules(DoE::Rules::EEra Era);

	/** The Tile.Category.* tag of a tile category. */
	DYNASTYOFERAS_API FGameplayTag ToTag(EDoETileCategory Category);
}
