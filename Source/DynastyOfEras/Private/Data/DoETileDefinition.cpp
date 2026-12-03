#include "Data/DoETileDefinition.h"
#include "Rules/DoEActions.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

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
	Spec.bAdvancesOnPlayOrderTrack = bAdvancesOnPlayOrderTrack;
	if (Spec.Category == DoE::Rules::ETileCategory::Wonder)
	{
		if (UpgradeMarks < 1 || UpgradeMarks > 2)
		{
			return {};
		}
		Spec.UpgradeMarks = UpgradeMarks;
	}
	Spec.Culture = Culture;
	Spec.Science = Science;
	if (Spec.Category == DoE::Rules::ETileCategory::Ship)
	{
		// A Ship has no Production (a Development's only), Passive, Culture or Science, whatever its asset says.
		Spec.bTakesStorehouseSector = true;
		Spec.Culture = 0;
		Spec.Science = 0;
	}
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
	if (Spec.Category == DoE::Rules::ETileCategory::Ship)
	{
		Spec.Passive.Reset();
	}
	if (Spec.Category == DoE::Rules::ETileCategory::GreatPerson)
	{
		if (!GreatPersonPassive.ToRules(Spec.GreatPersonPassive))
		{
			return {};
		}
		Spec.GreatPersonOneShot = DoE::Data::ToRules(GreatPersonOneShot);
	}
	for (const FGameplayTag& Trait : TraitTags)
	{
		Spec.Traits.Add(Trait.GetTagName());
	}
	return Spec;
}

#if WITH_EDITOR
EDataValidationResult UDoETileDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (Category == EDoETileCategory::GreatPerson)
	{
		const bool bHasPassive = GreatPersonPassive.Kind != EDoEGreatPersonPassiveKind::None;
		const bool bHasOneShot = DoE::Data::ToRules(GreatPersonOneShot).IsSet();
		if (bHasPassive == bHasOneShot)
		{
			Context.AddError(FText::FromString(bHasPassive
				? TEXT("A Great Person has a Passive or a one-time effect, not both.")
				: TEXT("A Great Person needs a Passive or a one-time effect.")));
			Result = EDataValidationResult::Invalid;
		}
	}
	return Result;
}
#endif

FGameplayTag UDoETileDefinition::GetCategoryTag() const
{
	return DoE::Data::ToTag(Category);
}
