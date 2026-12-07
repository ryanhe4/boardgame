#include "Rules/DoETechnologies.h"

#include "Algo/Find.h"

namespace DoE::Rules
{
	namespace
	{
		const FTechnologySpec* FindTechnology(TConstArrayView<FTechnologySpec> Technologies, FName TechnologyId)
		{
			return Algo::FindBy(Technologies, TechnologyId, &FTechnologySpec::TechnologyId);
		}
	}

	int32 CountScienceThresholdsReached(int32 Before, int32 After)
	{
		int32 Count = 0;
		for (const int32 Threshold : ScienceThresholds)
		{
			if (Threshold > Before && Threshold <= After)
			{
				++Count;
			}
		}
		return Count;
	}

	TOptional<int32> ScienceToNextThreshold(int32 Science)
	{
		for (const int32 Threshold : ScienceThresholds)
		{
			if (Threshold > Science)
			{
				return Threshold - Science;
			}
		}
		return {};
	}

	EActionRejection CheckTechnologyChoice(FName TechnologyId, TConstArrayView<FTechnologySpec> Technologies, TConstArrayView<FName> Learned,
		EEra Era)
	{
		const FTechnologySpec* Technology = TechnologyId.IsNone() ? nullptr : FindTechnology(Technologies, TechnologyId);
		if (Technology == nullptr)
		{
			return EActionRejection::UnknownTechnology;
		}
		if (Learned.Contains(TechnologyId))
		{
			return EActionRejection::TechnologyAlreadyLearned;
		}
		if (Technology->Era > Era)
		{
			return EActionRejection::TechnologyOfLaterEra;
		}
		if (!Technology->Prerequisite.IsNone() && !Learned.Contains(Technology->Prerequisite))
		{
			return EActionRejection::TechnologyPrerequisiteNotLearned;
		}
		return EActionRejection::None;
	}

	TArray<FName> FindChoosableTechnologies(TConstArrayView<FTechnologySpec> Technologies, TConstArrayView<FName> Learned, EEra Era)
	{
		TArray<FName> Choosable;
		for (const FTechnologySpec& Technology : Technologies)
		{
			if (CheckTechnologyChoice(Technology.TechnologyId, Technologies, Learned, Era) == EActionRejection::None)
			{
				Choosable.Add(Technology.TechnologyId);
			}
		}
		return Choosable;
	}

	FString FindTechnologiesProblem(TConstArrayView<FTechnologySpec> Technologies)
	{
		TSet<FName> Ids;
		for (const FTechnologySpec& Technology : Technologies)
		{
			if (Technology.TechnologyId.IsNone())
			{
				return TEXT("a Technology has no id");
			}
			bool bAlreadyThere = false;
			Ids.Add(Technology.TechnologyId, &bAlreadyThere);
			if (bAlreadyThere)
			{
				return FString::Printf(TEXT("two Technologies are named %s"), *Technology.TechnologyId.ToString());
			}
		}
		for (const FTechnologySpec& Technology : Technologies)
		{
			if (Technology.Prerequisite.IsNone())
			{
				continue;
			}
			const FTechnologySpec* Prerequisite = FindTechnology(Technologies, Technology.Prerequisite);
			if (Prerequisite == nullptr)
			{
				return FString::Printf(TEXT("the prerequisite %s of %s is not one of the game's Technologies"), *Technology.Prerequisite.ToString(),
					*Technology.TechnologyId.ToString());
			}
			if (Prerequisite->Era > Technology.Era)
			{
				return FString::Printf(TEXT("the prerequisite %s of %s belongs to a later Era"), *Technology.Prerequisite.ToString(),
					*Technology.TechnologyId.ToString());
			}
			// With every prerequisite there, a chain longer than the number of Technologies must go round in a circle.
			const FTechnologySpec* Step = Prerequisite;
			for (int32 Steps = 0; Step != nullptr; ++Steps)
			{
				if (Step == &Technology || Steps > Technologies.Num())
				{
					return FString::Printf(TEXT("the prerequisites of %s go round in a circle"), *Technology.TechnologyId.ToString());
				}
				Step = Step->Prerequisite.IsNone() ? nullptr : FindTechnology(Technologies, Step->Prerequisite);
			}
		}
		return FString();
	}

	bool TechnologyCounts(const FTechnologyTileCondition& Counts, const FTerritory& Territory, const FHex& Hex, const FTileSpec& Spec)
	{
		if (const ETerrain* Terrain = Counts.TryGet<ETerrain>())
		{
			return Territory.GetTerrain(Hex) == TOptional<ETerrain>(*Terrain);
		}
		if (const ETileCategory* Category = Counts.TryGet<ETileCategory>())
		{
			const FPlacedTile* Tile = Territory.GetTile(Hex);
			return Tile != nullptr && Tile->Category == *Category;
		}
		return Spec.Traits.Contains(Counts.Get<FTileTrait>().Tag);
	}

	void AddTechnologyEffect(FRuleModifiers& Modifiers, const FTechnologyEffect& Effect)
	{
		if (const FTileProductionBonus* Production = Effect.TryGet<FTileProductionBonus>())
		{
			Modifiers.TileProductionBonuses.Add(*Production);
		}
		else if (const FTileValueBonus* Value = Effect.TryGet<FTileValueBonus>())
		{
			Modifiers.TileValueBonuses.Add(*Value);
		}
		else if (const FChopMaterialsBonus* Chop = Effect.TryGet<FChopMaterialsBonus>())
		{
			Modifiers.ChopExtraMaterials += Chop->ExtraMaterials;
		}
		else if (const FShipStorehouseSectorsBonus* Storehouse = Effect.TryGet<FShipStorehouseSectorsBonus>())
		{
			Modifiers.ExtraStorehouseSectors += Storehouse->ExtraSectors;
		}
	}

	void AddTechnologyRuleModifiers(FRuleModifiers& Modifiers, TConstArrayView<FTechnologySpec> Technologies, TConstArrayView<FName> Learned)
	{
		for (const FName TechnologyId : Learned)
		{
			if (const FTechnologySpec* Technology = FindTechnology(Technologies, TechnologyId))
			{
				AddTechnologyEffect(Modifiers, Technology->Effect);
			}
		}
	}
}
