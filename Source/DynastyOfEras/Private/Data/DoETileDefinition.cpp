#include "Data/DoETileDefinition.h"
#include "GAS/DoEGameplayTags.h"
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
	if (LimitedBuilds < 0)
	{
		return {};
	}
	Spec.LimitedBuilds = LimitedBuilds;
	if (LimitedSells < 0)
	{
		return {};
	}
	Spec.LimitedSells = LimitedSells;
	for (const EDoETileCategory TargetCategory : LimitedAcquireCategories)
	{
		const DoE::Rules::ETileCategory RulesCategory = DoE::Data::ToRules(TargetCategory);
		if (!DoE::Rules::IsAcquirable(RulesCategory))
		{
			return {};
		}
		Spec.LimitedAcquireTargets.Add(DoE::Rules::FTileCondition(TInPlaceType<DoE::Rules::ETileCategory>(), RulesCategory));
	}
	for (const FGameplayTag& Trait : LimitedAcquireTraits)
	{
		if (Trait == DoE::Tags::Tile_Trait || !Trait.MatchesTag(DoE::Tags::Tile_Trait))
		{
			return {};
		}
		Spec.LimitedAcquireTargets.Add(DoE::Rules::FTileCondition(TInPlaceType<DoE::Rules::FTileTrait>(), DoE::Rules::FTileTrait{ Trait.GetTagName() }));
	}
	for (const FGameplayTag& Trait : LimitedAcquireExcludedTraits)
	{
		if (Trait == DoE::Tags::Tile_Trait || !Trait.MatchesTag(DoE::Tags::Tile_Trait))
		{
			return {};
		}
		Spec.LimitedAcquireExcludedTraits.Add(Trait.GetTagName());
	}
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
	Spec.Military = Military;
	for (const FDoENeighborTerrainValue& Value : NeighborTerrainValues)
	{
		const TOptional<DoE::Rules::FNeighborTerrainValue> Converted = Value.ToRules();
		if (!Converted.IsSet())
		{
			return {};
		}
		const bool bListedTwice = Spec.NeighborTerrainValues.ContainsByPredicate([&Converted](const DoE::Rules::FNeighborTerrainValue& Other)
		{
			return Other.Terrain == Converted->Terrain && Other.Stat == Converted->Stat;
		});
		if (bListedTwice)
		{
			return {};
		}
		Spec.NeighborTerrainValues.Add(Converted.GetValue());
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
		// A Ship has no Production (a Development's only), Passive, Culture, Science or Military, whatever its asset says.
		Spec.bTakesStorehouseSector = true;
		Spec.Culture = 0;
		Spec.Science = 0;
		Spec.Military = 0;
		Spec.NeighborTerrainValues.Reset();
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
	// A Trait brings its parents below Tile.Trait along (Cattle is a Livestock), so a rule can name the parent alone.
	for (const FGameplayTag& Trait : TraitTags)
	{
		for (const FGameplayTag& Tag : Trait.GetGameplayTagParents())
		{
			if (Tag != DoE::Tags::Tile_Trait && Tag.MatchesTag(DoE::Tags::Tile_Trait))
			{
				Spec.Traits.AddUnique(Tag.GetTagName());
			}
		}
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
	if (FreeActions != 0 && Category != EDoETileCategory::Settlement)
	{
		Context.AddError(FText::FromString(TEXT("Only a Settlement gives Free Actions (ADR-0010).")));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}
#endif

FGameplayTag UDoETileDefinition::GetCategoryTag() const
{
	return DoE::Data::ToTag(Category);
}
