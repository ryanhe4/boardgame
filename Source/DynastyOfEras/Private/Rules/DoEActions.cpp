#include "Rules/DoEActions.h"

#include "Algo/AnyOf.h"

namespace DoE::Rules
{
	namespace
	{
		/** Whether a City Ring that Hex lies in (of any Settlement next to it, the Capital's too) holds a Building of type TileId. */
		bool CityRingHoldsBuilding(const FTerritory& Territory, const FHex& Hex, FName TileId)
		{
			for (const FHex& SettlementHex : Hex.Neighbors())
			{
				for (const FHex& RingHex : Territory.CityRing(SettlementHex))
				{
					const FPlacedTile* Placed = Territory.GetTile(RingHex);
					if (Placed != nullptr && Placed->Category == ETileCategory::Building && Placed->TileId == TileId)
					{
						return true;
					}
				}
			}
			return false;
		}

		/** A slot to discard is named exactly when the Holding Area is full, and then it is one of its slots. Shared by Acquire and Purchase. */
		EActionRejection CheckDiscardSlot(int32 DiscardSlot, const FHoldingArea& HoldingArea, const FRuleModifiers& Modifiers)
		{
			if (!HoldingArea.IsFull(Modifiers.HoldingAreaSlots))
			{
				return DiscardSlot == 0 ? EActionRejection::None : EActionRejection::InvalidDiscardSlot;
			}
			if (DiscardSlot == 0)
			{
				return EActionRejection::HoldingAreaFull;
			}
			return FHoldingArea::IsValidSlot(DiscardSlot, Modifiers.HoldingAreaSlots) ? EActionRejection::None : EActionRejection::InvalidDiscardSlot;
		}

		/** Discards DiscardSlot (if not 0), then adds TileId; returns the slot it went into. */
		int32 TakeIntoHoldingArea(FName TileId, int32 DiscardSlot, FHoldingArea& HoldingArea, const FRuleModifiers& Modifiers)
		{
			if (DiscardSlot != 0)
			{
				HoldingArea.Remove(DiscardSlot);
			}
			return HoldingArea.Add(TileId, Modifiers.HoldingAreaSlots).Get(0);
		}
	}

	int32 DieValueDistance(int32 A, int32 B)
	{
		constexpr int32 Faces = ActionDieMax - ActionDieMin + 1;
		const int32 Up = ((B - A) % Faces + Faces) % Faces;
		return FMath::Min(Up, Faces - Up);
	}

	bool AreDieValuesConnected(int32 A, int32 B)
	{
		return DieValueDistance(A, B) <= 1;
	}

	EActionRejection CheckAcquire(const FAcquireRequest& Request, int32 DieValue, TConstArrayView<FName> SectorTiles,
		const FHoldingArea& HoldingArea, const FRuleModifiers& Modifiers, TOptional<ETileCategory> TileCategory)
	{
		if (Request.Sector < ActionDieMin || Request.Sector > ActionDieMax)
		{
			return EActionRejection::InvalidMarketSector;
		}
		if (DieValueDistance(Request.Sector, DieValue) > Modifiers.AcquireSectorReach)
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
		return CheckDiscardSlot(Request.DiscardSlot, HoldingArea, Modifiers);
	}

	bool MatchesTileCondition(const FTileSpec& Tile, const FTileCondition& Condition)
	{
		if (const ETileCategory* Category = Condition.TryGet<ETileCategory>())
		{
			return Tile.Category == *Category;
		}
		if (const FTileTypeRef* Type = Condition.TryGet<FTileTypeRef>())
		{
			return Tile.TileId == Type->TileId;
		}
		return Tile.Traits.Contains(Condition.Get<FTileTrait>().Tag);
	}

	bool AllowsLimitedAcquire(const FTileSpec& Tile, TConstArrayView<FTileCondition> Targets)
	{
		return IsAcquirable(Tile.Category) && (Targets.IsEmpty()
			|| Algo::AnyOf(Targets, [&Tile](const FTileCondition& Target) { return MatchesTileCondition(Tile, Target); }));
	}

	EActionRejection CheckLimitedAcquire(const FAcquireRequest& Request, TConstArrayView<FName> SectorTiles, const FHoldingArea& HoldingArea,
		const FRuleModifiers& Modifiers, const TOptional<FTileSpec>& Tile, TConstArrayView<FTileCondition> Targets)
	{
		if (Request.Sector < ActionDieMin || Request.Sector > ActionDieMax)
		{
			return EActionRejection::InvalidMarketSector;
		}
		if (Request.TileId.IsNone() || !SectorTiles.Contains(Request.TileId))
		{
			return EActionRejection::TileNotInSector;
		}
		if (Tile.IsSet() && !IsAcquirable(Tile->Category))
		{
			return EActionRejection::TileNotAcquirable;
		}
		if (Tile.IsSet() ? !AllowsLimitedAcquire(Tile.GetValue(), Targets) : !Targets.IsEmpty())
		{
			return EActionRejection::TileNotAllowed;
		}
		return CheckDiscardSlot(Request.DiscardSlot, HoldingArea, Modifiers);
	}

	int32 ApplyAcquire(const FAcquireRequest& Request, FHoldingArea& HoldingArea, const FRuleModifiers& Modifiers)
	{
		return TakeIntoHoldingArea(Request.TileId, Request.DiscardSlot, HoldingArea, Modifiers);
	}

	EActionRejection CheckPurchase(const FPurchaseRequest& Request, bool bPurchasedThisRound, TConstArrayView<FName> BlackMarket,
		const FHoldingArea& HoldingArea, const FRuleModifiers& Modifiers)
	{
		if (bPurchasedThisRound)
		{
			return EActionRejection::AlreadyPurchasedThisRound;
		}
		if (Request.TileId.IsNone() || !BlackMarket.Contains(Request.TileId))
		{
			return EActionRejection::TileNotInBlackMarket;
		}
		return CheckDiscardSlot(Request.DiscardSlot, HoldingArea, Modifiers);
	}

	int32 ApplyPurchase(const FPurchaseRequest& Request, FHoldingArea& HoldingArea, const FRuleModifiers& Modifiers)
	{
		return TakeIntoHoldingArea(Request.TileId, Request.DiscardSlot, HoldingArea, Modifiers);
	}

	/** CheckBuildPlacement, or with DieValue unset CheckLimitedBuildPlacement. */
	static EActionRejection CheckPlacement(const FTerritory& Territory, const FHex& Hex, const FTileSpec& Tile, TOptional<int32> DieValue,
		const FRuleModifiers& Modifiers, FTileSpecLookup Lookup);

	EActionRejection CheckBuildPlacement(const FTerritory& Territory, const FHex& Hex, const FTileSpec& Tile, int32 DieValue,
		const FRuleModifiers& Modifiers)
	{
		return CheckBuildPlacement(Territory, Hex, Tile, DieValue, Modifiers, [](FName) { return TOptional<FTileSpec>(); });
	}

	EActionRejection CheckBuildPlacement(const FTerritory& Territory, const FHex& Hex, const FTileSpec& Tile, int32 DieValue,
		const FRuleModifiers& Modifiers, FTileSpecLookup Lookup)
	{
		return CheckPlacement(Territory, Hex, Tile, DieValue, Modifiers, Lookup);
	}

	EActionRejection CheckLimitedBuildPlacement(const FTerritory& Territory, const FHex& Hex, const FTileSpec& Tile,
		const FRuleModifiers& Modifiers, FTileSpecLookup Lookup)
	{
		return CheckPlacement(Territory, Hex, Tile, {}, Modifiers, Lookup);
	}

	TArray<FHex> FindLimitedBuildableHexes(const FTerritory& Territory, const FTileSpec& Tile, const FRuleModifiers& Modifiers,
		FTileSpecLookup Lookup)
	{
		TSet<FHex> Candidates;
		for (const TPair<FHex, FPlacedTile>& Placed : Territory.GetTiles())
		{
			Candidates.Append(Placed.Key.Neighbors());
		}
		TArray<FHex> Buildable;
		for (const FHex& Hex : Candidates)
		{
			if (CheckLimitedBuildPlacement(Territory, Hex, Tile, Modifiers, Lookup) == EActionRejection::None)
			{
				Buildable.Add(Hex);
			}
		}
		return Buildable;
	}

	EActionRejection CheckLimitedBuildTileValue(int32 TileValue)
	{
		return TileValue >= ActionDieMin && TileValue <= ActionDieMax ? EActionRejection::None : EActionRejection::InvalidTileValue;
	}

	static EActionRejection CheckPlacement(const FTerritory& Territory, const FHex& Hex, const FTileSpec& Tile, TOptional<int32> DieValue,
		const FRuleModifiers& Modifiers, FTileSpecLookup Lookup)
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
		if (!Tile.AllowsTerrain(Terrain.GetValue()) && !Modifiers.TerrainExceptions.Contains(FTerrainException{ Tile.Category, Terrain.GetValue() }))
		{
			return EActionRejection::TerrainNotAllowed;
		}
		if (Tile.Category == ETileCategory::Settlement)
		{
			for (const TPair<FHex, FPlacedTile>& Placed : Territory.GetTiles())
			{
				if (Placed.Value.Category == ETileCategory::Settlement && FHex::Distance(Placed.Key, Hex) < Modifiers.MinSettlementDistance)
				{
					return EActionRejection::SettlementTooClose;
				}
			}
		}
		if (Tile.Category == ETileCategory::Building && CityRingHoldsBuilding(Territory, Hex, Tile.TileId))
		{
			return EActionRejection::BuildingAlreadyInCityRing;
		}
		// A City Ring is a Settlement's neighbors on the Territory: a Livestock may touch no Settlement, nor a Settlement a Livestock.
		for (const FHex& Neighbor : Hex.Neighbors())
		{
			const FPlacedTile* NeighborTile = Territory.GetTile(Neighbor);
			if (NeighborTile == nullptr)
			{
				continue;
			}
			if (Tile.IsLivestock() && NeighborTile->Category == ETileCategory::Settlement)
			{
				return EActionRejection::LivestockInCityRing;
			}
			if (Tile.Category == ETileCategory::Settlement)
			{
				const TOptional<FTileSpec> NeighborSpec = Lookup(NeighborTile->TileId);
				if (NeighborSpec.IsSet() && NeighborSpec->IsLivestock())
				{
					return EActionRejection::CityRingHoldsLivestock;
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
			// A limited Build (no DieValue) skips only the Tile Value condition: any of the Player's tiles connects.
			if (!DieValue.IsSet() || NeighborTile->bCapital
				|| (NeighborTile->TileValue.IsSet() && AreDieValuesConnected(NeighborTile->TileValue.GetValue(), DieValue.GetValue())))
			{
				return EActionRejection::None;
			}
		}
		return EActionRejection::NoConnectingNeighbor;
	}

	EActionRejection CheckStorehouseTake(int32 Sector, TConstArrayView<FWare> SectorWares, const FStockpile& Stockpile,
		TConstArrayView<FName> Kept)
	{
		if (!IsStorehouseSector(Sector))
		{
			return EActionRejection::InvalidStorehouseSector;
		}
		return Stockpile.IsValidKept(SectorWares, Kept) ? EActionRejection::None : EActionRejection::InvalidKeptWareTypes;
	}

	TArray<int32> ShipStorehouseSectors(int32 Sector, int32 ExtraSectors)
	{
		TArray<int32> Sectors;
		if (!IsStorehouseSector(Sector))
		{
			return Sectors;
		}
		const int32 Count = FMath::Clamp(1 + ExtraSectors, 1, NumStorehouseSectors);
		for (int32 Step = 0; Step < Count; ++Step)
		{
			Sectors.Add((Sector - 1 + Step) % NumStorehouseSectors + 1);
		}
		return Sectors;
	}

	EActionRejection CheckSell(int32 DieValue, const FStockpile& Stockpile, FName SoldKind)
	{
		if (Stockpile.CountNumbered(DieValue) == 0)
		{
			return EActionRejection::NoWaresOfNumber;
		}
		const TOptional<int32> Number = SoldKind.IsNone() ? TOptional<int32>() : Stockpile.FindNumberOfKind(SoldKind);
		return Number.IsSet() && Number.GetValue() == DieValue ? EActionRejection::None : EActionRejection::InvalidSoldWareKind;
	}

	EActionRejection CheckLimitedSell(const FStockpile& Stockpile, FName SoldKind)
	{
		return !SoldKind.IsNone() && Stockpile.CountOfKind(SoldKind) > 0 ? EActionRejection::None : EActionRejection::InvalidSoldWareKind;
	}

	FPlayerStock SellGain(int32 NumWares, int32 VictoryPointsPerWare)
	{
		FPlayerStock Gain;
		Gain.VictoryPoints = NumWares * VictoryPointsPerWare;
		Gain.Resources.Gold = GoldPerSell;
		return Gain;
	}

	EActionRejection CheckChop(const FTerritory& Territory, const FHex& Hex, int32 DieValue)
	{
		const TOptional<ETerrain> Terrain = Territory.GetTerrain(Hex);
		if (!Terrain.IsSet())
		{
			return EActionRejection::HexOffTerritory;
		}
		if (Terrain.GetValue() != ETerrain::Forest)
		{
			return EActionRejection::NotForest;
		}
		if (Territory.GetTile(Hex) != nullptr)
		{
			return EActionRejection::HexOccupied;
		}
		const bool bNextToTile = Hex.Neighbors().ContainsByPredicate([&Territory](const FHex& Neighbor) { return Territory.GetTile(Neighbor) != nullptr; });
		if (!bNextToTile)
		{
			return EActionRejection::ForestNotNextToTile;
		}
		const TOptional<int32> Number = Territory.GetChopNumber(Hex);
		return Number.IsSet() && Number.GetValue() == DieValue ? EActionRejection::None : EActionRejection::ChopNumberMismatch;
	}

	FPlayerStock ChopGain(int32 ExtraMaterials)
	{
		FPlayerStock Gain;
		Gain.Resources.Materials = ChopMaterials + FMath::Max(ExtraMaterials, 0);
		return Gain;
	}

	TArray<FHex> FindChoppableHexes(const FTerritory& Territory, int32 DieValue)
	{
		TArray<FHex> Choppable;
		for (const TPair<FHex, int32>& Chop : Territory.GetChopNumbers())
		{
			if (CheckChop(Territory, Chop.Key, DieValue) == EActionRejection::None)
			{
				Choppable.Add(Chop.Key);
			}
		}
		FHex::SortByQThenR(Choppable);
		return Choppable;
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
		Gain.Resources.Gold = Request.NumGoods() * GoldPerTradedGood;
		return Gain;
	}

	EActionRejection CheckGrow(int32 Food)
	{
		return Food >= 0 && Food <= MaxGrowFood ? EActionRejection::None : EActionRejection::InvalidGrowFood;
	}

	FPlayerStock GrowCost(int32 Food)
	{
		FPlayerStock Cost;
		Cost.Resources.Food = Food;
		return Cost;
	}

	FPlayerStock GrowGain(int32 Food)
	{
		FPlayerStock Gain;
		Gain.Population = GrowPopulation + Food * GrowPopulationPerFood;
		return Gain;
	}

	EActionRejection CheckDieAdjustment(const FDieAdjustment& Adjustment)
	{
		return FMath::Abs(Adjustment.Steps) <= MaxDieSteps ? EActionRejection::None : EActionRejection::InvalidDieAdjustment;
	}

	FPlayerStock DieAdjustmentCost(const FDieAdjustment& Adjustment)
	{
		FPlayerStock Cost;
		Cost.Population = FMath::Abs(Adjustment.Steps) * PopulationPerDieStep;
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
		return Adjustment.Steps != 0 ? EActionRejection::FreeActionAdjusted : EActionRejection::None;
	}

	bool IsGoldenAge(const FActionDiceRoll& Roll, const FRuleModifiers& Modifiers)
	{
		return DieValueDistance(Roll[0], Roll[1]) <= Modifiers.GoldenAgeReach;
	}

	FPlayerStock GoldenAgeGoldGain()
	{
		FPlayerStock Gain;
		Gain.Resources.Gold = GoldenAgeGold;
		return Gain;
	}

	TArray<FHex> FindBuildableHexes(const FTerritory& Territory, const FTileSpec& Tile, int32 DieValue, const FRuleModifiers& Modifiers)
	{
		return FindBuildableHexes(Territory, Tile, DieValue, Modifiers, [](FName) { return TOptional<FTileSpec>(); });
	}

	TArray<FHex> FindBuildableHexes(const FTerritory& Territory, const FTileSpec& Tile, int32 DieValue, const FRuleModifiers& Modifiers,
		FTileSpecLookup Lookup)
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
			if (CheckBuildPlacement(Territory, Hex, Tile, DieValue, Modifiers, Lookup) == EActionRejection::None)
			{
				Buildable.Add(Hex);
			}
		}
		return Buildable;
	}

	TArray<int32> FindBuildDieValues(const FTerritory& Territory, const FHex& Hex, const FTileSpec& Tile, const FRuleModifiers& Modifiers)
	{
		return FindBuildDieValues(Territory, Hex, Tile, Modifiers, [](FName) { return TOptional<FTileSpec>(); });
	}

	TArray<int32> FindBuildDieValues(const FTerritory& Territory, const FHex& Hex, const FTileSpec& Tile, const FRuleModifiers& Modifiers,
		FTileSpecLookup Lookup)
	{
		TArray<int32> Values;
		for (int32 Value = ActionDieMin; Value <= ActionDieMax; ++Value)
		{
			if (CheckBuildPlacement(Territory, Hex, Tile, Value, Modifiers, Lookup) == EActionRejection::None)
			{
				Values.Add(Value);
			}
		}
		return Values;
	}

	TArray<FHex> FindUpgradeMarkCandidates(const FTerritory& Territory, const FHex& WonderHex, TConstArrayView<FTileSpec> Tiles)
	{
		TArray<FHex> Candidates;
		for (const FHex& Neighbor : WonderHex.Neighbors())
		{
			const TOptional<ETerrain> Terrain = Territory.GetTerrain(Neighbor);
			if (!Terrain.IsSet() || Territory.GetTile(Neighbor) != nullptr)
			{
				continue;
			}
			const bool bSomeTileAllows = Algo::AnyOf(Tiles, [&Terrain](const FTileSpec& Tile)
			{
				return Tile.Category != ETileCategory::GreatPerson && Tile.AllowsTerrain(Terrain.GetValue());
			});
			if (bSomeTileAllows)
			{
				Candidates.Add(Neighbor);
			}
		}
		return Candidates;
	}

	TArray<FHex> PlaceUpgradeMarks(FTerritory& Territory, const FHex& WonderHex, int32 NumMarks, TConstArrayView<FTileSpec> Tiles,
		FRandomStream& Random)
	{
		TArray<FHex> Candidates = FindUpgradeMarkCandidates(Territory, WonderHex, Tiles);
		const int32 NumMarked = FMath::Clamp(NumMarks, 0, Candidates.Num());
		// A partial Fisher-Yates shuffle: the first NumMarked candidates end up a uniform random pick.
		for (int32 Index = 0; Index < NumMarked; ++Index)
		{
			Candidates.Swap(Index, Random.RandRange(Index, Candidates.Num() - 1));
			Territory.MarkUpgrade(Candidates[Index]);
		}
		Candidates.SetNum(NumMarked);
		return Candidates;
	}
}
