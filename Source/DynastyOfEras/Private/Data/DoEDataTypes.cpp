#include "Data/DoEDataTypes.h"

DoE::Rules::FResources FDoEResourceAmounts::ToRules() const
{
	return { Gold, Food, Materials, Luxuries };
}

DoE::Rules::FAdjacencyBonus FDoEAdjacencyBonus::ToRules() const
{
	DoE::Rules::FAdjacencyBonus Bonus;
	if (NeighborKind == EDoEAdjacencyNeighbor::Terrain)
	{
		Bonus.Neighbor.Set<DoE::Rules::ETerrain>(DoE::Data::ToRules(NeighborTerrain));
	}
	else
	{
		Bonus.Neighbor.Set<DoE::Rules::ETileCategory>(DoE::Data::ToRules(NeighborCategory));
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
		switch (Category)
		{
		case EDoETileCategory::Settlement: return DoE::Rules::ETileCategory::Settlement;
		case EDoETileCategory::Development: return DoE::Rules::ETileCategory::Development;
		case EDoETileCategory::Building: return DoE::Rules::ETileCategory::Building;
		case EDoETileCategory::Wonder: return DoE::Rules::ETileCategory::Wonder;
		case EDoETileCategory::GreatPerson: return DoE::Rules::ETileCategory::GreatPerson;
		}
		checkNoEntry();
		return DoE::Rules::ETileCategory::Development;
	}
}
