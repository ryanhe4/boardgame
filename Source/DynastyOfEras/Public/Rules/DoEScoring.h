#pragma once

#include "CoreMinimal.h"
#include "Rules/DoEActions.h"
#include "Rules/DoEEraSpec.h"
#include "Rules/DoETerritory.h"
#include "Rules/DoETileSpec.h"

namespace DoE::Rules
{
	/**
	 * The scoring numbers (#8). They are content, not rules: the game reads them from a ScoringDefinition
	 * DataAsset (ADR-0002), and tests inject their own. A list indexed by Era or by place scores 0 past its end.
	 */
	struct FScoringRules
	{
		/** Victory Points for a City Completion, by the Era it happens in (index EEra). */
		TArray<int32> CityCompletionVictoryPoints;
		/** Victory Points for the first, second, ... Player to make a City Completion in an Era. */
		TArray<int32> EraPioneerVictoryPoints;
		/** Victory Points at the end of each Era for the highest, second highest, ... Culture on a Territory. Science scores nothing (ADR-0009). */
		TArray<int32> CultureRankVictoryPoints;
		/** Victory Points for Building next to the hex the Leader stands on. */
		int32 LeaderAdjacencyVictoryPoints = 0;
		/** Leftover Gold worth one Victory Point at the end of the game; 0 for none. Leftover goods are worth nothing. */
		int32 GoldPerVictoryPoint = 0;
	};

	/**
	 * The Victory Points a Build of Tile on Hex scores at once: its base Victory Points; its Adjacency Bonuses for the
	 * neighbors on the Territory; the Adjacency Bonuses of each placed neighbor (found with Lookup) that count the Built
	 * tile's category or type, since the Build gives them a new neighbor (not those that count Terrain, which the Build
	 * does not change); and the Leader bonus when Hex is next to the Leader. Call it before the Leader moves onto Hex;
	 * whether the tile is already placed does not matter.
	 */
	DYNASTYOFERAS_API int32 BuildVictoryPoints(const FTerritory& Territory, const FHex& Hex, const FTileSpec& Tile, FTileSpecLookup Lookup,
		const FScoringRules& Rules);

	/**
	 * Whether the Settlement on a hex has every hex of its City Ring (those on the Territory) holding a tile. False if
	 * the hex holds no Settlement, and always false for the Capital, which is never a City Completion.
	 */
	DYNASTYOFERAS_API bool IsCityComplete(const FTerritory& Territory, const FHex& SettlementHex);

	/** The number of City Completions on the Territory: Settlements other than the Capital with a complete City Ring. */
	DYNASTYOFERAS_API int32 CountCityCompletions(const FTerritory& Territory);

	/**
	 * The Settlements whose City Completion a Build on BuiltHex just caused, once the tile is placed: each
	 * neighboring Settlement whose City Ring is now complete, and the Built tile itself if it is a Settlement
	 * Built into a complete ring.
	 */
	DYNASTYOFERAS_API TArray<FHex> FindCitiesCompletedBy(const FTerritory& Territory, const FHex& BuiltHex);

	/** A City Completion whose City Ring has at least this many hexes of a Terrain earns that Terrain's bonus (#166). */
	inline constexpr int32 CityCompletionTerrainHexes = 3;
	/** The Population a City Completion earns for Plains in its City Ring. */
	inline constexpr int32 CityCompletionPlainsPopulation = 1;
	/** The Materials a City Completion earns for Hills in its City Ring. */
	inline constexpr int32 CityCompletionHillsMaterials = 1;

	/**
	 * What the City Completion of the Settlement on a hex earns for the Terrain of its City Ring: Population for
	 * CityCompletionTerrainHexes or more Plains, Materials for as many Hills, both when both hold. Call it only for a
	 * City Completion; the Capital never has one.
	 */
	DYNASTYOFERAS_API FPlayerStock CityCompletionTerrainBonus(const FTerritory& Territory, const FHex& SettlementHex);

	/** The Victory Points one City Completion in Era scores. */
	DYNASTYOFERAS_API int32 CityCompletionVictoryPoints(EEra Era, const FScoringRules& Rules);

	/**
	 * The Victory Points each value's place scores, indexed like Values: the highest value takes PointsByRank[0], the
	 * next PointsByRank[1], and so on. Tied values share the higher place and the places they fill are skipped
	 * (5, 5, 2 places first, first, third). A value of 0 or less scores nothing.
	 */
	DYNASTYOFERAS_API TArray<int32> RankVictoryPoints(TConstArrayView<int32> Values, TConstArrayView<int32> PointsByRank);

	/*
	 * The three Territory totals below count each placed tile's own value and its value for each neighboring hex of a
	 * Terrain (FNeighborTerrainValue), such as an Observatory's Science per neighboring Mountain.
	 */

	/*
	 * Modifiers adds what the Player's learned Technologies give per matching tile (FRuleModifiers::TileValueBonuses);
	 * the default normal rules add nothing.
	 */

	/** The Culture of every tile placed on the Territory, added up. */
	DYNASTYOFERAS_API int32 TerritoryCulture(const FTerritory& Territory, FTileSpecLookup Lookup, const FRuleModifiers& Modifiers = FRuleModifiers());
	/** The Science of every tile placed on the Territory, added up. */
	DYNASTYOFERAS_API int32 TerritoryScience(const FTerritory& Territory, FTileSpecLookup Lookup, const FRuleModifiers& Modifiers = FRuleModifiers());
	/** The Military of every tile placed on the Territory, added up: what protects its Player against Barbarians. */
	DYNASTYOFERAS_API int32 TerritoryMilitary(const FTerritory& Territory, FTileSpecLookup Lookup, const FRuleModifiers& Modifiers = FRuleModifiers());

	/**
	 * The Victory Points each Player scores at the end of an Era, indexed like Territories: their Culture place. Science
	 * scores nothing (ADR-0009). Modifiers, indexed like Territories when given, are each Player's (for Technologies' Culture).
	 */
	DYNASTYOFERAS_API TArray<int32> EraEndVictoryPoints(TConstArrayView<const FTerritory*> Territories, FTileSpecLookup Lookup, const FScoringRules& Rules,
		TConstArrayView<FRuleModifiers> Modifiers = {});

	/** What a Player has Sold this game, which end-game scoring Passives can count. */
	struct FSoldTally
	{
		/** How many different Ware kinds they Sold. */
		int32 WareKinds = 0;
		/** How many Wares they Sold, of every kind. */
		int32 Wares = 0;
	};

	/**
	 * The Victory Points a Player scores at the end of the game: the end-game scoring Passives of the tiles on their
	 * Territory (such as a Wonder's bonus), those that count Sales counting Sold, plus one per GoldPerVictoryPoint leftover
	 * Gold, rounded down. Leftover Food, Materials and Luxuries score nothing. Leftover Gold is counted, not spent: it
	 * still breaks ties.
	 */
	DYNASTYOFERAS_API int32 EndGameVictoryPoints(const FTerritory& Territory, int32 LeftoverGold, FTileSpecLookup Lookup, const FScoringRules& Rules,
		const FSoldTally& Sold = FSoldTally());

	/**
	 * What the action bonus Passives of the tiles on a Player's Territory add when they take Action: the sum of each
	 * placed tile type's bonus for Action, once per type however many of its tiles are placed. Taken is the tile an
	 * Acquire takes or a Build places, which a bonus with a condition must match; null for other actions. For a Build,
	 * pass the Territory as it was before the tile was placed: a tile's bonus applies from the next action on.
	 */
	DYNASTYOFERAS_API FPlayerStock ActionBonus(const FTerritory& Territory, EBonusAction Action, const FTileSpec* Taken, FTileSpecLookup Lookup);

	/**
	 * How many steps of the Action Die the die-adjust Passives on a Player's Territory make free for Action: the sum of
	 * each placed tile type's steps for Action, once per type. Target is the tile an Acquire takes or a Build places,
	 * which a Passive with targets must match; null for Trade. For a Build, the Territory is as it was before the tile is
	 * placed, so a tile's own Passive applies from the next action on.
	 */
	DYNASTYOFERAS_API int32 FreeDieSteps(const FTerritory& Territory, EBonusAction Action, const FTileSpec* Target, FTileSpecLookup Lookup);

	/** The most steps FreeDieSteps can make free for Action with any target: what a choice still without its tile may count on. */
	DYNASTYOFERAS_API int32 MostFreeDieSteps(const FTerritory& Territory, EBonusAction Action, FTileSpecLookup Lookup);

	/**
	 * What the Era-end income Passives of the tiles on a Player's Territory pay when an Era ends, on top of
	 * TerritoryProduction: each placed tile type's income for every tile its condition counts, once per type.
	 */
	DYNASTYOFERAS_API FPlayerStock EraEndIncome(const FTerritory& Territory, FTileSpecLookup Lookup);

	/** What decides the winner once all scoring is done. */
	struct FFinalStanding
	{
		int32 VictoryPoints = 0;
		int32 CityCompletions = 0;
		int32 Gold = 0;
	};

	/**
	 * Each Player's final place, indexed like Standings and counted from 1: by Victory Points, ties broken by more City
	 * Completions, then by more Gold. Players still tied share the higher place and the places they fill are skipped, so
	 * every Player in place 1 wins.
	 */
	DYNASTYOFERAS_API TArray<int32> FinalPlaces(TConstArrayView<FFinalStanding> Standings);

	/** Which Players have become Era Pioneers in each Era so far, in the order of their first City Completion there. */
	class DYNASTYOFERAS_API FEraPioneers
	{
	public:
		/**
		 * Records a City Completion by the Player with this PlayerId in Era and returns their Era Pioneer bonus: the
		 * bonus for their place if this is their first City Completion of the Era, otherwise 0.
		 */
		int32 RecordCityCompletion(EEra Era, int32 PlayerId, const FScoringRules& Rules);

	private:
		TMap<EEra, TArray<int32>> PioneersByEra;
	};
}
