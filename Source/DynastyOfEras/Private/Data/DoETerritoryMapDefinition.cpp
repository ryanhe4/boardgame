#include "Data/DoETerritoryMapDefinition.h"

UDoETerritoryMapDefinition::UDoETerritoryMapDefinition()
{
	DefinitionType = TEXT("TerritoryMapDefinition");
}

TOptional<DoE::Rules::FTerritoryMap> UDoETerritoryMapDefinition::ToTerritoryMap() const
{
	DoE::Rules::FTerritoryMap Map;
	for (const FDoEMapHex& Hex : Hexes)
	{
		const DoE::Rules::FHex Key(Hex.Q, Hex.R);
		if (Map.Terrain.Contains(Key))
		{
			return {};
		}
		Map.Terrain.Add(Key, DoE::Data::ToRules(Hex.Terrain));
	}
	return Map;
}
