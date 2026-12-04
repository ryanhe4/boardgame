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

		Territory.Tiles.Add(Center(), FPlacedTile::Capital());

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
		FPlacedTile& Placed = Tiles.Add(Hex, Tile);
		Placed.bUpgraded |= UpgradeMarks.Contains(Hex);
		return true;
	}

	bool FTerritory::MarkUpgrade(const FHex& Hex)
	{
		if (!Contains(Hex) || UpgradeMarks.Contains(Hex))
		{
			return false;
		}
		UpgradeMarks.Add(Hex);
		return true;
	}

	bool FTerritory::UpgradeTile(const FHex& Hex)
	{
		FPlacedTile* Tile = Tiles.Find(Hex);
		if (Tile == nullptr || Tile->bUpgraded)
		{
			return false;
		}
		Tile->bUpgraded = true;
		return true;
	}

	bool FTerritory::MoveLeader(const FHex& Hex)
	{
		if (!Tiles.Contains(Hex))
		{
			return false;
		}
		LeaderHex = Hex;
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

	int32 FTerritory::CountCityRingTerrain(const FHex& SettlementHex, ETerrain InTerrain) const
	{
		int32 Count = 0;
		for (const FHex& Hex : CityRing(SettlementHex))
		{
			const TOptional<ETerrain> HexTerrain = GetTerrain(Hex);
			if (HexTerrain.IsSet() && HexTerrain.GetValue() == InTerrain)
			{
				++Count;
			}
		}
		return Count;
	}
}
