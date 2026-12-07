#pragma once

#include "CoreMinimal.h"
#include "Misc/TVariant.h"
#include "Rules/DoETerritory.h"
#include "Rules/DoETileTerms.h"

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
	 * Which placed tiles a Technology's per-tile effect counts (extra Production, or extra Culture, Science or Military):
	 * those on a Terrain, of a tile category, or with a Trait.
	 */
	using FTechnologyTileCondition = TVariant<ETerrain, ETileCategory, FTileTrait>;

	/** Extra Production a Technology gives its Player at the end of every Era: ProductionEach for each placed tile Counts matches. */
	struct FTileProductionBonus
	{
		FTechnologyTileCondition Counts;
		FResources ProductionEach;
	};

	/** Culture, Science or Military a Technology adds to its Player's Territory total: AmountEach for each placed tile Counts matches. */
	struct FTileValueBonus
	{
		FTechnologyTileCondition Counts;
		ETerritoryStat Stat = ETerritoryStat::Science;
		int32 AmountEach = 0;
	};

	/**
	 * The rules that can differ between Players, as input to the action rules. The defaults are the normal rules;
	 * a Great Person's Passive in the Pantheon and a learned Technology change them (ADR-0005, ADR-0006, ADR-0009).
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
		/** Extra Production at the end of every Era, from the Technologies the Player has learned (DoE::Rules::TerritoryProduction). */
		TArray<FTileProductionBonus> TileProductionBonuses;
		/** Extra Culture, Science and Military on the Territory, from learned Technologies (DoE::Rules::TerritoryCulture and the like). */
		TArray<FTileValueBonus> TileValueBonuses;
		/** Materials a Chop gains on top of DoE::Rules::ChopMaterials. */
		int32 ChopExtraMaterials = 0;
		/** How many Storehouse Sectors a Ship takes after the chosen one, in rising order wrapping 6 to 1 (DoE::Rules::ShipStorehouseSectors). */
		int32 ExtraStorehouseSectors = 0;
	};
}
