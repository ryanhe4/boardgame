#pragma once

#include "CoreMinimal.h"
#include "Misc/TVariant.h"
#include "Rules/DoEActions.h"
#include "Rules/DoEEraSpec.h"
#include "Rules/DoERuleModifiers.h"

/**
 * Technologies (ADR-0009): each time the Science on a Player's Territory reaches the next of a fixed list of
 * thresholds, the Player learns one Technology of their choice among those of the current or an earlier Era whose
 * prerequisite they have learned. These rules count the thresholds, judge a choice and say what learned Technologies do.
 */
namespace DoE::Rules
{
	// Balance numbers the rules leave open (#154). Change them here.
	/**
	 * The Science totals at which a Player learns a Technology, in rising order: the same for every Player and never
	 * reset between Eras. A Territory past the last one learns no more.
	 */
	inline constexpr int32 ScienceThresholds[] = { 3, 6, 10, 15, 21, 28, 36, 45 };

	/** How many Science thresholds a Territory whose Science went from Before to After reached: those above Before and at most After. */
	DYNASTYOFERAS_API int32 CountScienceThresholdsReached(int32 Before, int32 After);

	/** The Science a Territory with Science still needs to reach the next threshold; unset once it has reached the last. */
	DYNASTYOFERAS_API TOptional<int32> ScienceToNextThreshold(int32 Science);

	/*
	 * A Technology effect's rules struct is named after its content kind (EDoETechnologyEffectKind) with "Bonus":
	 * TileProduction -> FTileProductionBonus, TileValue -> FTileValueBonus, ChopMaterials -> FChopMaterialsBonus,
	 * ShipStorehouseSectors -> FShipStorehouseSectorsBonus.
	 */

	/** A Technology's effect: every Chop gains ExtraMaterials more Materials. */
	struct FChopMaterialsBonus
	{
		int32 ExtraMaterials = 0;
	};

	/** A Technology's effect: a Ship's Build Effect also takes the ExtraSectors Storehouse Sectors after the chosen one (ShipStorehouseSectors). */
	struct FShipStorehouseSectorsBonus
	{
		int32 ExtraSectors = 0;
	};

	/**
	 * What a learned Technology does. The kinds are a closed list (ADR-0009), like tile and Great Person Passives: extra
	 * Production or extra Culture, Science or Military per matching tile, more Materials per Chop, and more Storehouse
	 * Sectors per Ship. None of them is a Build prerequisite: a Technology never stops a Build.
	 */
	using FTechnologyEffect = TVariant<FTileProductionBonus, FTileValueBonus, FChopMaterialsBonus, FShipStorehouseSectorsBonus>;

	/** The rules-relevant definition of a Technology, converted from its content DataAsset (ADR-0002). */
	struct FTechnologySpec
	{
		/** Identifies the Technology's content definition. */
		FName TechnologyId;
		/** The Era from which on it can be learned. */
		EEra Era = EEra::Ancient;
		/** The one Technology to learn before it; None when it has none. */
		FName Prerequisite;
		FTechnologyEffect Effect;
	};

	/**
	 * Judges learning TechnologyId, among the game's Technologies, for a Player who has learned Learned, in Era: an id
	 * that is not one of them is UnknownTechnology, one already learned TechnologyAlreadyLearned, one of a later Era
	 * TechnologyOfLaterEra, and one whose prerequisite is not learned TechnologyPrerequisiteNotLearned, in that order.
	 * Whether the Player has a choice left is not judged here.
	 */
	DYNASTYOFERAS_API EActionRejection CheckTechnologyChoice(FName TechnologyId, TConstArrayView<FTechnologySpec> Technologies,
		TConstArrayView<FName> Learned, EEra Era);

	/** The ids of the Technologies, in the game's order, that a Player who has learned Learned can learn in Era (CheckTechnologyChoice). */
	DYNASTYOFERAS_API TArray<FName> FindChoosableTechnologies(TConstArrayView<FTechnologySpec> Technologies, TConstArrayView<FName> Learned,
		EEra Era);

	/**
	 * What is wrong with a game's Technologies, for the content check and the game's start; empty when nothing is: two
	 * with the same id, a prerequisite that is not one of them, a prerequisite of a later Era, or prerequisites that go
	 * round in a circle.
	 */
	DYNASTYOFERAS_API FString FindTechnologiesProblem(TConstArrayView<FTechnologySpec> Technologies);

	/**
	 * Whether the tile placed on Hex of the Territory, whose rules are Spec, is one a Technology's per-tile effect Counts.
	 * Only placed tiles with a spec count: the Capital never does.
	 */
	DYNASTYOFERAS_API bool TechnologyCounts(const FTechnologyTileCondition& Counts, const FTerritory& Territory, const FHex& Hex, const FTileSpec& Spec);

	/** Adds what one learned Technology's Effect changes in the rules to Modifiers. */
	DYNASTYOFERAS_API void AddTechnologyEffect(FRuleModifiers& Modifiers, const FTechnologyEffect& Effect);

	/** Adds what the learned Technologies among Technologies change in the rules to Modifiers. Ids not among them change nothing. */
	DYNASTYOFERAS_API void AddTechnologyRuleModifiers(FRuleModifiers& Modifiers, TConstArrayView<FTechnologySpec> Technologies,
		TConstArrayView<FName> Learned);
}
