#include "Data/DoEDataTypes.h"

#include "Data/DoETileDefinition.h"
#include "GAS/DoEGameplayTags.h"

namespace
{
	/** The one place a tile category is mapped: to the rule core and to its tag. */
	struct FCategoryRow
	{
		EDoETileCategory Asset;
		DoE::Rules::ETileCategory Rules;
		const FNativeGameplayTag& Tag;
	};

	const FCategoryRow& FindCategory(EDoETileCategory Category)
	{
		static const FCategoryRow Rows[] = {
			{ EDoETileCategory::Settlement, DoE::Rules::ETileCategory::Settlement, DoE::Tags::Tile_Category_Settlement },
			{ EDoETileCategory::Development, DoE::Rules::ETileCategory::Development, DoE::Tags::Tile_Category_Development },
			{ EDoETileCategory::Building, DoE::Rules::ETileCategory::Building, DoE::Tags::Tile_Category_Building },
			{ EDoETileCategory::Wonder, DoE::Rules::ETileCategory::Wonder, DoE::Tags::Tile_Category_Wonder },
			{ EDoETileCategory::GreatPerson, DoE::Rules::ETileCategory::GreatPerson, DoE::Tags::Tile_Category_GreatPerson },
		};
		for (const FCategoryRow& Row : Rows)
		{
			if (Row.Asset == Category)
			{
				return Row;
			}
		}
		checkNoEntry();
		return Rows[0];
	}
}

DoE::Rules::FResources FDoEResourceAmounts::ToRules() const
{
	return { Gold, Food, Materials, Luxuries };
}

TOptional<DoE::Rules::FAdjacencyBonus> FDoEAdjacencyBonus::ToRules() const
{
	DoE::Rules::FAdjacencyBonus Bonus;
	switch (NeighborKind)
	{
	case EDoEAdjacencyNeighbor::Terrain:
		Bonus.Neighbor.Set<DoE::Rules::ETerrain>(DoE::Data::ToRules(NeighborTerrain));
		break;
	case EDoEAdjacencyNeighbor::TileCategory:
		Bonus.Neighbor.Set<DoE::Rules::ETileCategory>(DoE::Data::ToRules(NeighborCategory));
		break;
	case EDoEAdjacencyNeighbor::Tile:
		if (NeighborTile == nullptr)
		{
			return {};
		}
		Bonus.Neighbor.Set<DoE::Rules::FTileTypeRef>({ NeighborTile->GetTileId() });
		break;
	}
	Bonus.VictoryPointsEach = VictoryPointsEach;
	return Bonus;
}

namespace DoE::Data
{
	DoE::Rules::ETerrain ToRules(EDoETerrain Terrain)
	{
		switch (Terrain)
		{
		case EDoETerrain::Plains: return DoE::Rules::ETerrain::Plains;
		case EDoETerrain::Hills: return DoE::Rules::ETerrain::Hills;
		case EDoETerrain::River: return DoE::Rules::ETerrain::River;
		case EDoETerrain::Coast: return DoE::Rules::ETerrain::Coast;
		case EDoETerrain::Mountain: return DoE::Rules::ETerrain::Mountain;
		}
		checkNoEntry();
		return DoE::Rules::ETerrain::Plains;
	}

	DoE::Rules::ETileCategory ToRules(EDoETileCategory Category)
	{
		return FindCategory(Category).Rules;
	}

	DoE::Rules::EEra ToRules(EDoEEra Era)
	{
		switch (Era)
		{
		case EDoEEra::Ancient: return DoE::Rules::EEra::Ancient;
		case EDoEEra::Classical: return DoE::Rules::EEra::Classical;
		case EDoEEra::Medieval: return DoE::Rules::EEra::Medieval;
		case EDoEEra::Renaissance: return DoE::Rules::EEra::Renaissance;
		case EDoEEra::Industrial: return DoE::Rules::EEra::Industrial;
		}
		checkNoEntry();
		return DoE::Rules::EEra::Ancient;
	}

	FGameplayTag ToTag(EDoETileCategory Category)
	{
		return FindCategory(Category).Tag;
	}
}
