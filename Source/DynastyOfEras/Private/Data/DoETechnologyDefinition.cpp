#include "Data/DoETechnologyDefinition.h"

#include "GAS/DoEGameplayTags.h"

TOptional<DoE::Rules::FTechnologyEffect> FDoETechnologyEffect::ToRules() const
{
	using namespace DoE::Rules;
	FProductionTileCondition Counts;
	switch (Condition)
	{
	case EDoETechnologyCondition::Terrain:
		Counts.Set<ETerrain>(DoE::Data::ToRules(ConditionTerrain));
		break;
	case EDoETechnologyCondition::TileCategory:
		Counts.Set<ETileCategory>(DoE::Data::ToRules(ConditionCategory));
		break;
	case EDoETechnologyCondition::Trait:
		// A Trait is a child of Tile.Trait, not Tile.Trait itself.
		if (!ConditionTrait.MatchesTag(DoE::Tags::Tile_Trait) || ConditionTrait == DoE::Tags::Tile_Trait)
		{
			return {};
		}
		Counts.Set<FTileTrait>(FTileTrait{ ConditionTrait.GetTagName() });
		break;
	default:
		return {};
	}
	switch (Kind)
	{
	case EDoETechnologyEffectKind::TileProduction:
	{
		const FResources Each = Production.ToRules();
		if (Each == FResources())
		{
			return {};
		}
		FTechnologyEffect Effect;
		Effect.Set<FTileProductionBonus>(FTileProductionBonus{ Counts, Each });
		return Effect;
	}
	default:
		return {};
	}
}

UDoETechnologyDefinition::UDoETechnologyDefinition()
{
	DefinitionType = TEXT("TechnologyDefinition");
}

TOptional<DoE::Rules::FTechnologySpec> UDoETechnologyDefinition::ToTechnologySpec() const
{
	const TOptional<DoE::Rules::FTechnologyEffect> RulesEffect = Effect.ToRules();
	if (!RulesEffect.IsSet())
	{
		return {};
	}
	DoE::Rules::FTechnologySpec Spec;
	Spec.TechnologyId = GetTechnologyId();
	Spec.Era = DoE::Data::ToRules(Era);
	Spec.Prerequisite = Prerequisite ? Prerequisite->GetTechnologyId() : NAME_None;
	Spec.Effect = RulesEffect.GetValue();
	return Spec;
}
