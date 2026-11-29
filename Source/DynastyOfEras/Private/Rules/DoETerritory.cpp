#include "Rules/DoETerritory.h"

namespace DoE::Rules
{
	TOptional<FTerritory> FTerritory::CreateInitial(const FTerritoryMap& Map)
	{
		// A radius-N hexagon holds 3N(N+1)+1 hexes; with every key in range, matching that count means none is missing.
		const int32 ExpectedHexes = 3 * Radius * (Radius + 1) + 1;
		if (Map.Terrain.Num() != ExpectedHexes)
		{
			return {};
		}
		for (const TPair<FHex, ETerrain>& Entry : Map.Terrain)
		{
			if (FHex::Distance(Entry.Key, Center()) > Radius)
			{
				return {};
			}
		}

		FTerritory Territory;
		Territory.Terrain = Map.Terrain;

		FPlacedTile Capital;
		Capital.TileId = TEXT("Capital");
		Capital.Category = ETileCategory::Settlement;
		Capital.bCapital = true;
		Territory.Tiles.Add(Center(), Capital);

		return Territory;
	}

	TOptional<ETerrain> FTerritory::GetTerrain(const FHex& Hex) const
	{
		if (const ETerrain* Found = Terrain.Find(Hex))
		{
			return *Found;
		}
		return {};
	}

	bool FTerritory::PlaceTile(const FHex& Hex, const FPlacedTile& Tile)
	{
		if (!Contains(Hex) || Tiles.Contains(Hex))
		{
			return false;
		}
		Tiles.Add(Hex, Tile);
		return true;
	}

	TArray<FHex> FTerritory::CityRing(const FHex& SettlementHex) const
	{
		TArray<FHex> Ring;
		const FPlacedTile* Tile = GetTile(SettlementHex);
		if (Tile == nullptr || Tile->Category != ETileCategory::Settlement)
		{
			return Ring;
		}
		for (const FHex& Neighbor : SettlementHex.Neighbors())
		{
			if (Contains(Neighbor))
			{
				Ring.Add(Neighbor);
			}
		}
		return Ring;
	}
}
