#include "Game/DoEReplicatedTypes.h"

using namespace DoE::Rules;

FDoETerritoryState FDoETerritoryState::FromRules(const FTerritory& Territory)
{
	FDoETerritoryState State;
	for (int32 Q = -FTerritory::Radius; Q <= FTerritory::Radius; ++Q)
	{
		for (int32 R = -FTerritory::Radius; R <= FTerritory::Radius; ++R)
		{
			const TOptional<ETerrain> Terrain = Territory.GetTerrain(FHex(Q, R));
			if (Terrain.IsSet())
			{
				State.Terrain.Add(FDoEMapHex{ Q, R, DoE::Data::FromRules(Terrain.GetValue()) });
			}
		}
	}
	for (const TPair<FHex, FPlacedTile>& Placed : Territory.GetTiles())
	{
		FDoEPlacedTileState& Tile = State.Tiles.AddDefaulted_GetRef();
		Tile.Q = Placed.Key.Q;
		Tile.R = Placed.Key.R;
		Tile.TileId = Placed.Value.TileId;
		Tile.Category = DoE::Data::FromRules(Placed.Value.Category);
		Tile.TileValue = Placed.Value.TileValue.Get(0);
		Tile.bCapital = Placed.Value.bCapital;
		Tile.bUpgraded = Placed.Value.bUpgraded;
	}
	for (const FHex& Mark : Territory.GetUpgradeMarks())
	{
		State.UpgradeMarks.Add(FIntPoint(Mark.Q, Mark.R));
	}
	for (const TPair<FHex, int32>& Chop : Territory.GetChopNumbers())
	{
		State.ChopNumbers.Add(FDoEChopNumberState{ Chop.Key.Q, Chop.Key.R, Chop.Value });
	}
	State.LeaderQ = Territory.GetLeaderHex().Q;
	State.LeaderR = Territory.GetLeaderHex().R;
	return State;
}

TOptional<FTerritory> FDoETerritoryState::ToRules() const
{
	FTerritoryMap Map;
	for (const FDoEMapHex& Hex : Terrain)
	{
		Map.Terrain.Add(FHex(Hex.Q, Hex.R), DoE::Data::ToRules(Hex.Terrain));
	}
	for (const FDoEChopNumberState& Chop : ChopNumbers)
	{
		Map.ChopNumbers.Add(FHex(Chop.Q, Chop.R), Chop.Number);
	}
	TOptional<FTerritory> Territory = FTerritory::CreateInitial(Map);
	if (!Territory.IsSet())
	{
		return {};
	}
	for (const FDoEPlacedTileState& Tile : Tiles)
	{
		// CreateInitial already placed the Capital at the center.
		if (!Tile.bCapital && !Territory->PlaceTile(FHex(Tile.Q, Tile.R), FPlacedTile(Tile.TileId, DoE::Data::ToRules(Tile.Category), Tile.TileValue)))
		{
			return {};
		}
		if (Tile.bUpgraded && !Territory->UpgradeTile(FHex(Tile.Q, Tile.R)))
		{
			return {};
		}
	}
	// After the tiles: a tile's own bUpgraded already says whether it was Built on a mark.
	for (const FIntPoint& Mark : UpgradeMarks)
	{
		if (!Territory->MarkUpgrade(FHex(Mark.X, Mark.Y)))
		{
			return {};
		}
	}
	if (!Territory->MoveLeader(FHex(LeaderQ, LeaderR)))
	{
		return {};
	}
	return Territory;
}
