#include "Rules/DoEEconomy.h"

#include "Rules/DoETechnologies.h"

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

	FResources TerritoryProduction(const FTerritory& Territory, FTileSpecLookup Lookup, const FRuleModifiers& Modifiers)
	{
		FResources Total;
		for (const TPair<FHex, FPlacedTile>& Placed : Territory.GetTiles())
		{
			// A tile without a spec (the Capital) produces nothing, and Technologies add nothing for it either.
			const TOptional<FTileSpec> Spec = Lookup(Placed.Value.TileId);
			if (!Spec.IsSet())
			{
				continue;
			}
			if (Spec->Category == ETileCategory::Development)
			{
				Total += Spec->Production;
			}
			for (const FTileProductionBonus& Bonus : Modifiers.TileProductionBonuses)
			{
				if (TechnologyCounts(Bonus.Counts, Territory, Placed.Key, Spec.GetValue()))
				{
					Total += Bonus.ProductionEach;
				}
			}
		}
		return Total;
	}
}
