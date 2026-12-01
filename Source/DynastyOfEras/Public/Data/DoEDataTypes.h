#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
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

/** What an Adjacency Bonus counts among the Built tile's neighbors. */
UENUM(BlueprintType)
enum class EDoEAdjacencyNeighbor : uint8
{
	Terrain,
	TileCategory,
	/** One specific tile type. */
	TileType,
};

/** The kind of a tile's Passive (ADR-0005). */
UENUM(BlueprintType)
enum class EDoEPassiveKind : uint8
{
	/** The tile has no Passive. */
	None,
	/** Victory Points at the end of the game, per matching tile or fixed. */
	EndGameScore,
};

/** Which placed tiles of its Player a Passive counts. */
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

/** Extra Victory Points for each neighbor of a given Terrain, tile category or tile type when the tile is Built. */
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
	 * Whether the Passive is valid; if it is, Out is set to its rules, or unset for Kind None. Invalid: an amount below
	 * 1, a tile type condition naming no tile, or a Trait condition naming no Tile.Trait.* tag.
	 */
	bool ToRules(TOptional<DoE::Rules::FPassive>& Out) const;
};

/**
 * A Great Person's Passive (ADR-0006): an exception to a rule it applies while kept in its Player's Pantheon. Only a
 * Great Person with one can be kept there. #85 replaces bHasPassive with the exception's kind and its arguments.
 */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEGreatPersonPassive
{
	GENERATED_BODY()

	/** Whether the Great Person has a Passive, and so can be kept in a Pantheon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bHasPassive = false;

	/** The Passive's rules, unset when it has none. */
	TOptional<DoE::Rules::FGreatPersonPassive> ToRules() const;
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
