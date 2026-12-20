#include "Rules/DoEScoring.h"

#include "Rules/DoETechnologies.h"

namespace DoE::Rules
{
	namespace
	{
		/** The Victory Points at Index of a list indexed by Era or by place; 0 past its end. */
		int32 PointsAt(const TArray<int32>& VictoryPoints, int32 Index)
		{
			return VictoryPoints.IsValidIndex(Index) ? VictoryPoints[Index] : 0;
		}

		/** Whether a bonus counts a tile of this type by its category or type; Terrain bonuses never count a tile. */
		bool CountsTile(const FAdjacencyBonus& Bonus, const FTileSpec& Tile)
		{
			if (const ETileCategory* Category = Bonus.Neighbor.TryGet<ETileCategory>())
			{
				return *Category == Tile.Category;
			}
			const FTileTypeRef* Type = Bonus.Neighbor.TryGet<FTileTypeRef>();
			return Type != nullptr && Type->TileId == Tile.TileId;
		}

		bool BonusMatches(const FAdjacencyBonus& Bonus, const FTerritory& Territory, const FHex& Neighbor)
		{
			if (const ETerrain* Terrain = Bonus.Neighbor.TryGet<ETerrain>())
			{
				return Territory.GetTerrain(Neighbor) == TOptional<ETerrain>(*Terrain);
			}
			const FPlacedTile* Tile = Territory.GetTile(Neighbor);
			if (Tile == nullptr)
			{
				return false;
			}
			if (const ETileCategory* Category = Bonus.Neighbor.TryGet<ETileCategory>())
			{
				return Tile->Category == *Category;
			}
			const FTileTypeRef* Type = Bonus.Neighbor.TryGet<FTileTypeRef>();
			return Type != nullptr && Tile->TileId == Type->TileId;
		}
	}

	namespace
	{
		/** The tile's animals: its Traits below the Livestock Trait. */
		TArray<FName> LivestockAnimalsOf(const FTileSpec& Tile)
		{
			const FString AnimalPrefix = LivestockTrait.ToString() + TEXT(".");
			return Tile.Traits.FilterByPredicate([&AnimalPrefix](FName Trait) { return Trait.ToString().StartsWith(AnimalPrefix); });
		}

		/**
		 * The base Victory Points of the other tiles of the Built tile's animal in its Pasture: the Livestock joined to Hex
		 * through neighboring hexes, found from the board as it stands, any animal carrying the group on.
		 */
		int32 PastureSameAnimalPoints(const FTerritory& Territory, const FHex& Hex, const FTileSpec& Tile, FTileSpecLookup Lookup)
		{
			const TArray<FName> Animals = LivestockAnimalsOf(Tile);
			int32 Points = 0;
			TSet<FHex> Reached{ Hex };
			TArray<FHex> Frontier{ Hex };
			while (!Frontier.IsEmpty())
			{
				for (const FHex& Neighbor : Frontier.Pop().Neighbors())
				{
					const FPlacedTile* Placed = Territory.Contains(Neighbor) ? Territory.GetTile(Neighbor) : nullptr;
					if (Placed == nullptr || Reached.Contains(Neighbor))
					{
						continue;
					}
					const TOptional<FTileSpec> Spec = Lookup(Placed->TileId);
					if (!Spec.IsSet() || !Spec->IsLivestock())
					{
						continue;
					}
					Reached.Add(Neighbor);
					Frontier.Add(Neighbor);
					if (Animals.ContainsByPredicate([&Spec](FName Animal) { return Spec->Traits.Contains(Animal); }))
					{
						Points += Spec->BaseVictoryPoints;
					}
				}
			}
			return Points;
		}
	}

	int32 BuildVictoryPoints(const FTerritory& Territory, const FHex& Hex, const FTileSpec& Tile, FTileSpecLookup Lookup, const FScoringRules& Rules)
	{
		int32 Points = Tile.BaseVictoryPoints;
		for (const FAdjacencyBonus& Bonus : Tile.AdjacencyBonuses)
		{
			if (Bonus.Neighbor.IsType<FSameAnimalInPasture>())
			{
				Points += Bonus.VictoryPointsEach * PastureSameAnimalPoints(Territory, Hex, Tile, Lookup);
			}
		}
		for (const FHex& Neighbor : Hex.Neighbors())
		{
			if (!Territory.Contains(Neighbor))
			{
				continue;
			}
			for (const FAdjacencyBonus& Bonus : Tile.AdjacencyBonuses)
			{
				if (BonusMatches(Bonus, Territory, Neighbor))
				{
					Points += Bonus.VictoryPointsEach;
				}
			}
			// A placed neighbor gains a new neighbor in the Built tile, so its bonuses that count that tile score too.
			const FPlacedTile* Placed = Territory.GetTile(Neighbor);
			const TOptional<FTileSpec> PlacedSpec = Placed ? Lookup(Placed->TileId) : TOptional<FTileSpec>();
			if (PlacedSpec.IsSet())
			{
				for (const FAdjacencyBonus& Bonus : PlacedSpec->AdjacencyBonuses)
				{
					if (CountsTile(Bonus, Tile))
					{
						Points += Bonus.VictoryPointsEach;
					}
				}
			}
		}
		if (FHex::AreAdjacent(Hex, Territory.GetLeaderHex()))
		{
			Points += Rules.LeaderAdjacencyVictoryPoints;
		}
		return Points;
	}

	bool IsCityComplete(const FTerritory& Territory, const FHex& SettlementHex)
	{
		const FPlacedTile* Tile = Territory.GetTile(SettlementHex);
		// The Capital's City Ring fills almost by itself, since any Action Die may Build next to it: it is never a City Completion.
		if (Tile == nullptr || Tile->Category != ETileCategory::Settlement || Tile->bCapital)
		{
			return false;
		}
		for (const FHex& RingHex : Territory.CityRing(SettlementHex))
		{
			if (Territory.GetTile(RingHex) == nullptr)
			{
				return false;
			}
		}
		return true;
	}

	int32 CountCityCompletions(const FTerritory& Territory)
	{
		int32 Count = 0;
		for (const TPair<FHex, FPlacedTile>& Placed : Territory.GetTiles())
		{
			Count += IsCityComplete(Territory, Placed.Key) ? 1 : 0;
		}
		return Count;
	}

	TArray<FHex> FindCitiesCompletedBy(const FTerritory& Territory, const FHex& BuiltHex)
	{
		// The Built hex lies in the City Ring of each neighboring Settlement, so a ring complete now was completed by this Build.
		TArray<FHex> Completed;
		if (IsCityComplete(Territory, BuiltHex))
		{
			Completed.Add(BuiltHex);
		}
		for (const FHex& Neighbor : BuiltHex.Neighbors())
		{
			if (IsCityComplete(Territory, Neighbor))
			{
				Completed.Add(Neighbor);
			}
		}
		return Completed;
	}

	FPlayerStock CityCompletionTerrainBonus(const FTerritory& Territory, const FHex& SettlementHex)
	{
		FPlayerStock Bonus;
		if (Territory.CountCityRingTerrain(SettlementHex, ETerrain::Plains) >= CityCompletionTerrainHexes)
		{
			Bonus.Population += CityCompletionPlainsPopulation;
		}
		if (Territory.CountCityRingTerrain(SettlementHex, ETerrain::Hills) >= CityCompletionTerrainHexes)
		{
			Bonus.Resources.Materials += CityCompletionHillsMaterials;
		}
		return Bonus;
	}

	int32 CityCompletionVictoryPoints(EEra Era, const FScoringRules& Rules)
	{
		return PointsAt(Rules.CityCompletionVictoryPoints, static_cast<int32>(Era));
	}

	TArray<int32> RankVictoryPoints(TConstArrayView<int32> Values, TConstArrayView<int32> PointsByRank)
	{
		TArray<int32> Points;
		Points.Reserve(Values.Num());
		for (const int32 Value : Values)
		{
			// A value's place is the number of values above it, so tied values share the higher place.
			int32 Place = 0;
			for (const int32 Other : Values)
			{
				Place += Other > Value ? 1 : 0;
			}
			Points.Add(Value > 0 && PointsByRank.IsValidIndex(Place) ? PointsByRank[Place] : 0);
		}
		return Points;
	}

	namespace
	{
		/**
		 * A Territory total: each placed tile's own Field, plus its values for Stat per neighboring hex of a Terrain.
		 * A neighboring hex counts by its Terrain, with or without a tile on it.
		 */
		int32 SumOverTiles(const FTerritory& Territory, FTileSpecLookup Lookup, int32 FTileSpec::*Field, ETerritoryStat Stat,
			const FRuleModifiers& Modifiers)
		{
			int32 Sum = 0;
			for (const TPair<FHex, FPlacedTile>& Placed : Territory.GetTiles())
			{
				// A tile without a spec (the Capital) has no values, and Technologies add none for it either.
				const TOptional<FTileSpec> Spec = Lookup(Placed.Value.TileId);
				if (!Spec.IsSet())
				{
					continue;
				}
				Sum += Spec.GetValue().*Field;
				for (const FTileValueBonus& Bonus : Modifiers.TileValueBonuses)
				{
					if (Bonus.Stat == Stat && TechnologyCounts(Bonus.Counts, Territory, Placed.Key, Spec.GetValue()))
					{
						Sum += Bonus.AmountEach;
					}
				}
				for (const FNeighborTerrainValue& Value : Spec->NeighborTerrainValues)
				{
					if (Value.Stat != Stat)
					{
						continue;
					}
					for (const FHex& Neighbor : Placed.Key.Neighbors())
					{
						Sum += Territory.GetTerrain(Neighbor) == TOptional<ETerrain>(Value.Terrain) ? Value.AmountEach : 0;
					}
				}
			}
			return Sum;
		}
	}

	namespace
	{
		/** Whether a tile type has the Trait a condition names. */
		bool HasConditionTrait(const FTileSpec& Spec, const FTileTrait& Trait)
		{
			return Spec.Traits.Contains(Trait.Tag);
		}

		bool MatchesCondition(const FPlacedTile& Tile, const FTileCondition& Condition, FTileSpecLookup Lookup)
		{
			if (const ETileCategory* Category = Condition.TryGet<ETileCategory>())
			{
				return Tile.Category == *Category;
			}
			if (const FTileTypeRef* Type = Condition.TryGet<FTileTypeRef>())
			{
				return Tile.TileId == Type->TileId;
			}
			const TOptional<FTileSpec> Spec = Lookup(Tile.TileId);
			return Spec.IsSet() && HasConditionTrait(Spec.GetValue(), Condition.Get<FTileTrait>());
		}

		/** Whether a tile type, not yet placed, matches a condition. */
		bool SpecMatchesCondition(const FTileSpec& Spec, const FTileCondition& Condition)
		{
			if (const ETileCategory* Category = Condition.TryGet<ETileCategory>())
			{
				return Spec.Category == *Category;
			}
			if (const FTileTypeRef* Type = Condition.TryGet<FTileTypeRef>())
			{
				return Spec.TileId == Type->TileId;
			}
			return HasConditionTrait(Spec, Condition.Get<FTileTrait>());
		}

		/** The ids of the tile types placed on the Territory, each once: a Passive applies once per type. */
		TSet<FName> FindPlacedTypes(const FTerritory& Territory)
		{
			TSet<FName> PlacedTypes;
			for (const TPair<FHex, FPlacedTile>& Placed : Territory.GetTiles())
			{
				PlacedTypes.Add(Placed.Value.TileId);
			}
			return PlacedTypes;
		}

		/** The tile's end-game scoring Passive, if it has one. */
		const FEndGameScorePassive* FindEndGameScore(const FTileSpec& Tile)
		{
			return Tile.Passive.IsSet() ? Tile.Passive->Effect.TryGet<FEndGameScorePassive>() : nullptr;
		}

		/** The number of tiles on the Territory that Condition matches. */
		int32 CountMatchingTiles(const FTerritory& Territory, const FTileCondition& Condition, FTileSpecLookup Lookup)
		{
			int32 Count = 0;
			for (const TPair<FHex, FPlacedTile>& Placed : Territory.GetTiles())
			{
				Count += MatchesCondition(Placed.Value, Condition, Lookup) ? 1 : 0;
			}
			return Count;
		}

		/** The number of different Livestock animals (Traits below LivestockTrait) among the tiles on the Territory. */
		int32 CountLivestockKinds(const FTerritory& Territory, FTileSpecLookup Lookup)
		{
			const FString AnimalPrefix = LivestockTrait.ToString() + TEXT(".");
			TSet<FName> Animals;
			for (const TPair<FHex, FPlacedTile>& Placed : Territory.GetTiles())
			{
				const TOptional<FTileSpec> Spec = Lookup(Placed.Value.TileId);
				if (!Spec.IsSet())
				{
					continue;
				}
				for (const FName Trait : Spec->Traits)
				{
					if (Trait.ToString().StartsWith(AnimalPrefix))
					{
						Animals.Add(Trait);
					}
				}
			}
			return Animals.Num();
		}

		/** The number of things Counts counts for a Player with this Territory and these Sales. */
		int32 CountEndGame(const FEndGameCount& Counts, const FTerritory& Territory, FTileSpecLookup Lookup, const FSoldTally& Sold)
		{
			if (const FTileCondition* Condition = Counts.TryGet<FTileCondition>())
			{
				return CountMatchingTiles(Territory, *Condition, Lookup);
			}
			if (Counts.IsType<FLivestockKinds>())
			{
				return CountLivestockKinds(Territory, Lookup);
			}
			if (Counts.IsType<FCityCompletions>())
			{
				return CountCityCompletions(Territory);
			}
			return Counts.IsType<FSoldWareKinds>() ? Sold.WareKinds : Sold.Wares;
		}
	}

	int32 TerritoryCulture(const FTerritory& Territory, FTileSpecLookup Lookup, const FRuleModifiers& Modifiers)
	{
		return SumOverTiles(Territory, Lookup, &FTileSpec::Culture, ETerritoryStat::Culture, Modifiers);
	}

	int32 TerritoryScience(const FTerritory& Territory, FTileSpecLookup Lookup, const FRuleModifiers& Modifiers)
	{
		return SumOverTiles(Territory, Lookup, &FTileSpec::Science, ETerritoryStat::Science, Modifiers);
	}

	int32 TerritoryMilitary(const FTerritory& Territory, FTileSpecLookup Lookup, const FRuleModifiers& Modifiers)
	{
		return SumOverTiles(Territory, Lookup, &FTileSpec::Military, ETerritoryStat::Military, Modifiers);
	}

	TArray<int32> EraEndVictoryPoints(TConstArrayView<const FTerritory*> Territories, FTileSpecLookup Lookup, const FScoringRules& Rules,
		TConstArrayView<FRuleModifiers> Modifiers)
	{
		TArray<int32> Culture;
		for (int32 Index = 0; Index < Territories.Num(); ++Index)
		{
			Culture.Add(TerritoryCulture(*Territories[Index], Lookup, Modifiers.IsValidIndex(Index) ? Modifiers[Index] : FRuleModifiers()));
		}
		return RankVictoryPoints(Culture, Rules.CultureRankVictoryPoints);
	}

	int32 EndGameVictoryPoints(const FTerritory& Territory, int32 LeftoverGold, FTileSpecLookup Lookup, const FScoringRules& Rules, const FSoldTally& Sold)
	{
		int32 Points = 0;
		for (const FName TileId : FindPlacedTypes(Territory))
		{
			const TOptional<FTileSpec> Spec = Lookup(TileId);
			if (const FEndGameScorePassive* Score = Spec.IsSet() ? FindEndGameScore(Spec.GetValue()) : nullptr)
			{
				const int32 Count = Score->Counts.IsSet() ? CountEndGame(*Score->Counts, Territory, Lookup, Sold) : 1;
				Points += Score->VictoryPointsEach * Count;
			}
		}
		if (Rules.GoldPerVictoryPoint > 0)
		{
			Points += FMath::Max(LeftoverGold, 0) / Rules.GoldPerVictoryPoint;
		}
		return Points;
	}

	namespace
	{
		/** Calls Visit with the Passive of kind TPassive of each tile type placed on the Territory, once per type. */
		template <typename TPassive, typename FVisit>
		void ForEachPlacedPassive(const FTerritory& Territory, FTileSpecLookup Lookup, FVisit&& Visit)
		{
			for (const FName TileId : FindPlacedTypes(Territory))
			{
				const TOptional<FTileSpec> Spec = Lookup(TileId);
				if (const TPassive* Passive = Spec.IsSet() && Spec->Passive.IsSet() ? Spec->Passive->Effect.template TryGet<TPassive>() : nullptr)
				{
					Visit(*Passive);
				}
			}
		}

		/** The free steps of the die-adjust Passives for Action placed on the Territory, once per type, that Applies accepts. */
		int32 SumFreeDieSteps(const FTerritory& Territory, EBonusAction Action, FTileSpecLookup Lookup,
			TFunctionRef<bool(const FDieAdjustPassive&)> Applies)
		{
			int32 Steps = 0;
			ForEachPlacedPassive<FDieAdjustPassive>(Territory, Lookup, [&](const FDieAdjustPassive& Passive)
			{
				if (Passive.Action == Action && Applies(Passive))
				{
					Steps += Passive.Steps;
				}
			});
			return Steps;
		}
	}

	FPlayerStock ActionBonus(const FTerritory& Territory, EBonusAction Action, const FTileSpec* Taken, FTileSpecLookup Lookup)
	{
		FPlayerStock Bonus;
		ForEachPlacedPassive<FActionBonusPassive>(Territory, Lookup, [&](const FActionBonusPassive& Passive)
		{
			if (Passive.Action != Action || (Passive.Taken.IsSet() && (Taken == nullptr || !SpecMatchesCondition(*Taken, *Passive.Taken))))
			{
				return;
			}
			Bonus.Resources += Passive.Resources;
			Bonus.Population += Passive.Population;
			Bonus.VictoryPoints += Passive.VictoryPoints;
		});
		return Bonus;
	}

	int32 FreeDieSteps(const FTerritory& Territory, EBonusAction Action, const FTileSpec* Target, FTileSpecLookup Lookup)
	{
		return SumFreeDieSteps(Territory, Action, Lookup, [Target](const FDieAdjustPassive& Passive)
		{
			return Passive.Targets.IsEmpty() || (Target != nullptr && Passive.Targets.ContainsByPredicate(
				[Target](const FTileCondition& Condition) { return SpecMatchesCondition(*Target, Condition); }));
		});
	}

	int32 MostFreeDieSteps(const FTerritory& Territory, EBonusAction Action, FTileSpecLookup Lookup)
	{
		return SumFreeDieSteps(Territory, Action, Lookup, [](const FDieAdjustPassive&) { return true; });
	}

	FPlayerStock EraEndIncome(const FTerritory& Territory, FTileSpecLookup Lookup)
	{
		FPlayerStock Income;
		ForEachPlacedPassive<FEraEndIncomePassive>(Territory, Lookup, [&](const FEraEndIncomePassive& Passive)
		{
			const int32 Count = CountMatchingTiles(Territory, Passive.Counts, Lookup);
			for (int32 Tile = 0; Tile < Count; ++Tile)
			{
				Income.Resources += Passive.Resources;
				Income.Population += Passive.Population;
			}
		});
		return Income;
	}

	TArray<int32> FindWinners(TConstArrayView<FFinalStanding> Standings)
	{
		const auto Key = [](const FFinalStanding& Standing) { return MakeTuple(Standing.VictoryPoints, Standing.CityCompletions, Standing.Gold); };
		TArray<int32> Winners;
		for (int32 Index = 0; Index < Standings.Num(); ++Index)
		{
			if (Winners.IsEmpty() || Key(Standings[Winners[0]]) < Key(Standings[Index]))
			{
				Winners = { Index };
			}
			else if (Key(Standings[Winners[0]]) == Key(Standings[Index]))
			{
				Winners.Add(Index);
			}
		}
		return Winners;
	}

	int32 FEraPioneers::RecordCityCompletion(EEra Era, int32 PlayerId, const FScoringRules& Rules)
	{
		TArray<int32>& Pioneers = PioneersByEra.FindOrAdd(Era);
		if (Pioneers.Contains(PlayerId))
		{
			return 0;
		}
		return PointsAt(Rules.EraPioneerVictoryPoints, Pioneers.Add(PlayerId));
	}
}
