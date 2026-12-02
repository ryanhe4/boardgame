#pragma once

#include "CoreMinimal.h"

namespace DoE::Rules
{
	/** The Eras, in the fixed order the game moves through them. */
	enum class EEra : uint8
	{
		Ancient,
		Classical,
		Medieval,
		Renaissance,
		Industrial,
	};

	/** How many copies of one tile type an Era puts into the Market. */
	struct FMarketEntry
	{
		FName TileId;
		int32 Count = 0;
	};

	/** The rules-relevant definition of an Era: which Era it is and the tiles it brings to the Market and the Black Market. */
	struct FEraSpec
	{
		EEra Era = EEra::Ancient;
		/** At most one entry per tile type. */
		TArray<FMarketEntry> MarketTiles;
		/** The Era's own Black Market tiles, apart from MarketTiles; at most one entry per tile type. */
		TArray<FMarketEntry> BlackMarketTiles;
	};
}
