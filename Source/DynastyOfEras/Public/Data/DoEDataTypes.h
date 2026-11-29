#pragma once

#include "CoreMinimal.h"
#include "Rules/DoETileSpec.h"
#include "DoEDataTypes.generated.h"

/**
 * Editor-facing mirrors of rule-core types, for content DataAssets (ADR-0002).
 * The rule core stays free of UObjects, so DataAssets use these and convert.
 * Enumerator order must match the rule-core enums.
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

/** What an Adjacency Bonus counts among the Built tile's neighbors. */
UENUM(BlueprintType)
enum class EDoEAdjacencyNeighbor : uint8
{
	Terrain,
	TileCategory,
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

/** Extra Victory Points for each neighbor of a given Terrain or tile category when the tile is Built. */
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

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 VictoryPointsEach = 0;

	DoE::Rules::FAdjacencyBonus ToRules() const;
};

namespace DoE::Data
{
	DYNASTYOFERAS_API DoE::Rules::ETerrain ToRules(EDoETerrain Terrain);
	DYNASTYOFERAS_API DoE::Rules::ETileCategory ToRules(EDoETileCategory Category);
}
