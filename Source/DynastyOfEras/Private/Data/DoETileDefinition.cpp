#include "Data/DoETileDefinition.h"
#include "Rules/DoEActions.h"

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
	Spec.Cost = Cost.ToRules();
	Spec.Production = Production.ToRules();
	Spec.BuildEffect = BuildEffect.ToRules();
	if (FreeActions < 0)
	{
		return {};
	}
	Spec.FreeActions = FreeActions;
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
	if (!Passive.ToRules(Spec.Passive))
	{
		return {};
	}
	for (const FGameplayTag& Trait : TraitTags)
	{
		Spec.Traits.Add(Trait.GetTagName());
	}
	if (Spec.Category == DoE::Rules::ETileCategory::GreatPerson)
	{
		for (const EDoETileCategory Upgradable : UpgradableCategories)
		{
			const DoE::Rules::ETileCategory RulesCategory = DoE::Data::ToRules(Upgradable);
			if (!DoE::Rules::IsUpgradable(RulesCategory) || Spec.UpgradableCategories.Contains(RulesCategory))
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
