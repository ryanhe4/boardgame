#pragma once

#include "CoreMinimal.h"
#include "Misc/TVariant.h"
#include "Rules/DoETerritory.h"

namespace DoE::Rules
{
	/** An amount of each resource: a tile's cost or what it produces. */
	struct FResources
	{
		int32 Gold = 0;
		int32 Food = 0;
		int32 Materials = 0;
		int32 Luxuries = 0;

		bool operator==(const FResources& Other) const = default;
	};

	/** Extra Victory Points a tile earns, when Built, for each neighbor of the given Terrain or tile category. */
	struct FAdjacencyBonus
	{
		TVariant<ETerrain, ETileCategory> Neighbor;
		int32 VictoryPointsEach = 0;
	};

	/** The rules-relevant definition of a tile type, converted from its content DataAsset (ADR-0002). */
	struct FTileSpec
	{
		/** Identifies the tile's content definition; copied onto every FPlacedTile Built from it. */
		FName TileId;
		ETileCategory Category = ETileCategory::Development;
		/** The Terrain the tile may be Built on. */
		TArray<ETerrain> AllowedTerrain;
		int32 BaseVictoryPoints = 0;
		FResources Cost;
		FResources Production;
		int32 Culture = 0;
		int32 Science = 0;
		TArray<FAdjacencyBonus> AdjacencyBonuses;

		bool AllowsTerrain(ETerrain Terrain) const { return AllowedTerrain.Contains(Terrain); }
	};

	/** How many copies of one tile type an Era puts into the Market. */
	struct FMarketEntry
	{
		FName TileId;
		int32 Count = 0;
	};

	/** The rules-relevant definition of an Era: its place in the fixed Era order and the tiles it brings to the Market. */
	struct FEraSpec
	{
		int32 Order = 0;
		TArray<FMarketEntry> MarketTiles;
	};
}
