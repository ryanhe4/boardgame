#include "Rules/DoEActions.h"

namespace DoE::Rules
{
	bool AreDieValuesConnected(int32 A, int32 B)
	{
		return A == B || AdjustActionDie(A, 1) == B || AdjustActionDie(A, -1) == B;
	}

	EActionRejection CheckAcquire(const FAcquireRequest& Request, int32 DieValue, TConstArrayView<FName> SectorTiles,
		const FHoldingArea& HoldingArea, TOptional<ETileCategory> TileCategory)
	{
		if (Request.Sector < ActionDieMin || Request.Sector > ActionDieMax)
		{
			return EActionRejection::InvalidMarketSector;
		}
		if (Request.Sector != DieValue)
		{
			return EActionRejection::SectorDoesNotMatchDie;
		}
		if (Request.TileId.IsNone() || !SectorTiles.Contains(Request.TileId))
		{
			return EActionRejection::TileNotInSector;
		}
		if (TileCategory.IsSet() && !IsAcquirable(*TileCategory))
		{
			return EActionRejection::TileNotAcquirable;
		}
		if (!HoldingArea.IsFull())
		{
			return Request.DiscardSlot == 0 ? EActionRejection::None : EActionRejection::InvalidDiscardSlot;
		}
		if (Request.DiscardSlot == 0)
		{
			return EActionRejection::HoldingAreaFull;
		}
		return FHoldingArea::IsValidSlot(Request.DiscardSlot) ? EActionRejection::None : EActionRejection::InvalidDiscardSlot;
	}

	int32 ApplyAcquire(const FAcquireRequest& Request, FHoldingArea& HoldingArea)
	{
		if (Request.DiscardSlot != 0)
		{
			HoldingArea.Remove(Request.DiscardSlot);
		}
		return HoldingArea.Add(Request.TileId).Get(0);
	}

	EActionRejection CheckBuildPlacement(const FTerritory& Territory, const FHex& Hex, const FTileSpec& Tile, int32 DieValue)
	{
		const TOptional<ETerrain> Terrain = Territory.GetTerrain(Hex);
		if (!Terrain.IsSet())
		{
			return EActionRejection::HexOffTerritory;
		}
		if (Territory.GetTile(Hex) != nullptr)
		{
			return EActionRejection::HexOccupied;
		}
		if (Tile.Category == ETileCategory::GreatPerson)
		{
			return EActionRejection::TileNotPlaceable;
		}
		if (!Tile.AllowsTerrain(Terrain.GetValue()))
		{
			return EActionRejection::TerrainNotAllowed;
		}
		if (Tile.Category == ETileCategory::Settlement)
		{
			for (const TPair<FHex, FPlacedTile>& Placed : Territory.GetTiles())
			{
				if (Placed.Value.Category == ETileCategory::Settlement && FHex::Distance(Placed.Key, Hex) < MinSettlementDistance)
				{
					return EActionRejection::SettlementTooClose;
				}
			}
		}
		for (const FHex& Neighbor : Hex.Neighbors())
		{
			const FPlacedTile* NeighborTile = Territory.GetTile(Neighbor);
			if (NeighborTile == nullptr)
			{
				continue;
			}
			if (NeighborTile->bCapital || (NeighborTile->TileValue.IsSet() && AreDieValuesConnected(NeighborTile->TileValue.GetValue(), DieValue)))
			{
				return EActionRejection::None;
			}
		}
		return EActionRejection::NoConnectingNeighbor;
	}

	EActionRejection CheckTrade(const FTradeRequest& Request, int32 DieValue)
	{
		if (Request.Food < 0 || Request.Materials < 0 || Request.Luxuries < 0 || Request.NumGoods() == 0)
		{
			return EActionRejection::NothingToTrade;
		}
		return Request.NumGoods() > DieValue ? EActionRejection::TradeExceedsActionDie : EActionRejection::None;
	}

	FPlayerStock TradeCost(const FTradeRequest& Request)
	{
		FPlayerStock Cost;
		Cost.Resources.Food = Request.Food;
		Cost.Resources.Materials = Request.Materials;
		Cost.Resources.Luxuries = Request.Luxuries;
		return Cost;
	}

	FPlayerStock TradeGain(const FTradeRequest& Request)
	{
		FPlayerStock Gain;
		if (Request.For == ETradeFor::Gold)
		{
			Gain.Resources.Gold = Request.NumGoods() * GoldPerTradedGood;
		}
		else
		{
			Gain.VictoryPoints = Request.NumGoods() * VictoryPointsPerTradedGood;
		}
		return Gain;
	}

	FPlayerStock GrowGain()
	{
		FPlayerStock Gain;
		Gain.Population = GrowPopulation;
		return Gain;
	}

	EActionRejection CheckDieAdjustment(const FDieAdjustment& Adjustment)
	{
		const int32 NumSteps = FMath::Abs(Adjustment.Steps);
		const bool bValid = NumSteps <= MaxDieSteps && Adjustment.GoldSteps >= 0 && Adjustment.GoldSteps <= NumSteps;
		return bValid ? EActionRejection::None : EActionRejection::InvalidDieAdjustment;
	}

	FPlayerStock DieAdjustmentCost(const FDieAdjustment& Adjustment)
	{
		FPlayerStock Cost;
		Cost.Resources.Gold = Adjustment.GoldSteps * GoldPerDieStep;
		Cost.Population = (FMath::Abs(Adjustment.Steps) - Adjustment.GoldSteps) * PopulationPerDieStep;
		return Cost;
	}

	int32 ApplyDieAdjustment(int32 DieValue, const FDieAdjustment& Adjustment)
	{
		return AdjustActionDie(DieValue, Adjustment.Steps);
	}

	EActionRejection CheckFreeAction(int32 FreeActionsLeft, int32 Value, const FDieAdjustment& Adjustment)
	{
		if (FreeActionsLeft <= 0)
		{
			return EActionRejection::NoFreeAction;
		}
		if (Value < ActionDieMin || Value > ActionDieMax)
		{
			return EActionRejection::InvalidFreeActionValue;
		}
		return Adjustment.Steps != 0 || Adjustment.GoldSteps != 0 ? EActionRejection::FreeActionAdjusted : EActionRejection::None;
	}

	bool IsGoldenAge(const FActionDiceRoll& Roll)
	{
		return Roll[0] == Roll[1];
	}

	FPlayerStock GoldenAgeGoldGain()
	{
		FPlayerStock Gain;
		Gain.Resources.Gold = GoldenAgeGold;
		return Gain;
	}

	TArray<FHex> FindBuildableHexes(const FTerritory& Territory, const FTileSpec& Tile, int32 DieValue)
	{
		// Only a neighbor of a placed tile can connect, so those are the only candidates.
		TSet<FHex> Candidates;
		for (const TPair<FHex, FPlacedTile>& Placed : Territory.GetTiles())
		{
			Candidates.Append(Placed.Key.Neighbors());
		}

		TArray<FHex> Buildable;
		for (const FHex& Hex : Candidates)
		{
			if (CheckBuildPlacement(Territory, Hex, Tile, DieValue) == EActionRejection::None)
			{
				Buildable.Add(Hex);
			}
		}
		return Buildable;
	}

	TArray<int32> FindBuildDieValues(const FTerritory& Territory, const FHex& Hex, const FTileSpec& Tile)
	{
		TArray<int32> Values;
		for (int32 Value = ActionDieMin; Value <= ActionDieMax; ++Value)
		{
			if (CheckBuildPlacement(Territory, Hex, Tile, Value) == EActionRejection::None)
			{
				Values.Add(Value);
			}
		}
		return Values;
	}

	namespace
	{
		/** CheckInspire for a Player who holds the Great Person: judges the target tile only. */
		EActionRejection CheckUpgradeTarget(const FTerritory& Territory, const FHex& Hex, const FTileSpec& GreatPerson)
		{
			if (!Territory.Contains(Hex))
			{
				return EActionRejection::HexOffTerritory;
			}
			const FPlacedTile* Tile = Territory.GetTile(Hex);
			if (Tile == nullptr)
			{
				return EActionRejection::NoTileOnHex;
			}
			if (Tile->bCapital || !IsUpgradable(Tile->Category))
			{
				return EActionRejection::TileNotUpgradable;
			}
			if (!GreatPerson.UpgradableCategories.Contains(Tile->Category))
			{
				return EActionRejection::UpgradeCategoryMismatch;
			}
			return Tile->bUpgraded ? EActionRejection::AlreadyUpgraded : EActionRejection::None;
		}
	}

	EActionRejection CheckInspire(const FTerritory& Territory, const FHex& Hex, const FTileSpec& GreatPerson,
		TConstArrayView<FName> HeldGreatPeople)
	{
		if (GreatPerson.Category != ETileCategory::GreatPerson || !HeldGreatPeople.Contains(GreatPerson.TileId))
		{
			return EActionRejection::NoGreatPerson;
		}
		return CheckUpgradeTarget(Territory, Hex, GreatPerson);
	}

	void ApplyInspire(FTerritory& Territory, const FHex& Hex, FName GreatPersonId, TArray<FName>& HeldGreatPeople)
	{
		Territory.UpgradeTile(Hex);
		HeldGreatPeople.RemoveSingle(GreatPersonId);
	}

	TArray<FHex> FindUpgradableHexes(const FTerritory& Territory, const FTileSpec& GreatPerson)
	{
		TArray<FHex> Upgradable;
		if (GreatPerson.Category != ETileCategory::GreatPerson)
		{
			return Upgradable;
		}
		for (const TPair<FHex, FPlacedTile>& Placed : Territory.GetTiles())
		{
			if (CheckUpgradeTarget(Territory, Placed.Key, GreatPerson) == EActionRejection::None)
			{
				Upgradable.Add(Placed.Key);
			}
		}
		return Upgradable;
	}
}
