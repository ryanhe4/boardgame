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

/** What an Adjacency Bonus counts among the Built tile's neighbors. */
UENUM(BlueprintType)
enum class EDoEAdjacencyNeighbor : uint8
{
	Terrain,
	TileCategory,
	/** One specific tile type. */
	TileType,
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

namespace DoE::Data
{
	DYNASTYOFERAS_API DoE::Rules::ETerrain ToRules(EDoETerrain Terrain);
	DYNASTYOFERAS_API DoE::Rules::ETileCategory ToRules(EDoETileCategory Category);
	DYNASTYOFERAS_API DoE::Rules::EEra ToRules(EDoEEra Era);

	/** The editor-facing mirror of a rule-core value, for replicated state and Blueprints. */
	DYNASTYOFERAS_API EDoETerrain FromRules(DoE::Rules::ETerrain Terrain);
	DYNASTYOFERAS_API EDoETileCategory FromRules(DoE::Rules::ETileCategory Category);
	DYNASTYOFERAS_API EDoEEra FromRules(DoE::Rules::EEra Era);

	/** The Tile.Category.* tag of a tile category. */
	DYNASTYOFERAS_API FGameplayTag ToTag(EDoETileCategory Category);
}
