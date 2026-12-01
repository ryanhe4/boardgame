#pragma once

#include "CoreMinimal.h"
#include "Data/DoEDataTypes.h"
#include "Data/DoETerritoryMapDefinition.h"
#include "Rules/DoETerritory.h"
#include "DoEReplicatedTypes.generated.h"

/**
 * Replicated mirrors of the pure rule-core board state (ADR-0004). The server rebuilds them from the rule-core state
 * after every change; clients convert them back to use the same rules (such as finding the hexes a tile can be Built on).
 */

/** One tile on a Territory hex. Mirrors DoE::Rules::FPlacedTile. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEPlacedTileState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	int32 Q = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	int32 R = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	FName TileId;

	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	EDoETileCategory Category = EDoETileCategory::Development;

	/** The Tile Value, 1 to 6; 0 for the Capital, which has none. */
	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	int32 TileValue = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	bool bCapital = false;

	/** Whether the tile has its Upgrade. */
	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	bool bUpgraded = false;
};

/** A Player's Territory: its Terrain, its tiles and where the Leader stands. Mirrors DoE::Rules::FTerritory. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoETerritoryState
{
	GENERATED_BODY()

	/** Every hex of the Territory with its Terrain; empty before the Territory exists. */
	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	TArray<FDoEMapHex> Terrain;

	/** Every placed tile, the Capital included. */
	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	TArray<FDoEPlacedTileState> Tiles;

	/** Every hex with an Upgrade mark from a Wonder (X = Q, Y = R), empty or not: a tile Built there is upgraded. */
	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	TArray<FIntPoint> UpgradeMarks;

	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	int32 LeaderQ = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	int32 LeaderR = 0;

	static FDoETerritoryState FromRules(const DoE::Rules::FTerritory& Territory);

	/** The Territory this state describes; unset if it is empty or describes no valid Territory. */
	TOptional<DoE::Rules::FTerritory> ToRules() const;
};
