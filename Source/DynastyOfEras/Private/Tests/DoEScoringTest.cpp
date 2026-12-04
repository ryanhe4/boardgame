#include "Misc/AutomationTest.h"
#include "Rules/DoEScoring.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace DoE::Rules;

namespace
{
	/** A radius-3 Territory of Plains, except a River at (2, -1), with only the Capital on it. */
	FTerritory MakeRiverTerritory()
	{
		FTerritoryMap Map;
		for (int32 Q = -3; Q <= 3; ++Q)
		{
			for (int32 R = -3; R <= 3; ++R)
			{
				if (FMath::Abs(Q + R) <= 3)
				{
					Map.Terrain.Add(FHex(Q, R), ETerrain::Plains);
				}
			}
		}
		Map.Terrain[FHex(2, -1)] = ETerrain::River;
		return FTerritory::CreateInitial(Map).GetValue();
	}

	FTileSpec MakeScoredTile(FName TileId, ETileCategory Category = ETileCategory::Development)
	{
		FTileSpec Spec;
		Spec.TileId = TileId;
		Spec.Category = Category;
		Spec.AllowedTerrain = { ETerrain::Plains };
		return Spec;
	}

	/** Tile rules by tile id, standing in for the tile definitions; usable as an FTileSpecLookup. */
	struct FTileSpecs
	{
		TMap<FName, FTileSpec> Specs;

		FTileSpec& Add(const FTileSpec& Spec) { return Specs.Add(Spec.TileId, Spec); }

		TOptional<FTileSpec> operator()(FName TileId) const
		{
			const FTileSpec* Found = Specs.Find(TileId);
			return Found ? *Found : TOptional<FTileSpec>();
		}
	};

	FAdjacencyBonus TerrainBonus(ETerrain Terrain, int32 Each)
	{
		return FAdjacencyBonus{ TVariant<ETerrain, ETileCategory, FTileTypeRef>(TInPlaceType<ETerrain>(), Terrain), Each };
	}

	FAdjacencyBonus CategoryBonus(ETileCategory Category, int32 Each)
	{
		return FAdjacencyBonus{ TVariant<ETerrain, ETileCategory, FTileTypeRef>(TInPlaceType<ETileCategory>(), Category), Each };
	}

	FAdjacencyBonus TileTypeBonus(FName TileId, int32 Each)
	{
		return FAdjacencyBonus{ TVariant<ETerrain, ETileCategory, FTileTypeRef>(TInPlaceType<FTileTypeRef>(), FTileTypeRef{ TileId }), Each };
	}

	/** Example numbers, not the shipped balance: the tests inject them the way a ScoringDefinition would. */
	FScoringRules MakeRules()
	{
		FScoringRules Rules;
		Rules.CityCompletionVictoryPoints = { 10, 8, 6, 4, 2 };
		Rules.EraPioneerVictoryPoints = { 5, 2 };
		Rules.CultureRankVictoryPoints = { 3, 2, 1 };
		Rules.LeaderAdjacencyVictoryPoints = 1;
		Rules.ResourcesPerVictoryPoint = 3;
		return Rules;
	}

	/** Fills every hex of the Capital's City Ring except Skip with a Farm. */
	void FillCapitalRingExcept(FTerritory& Territory, const FHex& Skip)
	{
		for (const FHex& Hex : FTerritory::Center().Neighbors())
		{
			if (!(Hex == Skip))
			{
				Territory.PlaceTile(Hex, FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
			}
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEScoringBuildPointsTest, "DynastyOfEras.Rules.Scoring.Build.BaseAdjacencyAndLeader",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEScoringBuildPointsTest::RunTest(const FString& Parameters)
{
	const FScoringRules Rules = MakeRules();
	// The placed Farms have no rules of their own here, so only the Built tile's bonuses count.
	const FTileSpecs NoSpecs;
	FTerritory Territory = MakeRiverTerritory();
	// Farms at (3, -1) and (2, -2); (2, -1) is River. The Leader starts on the Capital at (0, 0), two hexes away.
	Territory.PlaceTile(FHex(3, -1), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
	Territory.PlaceTile(FHex(2, -2), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
	TestEqual(TEXT("The Leader starts on the Capital"), Territory.GetLeaderHex(), FTerritory::Center());

	FTileSpec Mill = MakeScoredTile(TEXT("Mill"));
	Mill.BaseVictoryPoints = 2;
	TestEqual(TEXT("A tile with no bonuses scores its base Victory Points"),
		BuildVictoryPoints(Territory, FHex(3, -2), Mill, NoSpecs, Rules), 2);

	Mill.AdjacencyBonuses.Add(TerrainBonus(ETerrain::River, 2));
	Mill.AdjacencyBonuses.Add(TileTypeBonus(TEXT("Farm"), 1));
	// (3, -2) touches the River at (2, -1) and both Farms.
	TestEqual(TEXT("Each matching neighbor adds its Adjacency Bonus"),
		BuildVictoryPoints(Territory, FHex(3, -2), Mill, NoSpecs, Rules), 2 + 2 + 1 * 2);

	FTileSpec Shrine = MakeScoredTile(TEXT("Shrine"), ETileCategory::Building);
	Shrine.AdjacencyBonuses.Add(CategoryBonus(ETileCategory::Settlement, 3));
	// (1, 0) touches the Capital, a Settlement, which is also where the Leader stands.
	TestEqual(TEXT("A Build next to the Leader scores the Leader bonus too"),
		BuildVictoryPoints(Territory, FHex(1, 0), Shrine, NoSpecs, Rules), 3 + 1);

	TestTrue(TEXT("The Leader moves onto a placed tile"), Territory.MoveLeader(FHex(3, -1)));
	TestEqual(TEXT("The Leader stands on the last Built hex"), Territory.GetLeaderHex(), FHex(3, -1));
	TestEqual(TEXT("A Build away from the moved Leader scores no Leader bonus"),
		BuildVictoryPoints(Territory, FHex(1, 0), Shrine, NoSpecs, Rules), 3);
	TestFalse(TEXT("The Leader cannot move onto an empty hex"), Territory.MoveLeader(FHex(-2, 0)));
	TestEqual(TEXT("A refused move leaves the Leader where it was"), Territory.GetLeaderHex(), FHex(3, -1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEScoringPlacedNeighborBonusTest, "DynastyOfEras.Rules.Scoring.Build.PlacedNeighborsBonusesAddUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEScoringPlacedNeighborBonusTest::RunTest(const FString& Parameters)
{
	FScoringRules Rules = MakeRules();
	Rules.LeaderAdjacencyVictoryPoints = 0;
	FTileSpecs Lookup;
	Lookup.Add(MakeScoredTile(TEXT("Library"), ETileCategory::Building)).AdjacencyBonuses = { CategoryBonus(ETileCategory::Building, 2) };
	Lookup.Add(MakeScoredTile(TEXT("Mill"))).AdjacencyBonuses = { TerrainBonus(ETerrain::Plains, 5), TileTypeBonus(TEXT("Temple"), 3) };
	Lookup.Add(MakeScoredTile(TEXT("Farm")));
	FTileSpec Temple = MakeScoredTile(TEXT("Temple"), ETileCategory::Building);
	Temple.BaseVictoryPoints = 1;

	FTerritory Territory = MakeRiverTerritory();
	// Around (1, -1): a Library at (1, 0), a Mill at (0, -1) and a Farm at (1, -2).
	Territory.PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Library"), ETileCategory::Building, 3));
	Territory.PlaceTile(FHex(0, -1), FPlacedTile(TEXT("Mill"), ETileCategory::Development, 3));
	Territory.PlaceTile(FHex(1, -2), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));

	// Temple 1, the Library's Building bonus 2, the Mill's Temple bonus 3. The Mill's Plains bonus is about the land,
	// which the Build does not change, so it does not count again; the Farm has no bonus.
	TestEqual(TEXT("Placed neighbors' Adjacency Bonuses for the Built tile add to its Victory Points"),
		BuildVictoryPoints(Territory, FHex(1, -1), Temple, Lookup, Rules), 1 + 2 + 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEScoringCityCompletionTest, "DynastyOfEras.Rules.Scoring.CityCompletion.WhenLastRingHexFills",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEScoringCityCompletionTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = MakeRiverTerritory();
	// A Settlement at (3, -3), a corner, three hexes from the Capital: its City Ring has only three hexes on the Territory.
	Territory.PlaceTile(FHex(3, -3), FPlacedTile(TEXT("Outpost"), ETileCategory::Settlement, 2));
	Territory.PlaceTile(FHex(2, -3), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 2));
	Territory.PlaceTile(FHex(3, -2), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 2));
	TestFalse(TEXT("A City Ring with an empty hex is not complete"), IsCityComplete(Territory, FHex(3, -3)));
	TestEqual(TEXT("A Build that fills no City Ring completes nothing"), FindCitiesCompletedBy(Territory, FHex(3, -2)), TArray<FHex>());
	TestEqual(TEXT("No City Completion yet"), CountCityCompletions(Territory), 0);

	Territory.PlaceTile(FHex(2, -2), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 2));
	TestEqual(TEXT("A ring cut short by the Territory edge completes when its on-Territory hexes fill"),
		FindCitiesCompletedBy(Territory, FHex(2, -2)), TArray<FHex>{ FHex(3, -3) });
	TestTrue(TEXT("The Settlement is now complete"), IsCityComplete(Territory, FHex(3, -3)));
	TestEqual(TEXT("One City Completion counts"), CountCityCompletions(Territory), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEScoringCapitalNeverCompletesTest, "DynastyOfEras.Rules.Scoring.CityCompletion.CapitalNeverCompletes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEScoringCapitalNeverCompletesTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = MakeRiverTerritory();
	FillCapitalRingExcept(Territory, FHex(1, 0));
	Territory.PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
	TestEqual(TEXT("Filling the Capital's City Ring completes nothing"), FindCitiesCompletedBy(Territory, FHex(1, 0)), TArray<FHex>());
	TestFalse(TEXT("The Capital is never a City Completion"), IsCityComplete(Territory, FTerritory::Center()));
	TestEqual(TEXT("A full Capital Ring does not count toward City Completions"), CountCityCompletions(Territory), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEScoringSettlementIntoFullRingTest, "DynastyOfEras.Rules.Scoring.CityCompletion.SettlementBuiltIntoFullRing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEScoringSettlementIntoFullRingTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = MakeRiverTerritory();
	// Fill the ring of (-3, 3) first, then Build the Settlement into it.
	for (const FHex& Hex : FHex(-3, 3).Neighbors())
	{
		Territory.PlaceTile(Hex, FPlacedTile(TEXT("Farm"), ETileCategory::Development, 4));
	}
	Territory.PlaceTile(FHex(-3, 3), FPlacedTile(TEXT("Outpost"), ETileCategory::Settlement, 4));
	TestEqual(TEXT("A Settlement Built into a full City Ring is a City Completion of its own"), FindCitiesCompletedBy(Territory, FHex(-3, 3)),
		TArray<FHex>{ FHex(-3, 3) });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEScoringCompletionPointsTest, "DynastyOfEras.Rules.Scoring.CityCompletion.EarlierErasScoreMore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEScoringCompletionPointsTest::RunTest(const FString& Parameters)
{
	const FScoringRules Rules = MakeRules();
	TestEqual(TEXT("Ancient"), CityCompletionVictoryPoints(EEra::Ancient, Rules), 10);
	TestEqual(TEXT("Medieval"), CityCompletionVictoryPoints(EEra::Medieval, Rules), 6);
	TestEqual(TEXT("Industrial"), CityCompletionVictoryPoints(EEra::Industrial, Rules), 2);

	FScoringRules OneEraOnly;
	OneEraOnly.CityCompletionVictoryPoints = { 7 };
	TestEqual(TEXT("An Era past the end of the data scores nothing"), CityCompletionVictoryPoints(EEra::Classical, OneEraOnly), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEScoringEraPioneerTest, "DynastyOfEras.Rules.Scoring.EraPioneer.FirstAndSecondPerEra",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEScoringEraPioneerTest::RunTest(const FString& Parameters)
{
	const FScoringRules Rules = MakeRules();
	FEraPioneers Pioneers;

	TestEqual(TEXT("The first Player with a City Completion in the Era scores the first bonus"),
		Pioneers.RecordCityCompletion(EEra::Ancient, 2, Rules), 5);
	TestEqual(TEXT("The same Player's next City Completion in the Era scores no further bonus"),
		Pioneers.RecordCityCompletion(EEra::Ancient, 2, Rules), 0);
	TestEqual(TEXT("The second Player scores the second bonus"), Pioneers.RecordCityCompletion(EEra::Ancient, 0, Rules), 2);
	TestEqual(TEXT("The third Player scores nothing"), Pioneers.RecordCityCompletion(EEra::Ancient, 1, Rules), 0);
	TestEqual(TEXT("A new Era starts the race again"), Pioneers.RecordCityCompletion(EEra::Classical, 1, Rules), 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEScoringRankTest, "DynastyOfEras.Rules.Scoring.EraEnd.RanksShareTiedPlaces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEScoringRankTest::RunTest(const FString& Parameters)
{
	const TArray<int32> Points = { 3, 2, 1 };
	TestEqual(TEXT("Distinct values score by place"), RankVictoryPoints({ 4, 9, 6, 1 }, Points), TArray<int32>{ 1, 3, 2, 0 });
	TestEqual(TEXT("Tied Players share the higher place and the next place is skipped"), RankVictoryPoints({ 5, 5, 2 }, Points),
		TArray<int32>{ 3, 3, 1 });
	TestEqual(TEXT("A tie below the top shares the higher of the two places"), RankVictoryPoints({ 7, 3, 3, 1 }, Points),
		TArray<int32>{ 3, 2, 2, 0 });
	TestEqual(TEXT("A value of 0 scores nothing, whatever its place"), RankVictoryPoints({ 2, 0 }, Points), TArray<int32>{ 3, 0 });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEScoringEraEndTest, "DynastyOfEras.Rules.Scoring.EraEnd.CultureRanksOnly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEScoringEraEndTest::RunTest(const FString& Parameters)
{
	FTileSpecs Lookup;
	FTileSpec& Temple = Lookup.Add(MakeScoredTile(TEXT("Temple"), ETileCategory::Building));
	Temple.Culture = 2;
	FTileSpec& Library = Lookup.Add(MakeScoredTile(TEXT("Library"), ETileCategory::Building));
	Library.Culture = 1;
	Library.Science = 3;

	// Player 0: two Temples (Culture 4). Player 1: a Temple and a Library (Culture 3, Science 3). Player 2: nothing.
	FTerritory First = MakeRiverTerritory();
	First.PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Temple"), ETileCategory::Building, 1));
	First.PlaceTile(FHex(-1, 0), FPlacedTile(TEXT("Temple"), ETileCategory::Building, 1));
	FTerritory Second = MakeRiverTerritory();
	Second.PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Temple"), ETileCategory::Building, 1));
	Second.PlaceTile(FHex(-1, 0), FPlacedTile(TEXT("Library"), ETileCategory::Building, 1));
	const FTerritory Third = MakeRiverTerritory();

	TestEqual(TEXT("Culture adds up every placed tile"), TerritoryCulture(Second, Lookup), 3);
	TestEqual(TEXT("Science adds up every placed tile"), TerritoryScience(Second, Lookup), 3);

	const TArray<const FTerritory*> Territories = { &First, &Second, &Third };
	// Culture 4/3/0 earns 3/2/0 Victory Points; the only Science (Player 1's) earns nothing.
	TestEqual(TEXT("Each Player scores their Culture place and nothing for Science"), EraEndVictoryPoints(Territories, Lookup, MakeRules()),
		TArray<int32>{ 3, 2, 0 });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEScoringMilitaryTest, "DynastyOfEras.Rules.Scoring.TerritoryMilitary",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEScoringMilitaryTest::RunTest(const FString& Parameters)
{
	FTileSpecs Lookup;
	Lookup.Add(MakeScoredTile(TEXT("Barracks"), ETileCategory::Building)).Military = 2;
	Lookup.Add(MakeScoredTile(TEXT("Walls"), ETileCategory::Building)).Military = 3;
	Lookup.Add(MakeScoredTile(TEXT("Farm")));

	FTerritory Territory = MakeRiverTerritory();
	TestEqual(TEXT("A Territory with only its Capital has no Military"), TerritoryMilitary(Territory, Lookup), 0);

	Territory.PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Barracks"), ETileCategory::Building, 1));
	Territory.PlaceTile(FHex(-1, 0), FPlacedTile(TEXT("Barracks"), ETileCategory::Building, 1));
	Territory.PlaceTile(FHex(0, 1), FPlacedTile(TEXT("Walls"), ETileCategory::Building, 1));
	Territory.PlaceTile(FHex(0, -1), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 1));
	TestEqual(TEXT("Military adds up every placed tile's, a tile without any adding nothing"), TerritoryMilitary(Territory, Lookup), 7);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEScoringNeighborTerrainValueTest, "DynastyOfEras.Rules.Scoring.NeighborTerrainValues",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEScoringNeighborTerrainValueTest::RunTest(const FString& Parameters)
{
	FTileSpecs Lookup;
	FTileSpec& Observatory = Lookup.Add(MakeScoredTile(TEXT("Observatory"), ETileCategory::Building));
	Observatory.Science = 4;
	Observatory.NeighborTerrainValues = { { ETerrain::Mountain, ETerritoryStat::Science, 1 } };
	FTileSpec& Shrine = Lookup.Add(MakeScoredTile(TEXT("Shrine"), ETileCategory::Building));
	Shrine.NeighborTerrainValues = { { ETerrain::River, ETerritoryStat::Culture, 2 } };
	FTileSpec& Fort = Lookup.Add(MakeScoredTile(TEXT("Fort"), ETileCategory::Building));
	Fort.NeighborTerrainValues = { { ETerrain::Hills, ETerritoryStat::Military, 3 } };

	// Plains everywhere but two Mountains next to (1, -2), one Mountain far from it, a River and a Hills hex.
	FTerritoryMap Map;
	for (int32 Q = -3; Q <= 3; ++Q)
	{
		for (int32 R = -3; R <= 3; ++R)
		{
			if (FMath::Abs(Q + R) <= 3)
			{
				Map.Terrain.Add(FHex(Q, R), ETerrain::Plains);
			}
		}
	}
	Map.Terrain[FHex(2, -2)] = ETerrain::Mountain;
	Map.Terrain[FHex(1, -3)] = ETerrain::Mountain;
	Map.Terrain[FHex(-3, 0)] = ETerrain::Mountain;
	Map.Terrain[FHex(-1, 2)] = ETerrain::River;
	Map.Terrain[FHex(-2, 0)] = ETerrain::Hills;
	FTerritory Territory = FTerritory::CreateInitial(Map).GetValue();

	Territory.PlaceTile(FHex(1, -2), FPlacedTile(TEXT("Observatory"), ETileCategory::Building, 1));
	TestEqual(TEXT("An Observatory next to two Mountains adds its own Science and 1 for each"), TerritoryScience(Territory, Lookup), 4 + 2);
	TestEqual(TEXT("Science per Mountain adds no Culture"), TerritoryCulture(Territory, Lookup), 0);

	Territory.PlaceTile(FHex(-1, 1), FPlacedTile(TEXT("Shrine"), ETileCategory::Building, 1));
	TestEqual(TEXT("Culture counts the value per neighboring River"), TerritoryCulture(Territory, Lookup), 2);

	Territory.PlaceTile(FHex(-2, 1), FPlacedTile(TEXT("Fort"), ETileCategory::Building, 1));
	TestEqual(TEXT("Military counts the value per neighboring Hills"), TerritoryMilitary(Territory, Lookup), 3);
	TestEqual(TEXT("Other tiles' neighboring Terrain adds no Science"), TerritoryScience(Territory, Lookup), 4 + 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEScoringEndGameTest, "DynastyOfEras.Rules.Scoring.EndGame.WondersAndLeftoverResources",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEScoringEndGameTest::RunTest(const FString& Parameters)
{
	FTileSpecs Lookup;
	FTileSpec& Pyramid = Lookup.Add(MakeScoredTile(TEXT("Pyramid"), ETileCategory::Wonder));
	Pyramid.Passive.Emplace().Effect.Set<FEndGameScorePassive>({ {}, 6 });
	Lookup.Add(MakeScoredTile(TEXT("Farm")));

	FTerritory Territory = MakeRiverTerritory();
	Territory.PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Pyramid"), ETileCategory::Wonder, 2));
	Territory.PlaceTile(FHex(-1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 2));

	const FScoringRules Rules = MakeRules();
	TestEqual(TEXT("With nothing left over, only the Wonder scores"), EndGameVictoryPoints(Territory, FResources(), Lookup, Rules), 6);

	// 4 Gold + 2 Food + 1 Material + 1 Luxury = 8 resources, at 3 per Victory Point: 2, the remainder lost.
	const FResources Leftover{ 4, 2, 1, 1 };
	TestEqual(TEXT("Leftover resources convert together, rounded down"), EndGameVictoryPoints(Territory, Leftover, Lookup, Rules), 6 + 2);

	FScoringRules NoConversion = Rules;
	NoConversion.ResourcesPerVictoryPoint = 0;
	TestEqual(TEXT("A conversion rate of 0 converts nothing"), EndGameVictoryPoints(Territory, Leftover, Lookup, NoConversion), 6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEScoringWinnersTest, "DynastyOfEras.Rules.Scoring.EndGame.WinnerAndTieBreaks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEScoringWinnersTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("The most Victory Points wins"),
		FindWinners({ FFinalStanding{ 30, 5, 9 }, FFinalStanding{ 41, 0, 0 }, FFinalStanding{ 12, 1, 1 } }), TArray<int32>{ 1 });
	TestEqual(TEXT("Tied Victory Points go to more City Completions"),
		FindWinners({ FFinalStanding{ 40, 2, 9 }, FFinalStanding{ 40, 3, 0 }, FFinalStanding{ 12, 9, 9 } }), TArray<int32>{ 1 });
	TestEqual(TEXT("Then to more Gold"),
		FindWinners({ FFinalStanding{ 40, 3, 4 }, FFinalStanding{ 40, 3, 7 }, FFinalStanding{ 40, 2, 9 } }), TArray<int32>{ 1 });
	TestEqual(TEXT("Still tied, every tied Player wins"),
		FindWinners({ FFinalStanding{ 40, 3, 7 }, FFinalStanding{ 39, 3, 7 }, FFinalStanding{ 40, 3, 7 } }), TArray<int32>{ 0, 2 });
	TestEqual(TEXT("No Players, no winners"), FindWinners({}), TArray<int32>());
	return true;
}

namespace
{
	/** A Settlement with a full six-hex City Ring, on a Territory of River except the ring hexes given. */
	const FHex TerrainBonusSettlementHex(2, 0);

	FPlayerStock TerrainBonusFor(int32 NumPlains, int32 NumHills)
	{
		FTerritoryMap Map;
		for (int32 Q = -3; Q <= 3; ++Q)
		{
			for (int32 R = -3; R <= 3; ++R)
			{
				if (FMath::Abs(Q + R) <= 3)
				{
					Map.Terrain.Add(FHex(Q, R), ETerrain::River);
				}
			}
		}
		int32 Index = 0;
		for (const FHex& Hex : TerrainBonusSettlementHex.Neighbors())
		{
			Map.Terrain[Hex] = Index < NumPlains ? ETerrain::Plains : Index < NumPlains + NumHills ? ETerrain::Hills : ETerrain::River;
			++Index;
		}
		FTerritory Territory = FTerritory::CreateInitial(Map).GetValue();
		Territory.PlaceTile(TerrainBonusSettlementHex, FPlacedTile(TEXT("Outpost"), ETileCategory::Settlement, 2));
		for (const FHex& Hex : TerrainBonusSettlementHex.Neighbors())
		{
			Territory.PlaceTile(Hex, FPlacedTile(TEXT("Farm"), ETileCategory::Development, 2));
		}
		return CityCompletionTerrainBonus(Territory, TerrainBonusSettlementHex);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEScoringCityCompletionTerrainBonusTest, "DynastyOfEras.Rules.Scoring.CityCompletion.TerrainBonus",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEScoringCityCompletionTerrainBonusTest::RunTest(const FString& Parameters)
{
	FPlayerStock PlainsCity;
	PlainsCity.Population = 1;
	TestEqual(TEXT("Three Plains in the ring give one Population"), TerrainBonusFor(3, 0), PlainsCity);

	FPlayerStock HillsCity;
	HillsCity.Resources.Materials = 1;
	TestEqual(TEXT("Three Hills in the ring give one Materials"), TerrainBonusFor(0, 3), HillsCity);

	FPlayerStock BothCity;
	BothCity.Population = 1;
	BothCity.Resources.Materials = 1;
	TestEqual(TEXT("Three of each give both"), TerrainBonusFor(3, 3), BothCity);

	TestEqual(TEXT("Two of each give nothing"), TerrainBonusFor(2, 2), FPlayerStock());
	TestEqual(TEXT("Six Plains still give one Population"), TerrainBonusFor(6, 0), PlainsCity);
	return true;
}

#endif
