#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "Rules/DoEActions.h"
#include "Rules/DoEScoring.h"
#include "Rules/DoETerritory.h"
#include "Rules/DoETileSpec.h"

/**
 * Where resources come from (#15), outside the actions: what a Player starts with and what their tiles produce.
 * Players start with a little Gold, some random goods and more Population the later they act; placed Developments
 * produce when an Era ends.
 */
namespace DoE::Rules
{
	// Balance numbers the rules leave open (#15). Change them here.
	/** Gold every Player starts with. */
	inline constexpr int32 StartingGold = 1;
	/** Goods (Food, Materials or Luxuries, drawn at random) every Player starts with. */
	inline constexpr int32 StartingGoods = 3;
	/** Tiles dealt into the Black Market when each Era starts, however many Players there are. */
	inline constexpr int32 BlackMarketSize = 8;
	/** Gold a Purchase from the Black Market costs, whichever tile it is. */
	inline constexpr int32 GoldPerPurchase = 2;

	/** What a Purchase pays: GoldPerPurchase Gold, whichever tile it is. */
	DYNASTYOFERAS_API FPlayerStock PurchaseCost();

	/**
	 * What the Player at PlayOrderPosition (0 for the first to act) starts the game with: StartingGold, StartingGoods
	 * goods each drawn at random from Random, and Population of PlayOrderPosition + 1, making up for acting later.
	 */
	DYNASTYOFERAS_API FPlayerStock StartingStock(int32 PlayOrderPosition, FRandomStream& Random);

	/**
	 * What every placed Development on the Territory produces, added up, and the extra Production of Modifiers (a learned
	 * Technology's, for each placed tile it counts): paid to its Player when an Era ends. Other tiles produce nothing of their own.
	 */
	DYNASTYOFERAS_API FResources TerritoryProduction(const FTerritory& Territory, FTileSpecLookup Lookup,
		const FRuleModifiers& Modifiers = FRuleModifiers());
}
