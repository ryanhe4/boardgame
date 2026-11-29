#include "Data/DoETileDefinition.h"

UDoETileDefinition::UDoETileDefinition()
{
	DefinitionType = TEXT("TileDefinition");
}

TOptional<DoE::Rules::FTileSpec> UDoETileDefinition::ToTileSpec() const
{
	DoE::Rules::FTileSpec Spec;
	Spec.TileId = GetTileId();
	Spec.Category = DoE::Data::ToRules(Category);
	for (const EDoETerrain Terrain : AllowedTerrain)
	{
		Spec.AllowedTerrain.AddUnique(DoE::Data::ToRules(Terrain));
	}
	Spec.BaseVictoryPoints = BaseVictoryPoints;
	Spec.Cost = Cost.ToRules();
	Spec.Production = Production.ToRules();
	Spec.Culture = Culture;
	Spec.Science = Science;
	for (const FDoEAdjacencyBonus& Bonus : AdjacencyBonuses)
	{
		const TOptional<DoE::Rules::FAdjacencyBonus> Converted = Bonus.ToRules();
		if (!Converted.IsSet())
		{
			return {};
		}
		Spec.AdjacencyBonuses.Add(Converted.GetValue());
	}
	return Spec;
}

FGameplayTag UDoETileDefinition::GetCategoryTag() const
{
	return DoE::Data::ToTag(Category);
}
