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

	/** One specific tile type, named by its tile id. */
	struct FTileTypeRef
	{
		FName TileId;
	};

	/** Extra Victory Points a tile earns, when Built, for each neighbor of the given Terrain, tile category or tile type. */
	struct FAdjacencyBonus
	{
		TVariant<ETerrain, ETileCategory, FTileTypeRef> Neighbor;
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
		/** Victory Points the tile scores at the end of the game while on a Territory, such as a Wonder's bonus. */
		int32 EndGameVictoryPoints = 0;
		FResources Cost;
		/** For a Development: resources it produces for its Player at the end of every Era while it is placed. Ignored for other tiles. */
		FResources Production;
		/** The resources of the tile's Build Effect: what the Player gains once, when the tile is Built. */
		FResources BuildEffect;
		int32 Culture = 0;
		int32 Science = 0;
		TArray<FAdjacencyBonus> AdjacencyBonuses;
		/** For a Great Person: the categories (Development, Building) of the placed tiles its Inspire may Upgrade. Empty for other tiles. */
		TArray<ETileCategory> UpgradableCategories;

		bool AllowsTerrain(ETerrain Terrain) const { return AllowedTerrain.Contains(Terrain); }
	};
}
