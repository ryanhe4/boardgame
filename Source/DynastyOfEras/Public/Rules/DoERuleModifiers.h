#pragma once

#include "CoreMinimal.h"
#include "Rules/DoETerritory.h"

namespace DoE::Rules
{
	/** A tile category that may be Built on a Terrain its tiles do not allow. */
	struct FTerrainException
	{
		ETileCategory Category = ETileCategory::Development;
		ETerrain Terrain = ETerrain::Plains;

		bool operator==(const FTerrainException& Other) const = default;
	};

	/**
	 * The rules that can differ between Players, as input to the action rules. The defaults are the normal rules;
	 * a Great Person's Passive in the Pantheon changes them (ADR-0005, ADR-0006).
	 */
	struct FRuleModifiers
	{
		/** Settlements, the Capital included, must be at least this many hexes apart. */
		int32 MinSettlementDistance = 3;
		/** How many tiles the Holding Area holds. */
		int32 HoldingAreaSlots = 3;
		/** How far, wrapping 6 and 1, a Market Sector may be from the Action Die value to Acquire from it. */
		int32 AcquireSectorReach = 0;
		/** How far apart, wrapping 6 and 1, the two Action Dice may be for a Golden Age. */
		int32 GoldenAgeReach = 0;
		/** Categories that may also be Built on these Terrains. */
		TArray<FTerrainException> TerrainExceptions;
	};
}
