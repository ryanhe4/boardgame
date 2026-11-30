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
	if (AllowedTerrain.IsEmpty())
	{
		return {};
	}
	for (const EDoETerrain Terrain : AllowedTerrain)
	{
		const DoE::Rules::ETerrain RulesTerrain = DoE::Data::ToRules(Terrain);
		if (Spec.AllowedTerrain.Contains(RulesTerrain))
		{
			return {};
		}
		Spec.AllowedTerrain.Add(RulesTerrain);
	}
	Spec.BaseVictoryPoints = BaseVictoryPoints;
	Spec.EndGameVictoryPoints = EndGameVictoryPoints;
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
	if (Spec.Category == DoE::Rules::ETileCategory::GreatPerson)
	{
		for (const EDoETileCategory Upgradable : UpgradableCategories)
		{
			const DoE::Rules::ETileCategory RulesCategory = DoE::Data::ToRules(Upgradable);
			const bool bUpgradable = RulesCategory == DoE::Rules::ETileCategory::Development || RulesCategory == DoE::Rules::ETileCategory::Building;
			if (!bUpgradable || Spec.UpgradableCategories.Contains(RulesCategory))
			{
				return {};
			}
			Spec.UpgradableCategories.Add(RulesCategory);
		}
	}
	return Spec;
}

FGameplayTag UDoETileDefinition::GetCategoryTag() const
{
	return DoE::Data::ToTag(Category);
}
