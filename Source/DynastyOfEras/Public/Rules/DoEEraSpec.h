#pragma once

#include "CoreMinimal.h"

namespace DoE::Rules
{
	/** How many copies of one tile type an Era puts into the Market. */
	struct FMarketEntry
	{
		FName TileId;
		int32 Count = 0;
	};

	/** The rules-relevant definition of an Era: its place in the fixed Era order and the tiles it brings to the Market. */
	struct FEraSpec
	{
		int32 Order = 0;
		TArray<FMarketEntry> MarketTiles;
	};
}
