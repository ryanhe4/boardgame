#include "Rules/DoEEconomy.h"

namespace DoE::Rules
{
	FPlayerStock StartingStock(int32 PlayOrderPosition, FRandomStream& Random)
	{
		FPlayerStock Stock;
		Stock.Resources.Gold = StartingGold;
		Stock.Population = PlayOrderPosition + 1;
		for (int32 Good = 0; Good < StartingGoods; ++Good)
		{
			switch (Random.RandRange(0, 2))
			{
			case 0: ++Stock.Resources.Food; break;
			case 1: ++Stock.Resources.Materials; break;
			default: ++Stock.Resources.Luxuries; break;
			}
		}
		return Stock;
	}

	FPlayerStock PurchaseCost()
	{
		FPlayerStock Cost;
		Cost.Resources.Gold = GoldPerPurchase;
		return Cost;
	}

	namespace
	{
		/** Whether the tile placed on Hex, whose rules are Spec (null when unknown), is one Counts counts. */
		bool CountsForProduction(const FProductionTileCondition& Counts, const FTerritory& Territory, const FHex& Hex, const FTileSpec* Spec)
		{
			if (const ETerrain* Terrain = Counts.TryGet<ETerrain>())
			{
				return Territory.GetTerrain(Hex) == TOptional<ETerrain>(*Terrain);
			}
			if (const ETileCategory* Category = Counts.TryGet<ETileCategory>())
			{
				return Territory.GetTile(Hex)->Category == *Category;
			}
			const FTileTrait& Trait = Counts.Get<FTileTrait>();
			return Spec != nullptr && Spec->Traits.Contains(Trait.Tag);
		}
	}

	FResources TerritoryProduction(const FTerritory& Territory, FTileSpecLookup Lookup, const FRuleModifiers& Modifiers)
	{
		FResources Total;
		for (const TPair<FHex, FPlacedTile>& Placed : Territory.GetTiles())
		{
			const TOptional<FTileSpec> Spec = Lookup(Placed.Value.TileId);
			if (Spec.IsSet() && Spec->Category == ETileCategory::Development)
			{
				Total.Gold += Spec->Production.Gold;
				Total.Food += Spec->Production.Food;
				Total.Materials += Spec->Production.Materials;
				Total.Luxuries += Spec->Production.Luxuries;
			}
			for (const FTileProductionBonus& Bonus : Modifiers.TileProductionBonuses)
			{
				if (CountsForProduction(Bonus.Counts, Territory, Placed.Key, Spec.GetPtrOrNull()))
				{
					Total.Gold += Bonus.ProductionEach.Gold;
					Total.Food += Bonus.ProductionEach.Food;
					Total.Materials += Bonus.ProductionEach.Materials;
					Total.Luxuries += Bonus.ProductionEach.Luxuries;
				}
			}
		}
		return Total;
	}
}
