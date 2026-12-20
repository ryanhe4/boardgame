#include "Data/DoEDataTypes.h"

#include "Data/DoETileDefinition.h"
#include "GAS/DoEGameplayTags.h"

namespace
{
	/** Finds the row of a mirror-enum value in its mapping table. Every value has a row; a missing one is a bug. */
	template <typename RowType, int32 N, typename EnumType>
	const RowType& FindRow(const RowType (&Rows)[N], EnumType Value)
	{
		for (const RowType& Row : Rows)
		{
			if (Row.Asset == Value)
			{
				return Row;
			}
		}
		checkNoEntry();
		return Rows[0];
	}

	/** Finds the row of a rule-core value in a mapping table, for converting back to the mirror enum. */
	template <typename RowType, int32 N, typename EnumType>
	const RowType& FindRulesRow(const RowType (&Rows)[N], EnumType Value)
	{
		for (const RowType& Row : Rows)
		{
			if (Row.Rules == Value)
			{
				return Row;
			}
		}
		checkNoEntry();
		return Rows[0];
	}

	struct FTerrainRow
	{
		EDoETerrain Asset;
		DoE::Rules::ETerrain Rules;
	};

	const FTerrainRow TerrainRows[] = {
		{ EDoETerrain::Plains, DoE::Rules::ETerrain::Plains },
		{ EDoETerrain::Hills, DoE::Rules::ETerrain::Hills },
		{ EDoETerrain::River, DoE::Rules::ETerrain::River },
		{ EDoETerrain::Coast, DoE::Rules::ETerrain::Coast },
		{ EDoETerrain::Mountain, DoE::Rules::ETerrain::Mountain },
		{ EDoETerrain::Forest, DoE::Rules::ETerrain::Forest },
	};

	/**
	 * Maps a tile definition's category to the rule core and to its tag. The Capital has no
	 * tile definition, so Tile.Category.Settlement.Capital is not mapped here.
	 */
	struct FCategoryRow
	{
		EDoETileCategory Asset;
		DoE::Rules::ETileCategory Rules;
		const FNativeGameplayTag& Tag;
	};

	template <typename EnumType>
	const FCategoryRow& FindCategory(EnumType Category)
	{
		// Function-local so the native tags are constructed before the table refers to them.
		static const FCategoryRow Rows[] = {
			{ EDoETileCategory::Settlement, DoE::Rules::ETileCategory::Settlement, DoE::Tags::Tile_Category_Settlement },
			{ EDoETileCategory::Development, DoE::Rules::ETileCategory::Development, DoE::Tags::Tile_Category_Development },
			{ EDoETileCategory::Building, DoE::Rules::ETileCategory::Building, DoE::Tags::Tile_Category_Building },
			{ EDoETileCategory::Wonder, DoE::Rules::ETileCategory::Wonder, DoE::Tags::Tile_Category_Wonder },
			{ EDoETileCategory::GreatPerson, DoE::Rules::ETileCategory::GreatPerson, DoE::Tags::Tile_Category_GreatPerson },
			{ EDoETileCategory::Ship, DoE::Rules::ETileCategory::Ship, DoE::Tags::Tile_Category_Ship },
		};
		if constexpr (std::is_same_v<EnumType, EDoETileCategory>)
		{
			return FindRow(Rows, Category);
		}
		else
		{
			return FindRulesRow(Rows, Category);
		}
	}

	struct FEraRow
	{
		EDoEEra Asset;
		DoE::Rules::EEra Rules;
	};

	const FEraRow EraRows[] = {
		{ EDoEEra::Ancient, DoE::Rules::EEra::Ancient },
		{ EDoEEra::Classical, DoE::Rules::EEra::Classical },
		{ EDoEEra::Medieval, DoE::Rules::EEra::Medieval },
		{ EDoEEra::Renaissance, DoE::Rules::EEra::Renaissance },
		{ EDoEEra::Industrial, DoE::Rules::EEra::Industrial },
	};
}

DoE::Rules::FResources FDoEResourceAmounts::ToRules() const
{
	return { Gold, Food, Materials, Luxuries };
}

DoE::Rules::FPlayerStock FDoEStockAmounts::ToRules() const
{
	DoE::Rules::FPlayerStock Stock;
	Stock.Resources = Resources.ToRules();
	Stock.VictoryPoints = VictoryPoints;
	return Stock;
}

FDoEStockAmounts FDoEStockAmounts::FromRules(const DoE::Rules::FPlayerStock& Stock)
{
	FDoEStockAmounts Amounts;
	Amounts.Resources.Gold = Stock.Resources.Gold;
	Amounts.Resources.Food = Stock.Resources.Food;
	Amounts.Resources.Materials = Stock.Resources.Materials;
	Amounts.Resources.Luxuries = Stock.Resources.Luxuries;
	Amounts.VictoryPoints = Stock.VictoryPoints;
	return Amounts;
}

TOptional<DoE::Rules::FAdjacencyBonus> FDoEAdjacencyBonus::ToRules() const
{
	if (VictoryPointsEach < 1)
	{
		return {};
	}
	DoE::Rules::FAdjacencyBonus Bonus;
	switch (NeighborKind)
	{
	case EDoEAdjacencyNeighbor::Terrain:
		Bonus.Neighbor.Set<DoE::Rules::ETerrain>(DoE::Data::ToRules(NeighborTerrain));
		break;
	case EDoEAdjacencyNeighbor::TileCategory:
		Bonus.Neighbor.Set<DoE::Rules::ETileCategory>(DoE::Data::ToRules(NeighborCategory));
		break;
	case EDoEAdjacencyNeighbor::TileType:
		if (NeighborTile == nullptr)
		{
			return {};
		}
		Bonus.Neighbor.Set<DoE::Rules::FTileTypeRef>({ NeighborTile->GetTileId() });
		break;
	case EDoEAdjacencyNeighbor::SameAnimalInPasture:
		Bonus.Neighbor.Set<DoE::Rules::FSameAnimalInPasture>({});
		break;
	}
	Bonus.VictoryPointsEach = VictoryPointsEach;
	return Bonus;
}

TOptional<DoE::Rules::FNeighborTerrainValue> FDoENeighborTerrainValue::ToRules() const
{
	if (AmountEach < 1)
	{
		return {};
	}
	DoE::Rules::FNeighborTerrainValue Value;
	Value.Terrain = DoE::Data::ToRules(Terrain);
	switch (Stat)
	{
	case EDoETerritoryStat::Culture:
		Value.Stat = DoE::Rules::ETerritoryStat::Culture;
		break;
	case EDoETerritoryStat::Science:
		Value.Stat = DoE::Rules::ETerritoryStat::Science;
		break;
	case EDoETerritoryStat::Military:
		Value.Stat = DoE::Rules::ETerritoryStat::Military;
		break;
	}
	Value.AmountEach = AmountEach;
	return Value;
}

namespace
{
	/** Whether Tag names a Trait: a child of Tile.Trait, not Tile.Trait itself. */
	bool IsTraitTag(const FGameplayTag& Tag)
	{
		return Tag.MatchesTag(DoE::Tags::Tile_Trait) && Tag != DoE::Tags::Tile_Trait;
	}

	DoE::Rules::EBonusAction ToRulesBonusAction(EDoEBonusAction Action)
	{
		switch (Action)
		{
		case EDoEBonusAction::Acquire: return DoE::Rules::EBonusAction::Acquire;
		case EDoEBonusAction::Trade: return DoE::Rules::EBonusAction::Trade;
		case EDoEBonusAction::Grow: return DoE::Rules::EBonusAction::Grow;
		case EDoEBonusAction::Sell: return DoE::Rules::EBonusAction::Sell;
		case EDoEBonusAction::Build:
		default: return DoE::Rules::EBonusAction::Build;
		}
	}

	/** Whether a Passive may give Gain: no negative amount, and something at all. */
	bool IsValidGain(const DoE::Rules::FResources& Gain, int32 Population, int32 VictoryPoints = 0)
	{
		int32 Total = 0;
		for (const int32 Amount : { Gain.Gold, Gain.Food, Gain.Materials, Gain.Luxuries, Population, VictoryPoints })
		{
			if (Amount < 0)
			{
				return false;
			}
			Total += Amount;
		}
		return Total > 0;
	}
}

bool FDoEPassive::ToRules(TOptional<DoE::Rules::FPassive>& Out) const
{
	Out.Reset();
	if (Kind == EDoEPassiveKind::None)
	{
		return true;
	}
	TOptional<DoE::Rules::FTileCondition> Counts;
	// What an end-game scoring Passive counts: what was Sold, or (set below) the tiles Counts matches.
	TOptional<DoE::Rules::FEndGameCount> EndGameCounts;
	switch (Condition)
	{
	case EDoEPassiveCondition::None:
		break;
	case EDoEPassiveCondition::TileCategory:
		Counts.Emplace(TInPlaceType<DoE::Rules::ETileCategory>(), DoE::Data::ToRules(ConditionCategory));
		break;
	case EDoEPassiveCondition::TileType:
		if (ConditionTile == nullptr)
		{
			return false;
		}
		Counts.Emplace(TInPlaceType<DoE::Rules::FTileTypeRef>(), DoE::Rules::FTileTypeRef{ ConditionTile->GetTileId() });
		break;
	case EDoEPassiveCondition::Trait:
		if (!IsTraitTag(ConditionTrait))
		{
			return false;
		}
		Counts.Emplace(TInPlaceType<DoE::Rules::FTileTrait>(), DoE::Rules::FTileTrait{ ConditionTrait.GetTagName() });
		break;
	case EDoEPassiveCondition::SoldWareKind:
		EndGameCounts.Emplace(TInPlaceType<DoE::Rules::FSoldWareKinds>());
		break;
	case EDoEPassiveCondition::SoldWare:
		EndGameCounts.Emplace(TInPlaceType<DoE::Rules::FSoldWares>());
		break;
	case EDoEPassiveCondition::LivestockKinds:
		EndGameCounts.Emplace(TInPlaceType<DoE::Rules::FLivestockKinds>());
		break;
	case EDoEPassiveCondition::CityCompletions:
		EndGameCounts.Emplace(TInPlaceType<DoE::Rules::FCityCompletions>());
		break;
	}
	switch (Kind)
	{
	case EDoEPassiveKind::EndGameScore:
		if (VictoryPoints < 1)
		{
			return false;
		}
		if (Counts.IsSet())
		{
			EndGameCounts.Emplace(TInPlaceType<DoE::Rules::FTileCondition>(), Counts.GetValue());
		}
		Out.Emplace().Effect.Set<DoE::Rules::FEndGameScorePassive>({ EndGameCounts, VictoryPoints });
		return true;
	case EDoEPassiveKind::ActionBonus:
	{
		DoE::Rules::FActionBonusPassive Bonus;
		Bonus.Action = ToRulesBonusAction(BonusAction);
		// Only Acquire and Build take a tile the condition could match.
		const bool bTakesTile = Bonus.Action == DoE::Rules::EBonusAction::Acquire || Bonus.Action == DoE::Rules::EBonusAction::Build;
		if (Counts.IsSet() && !bTakesTile)
		{
			return false;
		}
		Bonus.Taken = Counts;
		Bonus.Resources = BonusResources.ToRules();
		Bonus.Population = BonusPopulation;
		Bonus.VictoryPoints = BonusVictoryPoints;
		if (!IsValidGain(Bonus.Resources, Bonus.Population, Bonus.VictoryPoints))
		{
			return false;
		}
		Out.Emplace().Effect.Set<DoE::Rules::FActionBonusPassive>(MoveTemp(Bonus));
		return true;
	}
	case EDoEPassiveKind::DieAdjust:
	{
		DoE::Rules::FDieAdjustPassive Adjust;
		Adjust.Action = ToRulesBonusAction(BonusAction);
		// Grow and Sell read no die value, so a free step would do nothing. Its targets are tiles, never what was Sold
		// or another tally.
		if (BonusAction == EDoEBonusAction::Grow || BonusAction == EDoEBonusAction::Sell || DieSteps < 1 || EndGameCounts.IsSet())
		{
			return false;
		}
		if (Counts.IsSet())
		{
			Adjust.Targets.Add(Counts.GetValue());
		}
		for (const FGameplayTag& Trait : AlsoTargetTraits)
		{
			if (!IsTraitTag(Trait))
			{
				return false;
			}
			Adjust.Targets.Emplace(TInPlaceType<DoE::Rules::FTileTrait>(), DoE::Rules::FTileTrait{ Trait.GetTagName() });
		}
		// Only Acquire and Build take a tile a target could match.
		if (!Adjust.Targets.IsEmpty() && Adjust.Action == DoE::Rules::EBonusAction::Trade)
		{
			return false;
		}
		Adjust.Steps = DieSteps;
		Out.Emplace().Effect.Set<DoE::Rules::FDieAdjustPassive>(MoveTemp(Adjust));
		return true;
	}
	case EDoEPassiveKind::EraEndIncome:
	{
		// It pays for each tile counted, so without a tile condition there is nothing to pay for.
		if (!Counts.IsSet())
		{
			return false;
		}
		DoE::Rules::FEraEndIncomePassive Income{ Counts.GetValue(), BonusResources.ToRules(), BonusPopulation };
		if (!IsValidGain(Income.Resources, Income.Population))
		{
			return false;
		}
		Out.Emplace().Effect.Set<DoE::Rules::FEraEndIncomePassive>(MoveTemp(Income));
		return true;
	}
	default:
		return false;
	}
}

bool FDoEGreatPersonPassive::ToRules(TOptional<DoE::Rules::FGreatPersonPassive>& Out) const
{
	using namespace DoE::Rules;
	Out.Reset();
	switch (Kind)
	{
	case EDoEGreatPersonPassiveKind::None:
		return true;
	case EDoEGreatPersonPassiveKind::AcquireFromNeighboringSector:
		Out.Emplace().Kind.Set<FAcquireFromNeighboringSector>({});
		return true;
	case EDoEGreatPersonPassiveKind::ExtraHoldingAreaSlot:
		Out.Emplace().Kind.Set<FExtraHoldingAreaSlot>({});
		return true;
	case EDoEGreatPersonPassiveKind::TerrainException:
		if (TerrainExceptionCategory == EDoETileCategory::GreatPerson)
		{
			return false;
		}
		Out.Emplace().Kind.Set<FTerrainException>({ DoE::Data::ToRules(TerrainExceptionCategory), DoE::Data::ToRules(TerrainExceptionTerrain) });
		return true;
	case EDoEGreatPersonPassiveKind::GoldenAgeOnNeighboringDice:
		Out.Emplace().Kind.Set<FGoldenAgeOnNeighboringDice>({});
		return true;
	case EDoEGreatPersonPassiveKind::SettlementsTwoApart:
		Out.Emplace().Kind.Set<FSettlementsTwoApart>({});
		return true;
	}
	return false;
}

namespace DoE::Data
{
	TOptional<DoE::Rules::EGreatPersonOneShot> ToRules(EDoEGreatPersonOneShot OneShot)
	{
		switch (OneShot)
		{
		case EDoEGreatPersonOneShot::AdvanceAndKeepOnTop: return DoE::Rules::EGreatPersonOneShot::AdvanceAndKeepOnTop;
		default: return {};
		}
	}

	DoE::Rules::ETerrain ToRules(EDoETerrain Terrain)
	{
		return FindRow(TerrainRows, Terrain).Rules;
	}

	DoE::Rules::ETileCategory ToRules(EDoETileCategory Category)
	{
		return FindCategory(Category).Rules;
	}

	DoE::Rules::EEra ToRules(EDoEEra Era)
	{
		return FindRow(EraRows, Era).Rules;
	}

	EDoETerrain FromRules(DoE::Rules::ETerrain Terrain)
	{
		return FindRulesRow(TerrainRows, Terrain).Asset;
	}

	EDoETileCategory FromRules(DoE::Rules::ETileCategory Category)
	{
		return FindCategory(Category).Asset;
	}

	EDoEEra FromRules(DoE::Rules::EEra Era)
	{
		return FindRulesRow(EraRows, Era).Asset;
	}

	FGameplayTag ToTag(EDoETileCategory Category)
	{
		return FindCategory(Category).Tag;
	}
}
