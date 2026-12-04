#include "Misc/AutomationTest.h"
#include "Rules/DoETerritory.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace DoE::Rules;

namespace
{
	/** A valid radius-3 map: every hex Plains except a few, so terrain readback is observable. */
	FTerritoryMap MakeMap()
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
		Map.Terrain[FHex(1, 0)] = ETerrain::River;
		Map.Terrain[FHex(3, -3)] = ETerrain::Mountain;
		Map.Terrain[FHex(-2, 1)] = ETerrain::Coast;
		return Map;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETerritoryCreateTest, "DynastyOfEras.Rules.Territory.CreateInitial",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETerritoryCreateTest::RunTest(const FString& Parameters)
{
	const TOptional<FTerritory> Created = FTerritory::CreateInitial(MakeMap());
	if (!TestTrue(TEXT("A full radius-3 map creates a Territory"), Created.IsSet()))
	{
		return false;
	}
	const FTerritory& Territory = Created.GetValue();

	TestEqual(TEXT("A Territory has 37 hexes"), Territory.NumHexes(), 37);
	TestTrue(TEXT("Center is on the Territory"), Territory.Contains(FHex(0, 0)));
	TestTrue(TEXT("Edge corner is on the Territory"), Territory.Contains(FHex(-3, 3)));
	TestFalse(TEXT("Radius 4 is off the Territory"), Territory.Contains(FHex(4, 0)));
	TestFalse(TEXT("Q and R in range but S out of range is off the Territory"), Territory.Contains(FHex(3, 3)));

	TestEqual(TEXT("River terrain is kept"), Territory.GetTerrain(FHex(1, 0)), TOptional<ETerrain>(ETerrain::River));
	TestEqual(TEXT("Mountain terrain is kept"), Territory.GetTerrain(FHex(3, -3)), TOptional<ETerrain>(ETerrain::Mountain));
	TestEqual(TEXT("Coast terrain is kept"), Territory.GetTerrain(FHex(-2, 1)), TOptional<ETerrain>(ETerrain::Coast));
	TestFalse(TEXT("Off-map hex has no terrain"), Territory.GetTerrain(FHex(4, 0)).IsSet());

	const FPlacedTile* Capital = Territory.GetTile(FHex(0, 0));
	if (TestNotNull(TEXT("The Capital starts at the center"), Capital))
	{
		TestTrue(TEXT("The Capital is a Capital"), Capital->bCapital);
		TestEqual(TEXT("The Capital is a Settlement"), Capital->Category, ETileCategory::Settlement);
		TestFalse(TEXT("The Capital has no Tile Value"), Capital->TileValue.IsSet());
	}
	TestNull(TEXT("Other hexes start empty"), Territory.GetTile(FHex(1, 0)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETerritoryRejectsBadMapTest, "DynastyOfEras.Rules.Territory.RejectsBadMap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETerritoryRejectsBadMapTest::RunTest(const FString& Parameters)
{
	FTerritoryMap Missing = MakeMap();
	Missing.Terrain.Remove(FHex(2, -1));
	TestFalse(TEXT("A map missing a hex is rejected"), FTerritory::CreateInitial(Missing).IsSet());

	FTerritoryMap Extra = MakeMap();
	Extra.Terrain.Add(FHex(4, -1), ETerrain::Hills);
	TestFalse(TEXT("A map with a hex outside radius 3 is rejected"), FTerritory::CreateInitial(Extra).IsSet());

	FTerritoryMap Swapped = MakeMap();
	Swapped.Terrain.Remove(FHex(0, 3));
	Swapped.Terrain.Add(FHex(0, 4), ETerrain::Plains);
	TestFalse(TEXT("A 37-hex map that strays outside radius 3 is rejected"), FTerritory::CreateInitial(Swapped).IsSet());

	TestFalse(TEXT("An empty map is rejected"), FTerritory::CreateInitial(FTerritoryMap()).IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETerritoryPlaceTileTest, "DynastyOfEras.Rules.Territory.PlaceTile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETerritoryPlaceTileTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = FTerritory::CreateInitial(MakeMap()).GetValue();

	const FPlacedTile Farm(TEXT("Farm"), ETileCategory::Development, 4);

	TestTrue(TEXT("A tile can be placed on an empty hex"), Territory.PlaceTile(FHex(1, 0), Farm));
	const FPlacedTile* Placed = Territory.GetTile(FHex(1, 0));
	if (TestNotNull(TEXT("The placed tile is on the hex"), Placed))
	{
		TestEqual(TEXT("The placed tile keeps its Tile Value"), Placed->TileValue, TOptional<int32>(4));
	}

	TestFalse(TEXT("An occupied hex rejects a tile"), Territory.PlaceTile(FHex(0, 0), Farm));
	TestTrue(TEXT("The Capital is still there"), Territory.GetTile(FHex(0, 0))->bCapital);
	TestFalse(TEXT("An off-map hex rejects a tile"), Territory.PlaceTile(FHex(4, 0), Farm));
	TestNull(TEXT("Nothing appears off the map"), Territory.GetTile(FHex(4, 0)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETerritoryUpgradeTileTest, "DynastyOfEras.Rules.Territory.UpgradeTile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETerritoryUpgradeTileTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = FTerritory::CreateInitial(MakeMap()).GetValue();
	Territory.PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
	Territory.PlaceTile(FHex(-1, 0), FPlacedTile(TEXT("Library"), ETileCategory::Building, 2));

	TestFalse(TEXT("A newly placed tile is not upgraded"), Territory.GetTile(FHex(1, 0))->bUpgraded);
	TestTrue(TEXT("A placed tile can be upgraded"), Territory.UpgradeTile(FHex(1, 0)));

	const FPlacedTile& Farm = *Territory.GetTile(FHex(1, 0));
	TestTrue(TEXT("The tile is upgraded"), Farm.bUpgraded);
	TestEqual(TEXT("Its Tile Value stays"), Farm.TileValue.Get(0), 3);
	TestEqual(TEXT("Its category stays"), Farm.Category, ETileCategory::Development);
	TestFalse(TEXT("The other tile is untouched"), Territory.GetTile(FHex(-1, 0))->bUpgraded);

	TestFalse(TEXT("Upgrading an upgraded tile changes nothing"), Territory.UpgradeTile(FHex(1, 0)));
	TestFalse(TEXT("An empty hex cannot be upgraded"), Territory.UpgradeTile(FHex(2, 0)));
	TestFalse(TEXT("An off-map hex cannot be upgraded"), Territory.UpgradeTile(FHex(4, 0)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETerritoryCityRingTest, "DynastyOfEras.Rules.Territory.CityRing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETerritoryCityRingTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = FTerritory::CreateInitial(MakeMap()).GetValue();

	const TArray<FHex> CapitalRing = Territory.CityRing(FHex(0, 0));
	TestEqual(TEXT("The Capital's City Ring has six hexes"), CapitalRing.Num(), 6);
	for (const FHex& Hex : { FHex(1, -1), FHex(1, 0), FHex(0, 1), FHex(-1, 1), FHex(-1, 0), FHex(0, -1) })
	{
		TestTrue(FString::Printf(TEXT("(%d,%d) is in the Capital's City Ring"), Hex.Q, Hex.R), CapitalRing.Contains(Hex));
	}

	const FPlacedTile Settlement(TEXT("Settlement"), ETileCategory::Settlement, 2);

	// Corner hex: only three of its six neighbors lie on the Territory.
	Territory.PlaceTile(FHex(3, -3), Settlement);
	const TArray<FHex> CornerRing = Territory.CityRing(FHex(3, -3));
	TestEqual(TEXT("A corner Settlement's City Ring has three hexes"), CornerRing.Num(), 3);
	for (const FHex& Hex : { FHex(3, -2), FHex(2, -2), FHex(2, -3) })
	{
		TestTrue(FString::Printf(TEXT("(%d,%d) is in the corner City Ring"), Hex.Q, Hex.R), CornerRing.Contains(Hex));
	}

	// Edge (non-corner) hex: four neighbors on the Territory.
	Territory.PlaceTile(FHex(3, -1), Settlement);
	TestEqual(TEXT("An edge Settlement's City Ring has four hexes"), Territory.CityRing(FHex(3, -1)).Num(), 4);

	const FPlacedTile Farm(TEXT("Farm"), ETileCategory::Development, 1);
	Territory.PlaceTile(FHex(-1, 0), Farm);
	TestEqual(TEXT("A non-Settlement tile has no City Ring"), Territory.CityRing(FHex(-1, 0)).Num(), 0);
	TestEqual(TEXT("An empty hex has no City Ring"), Territory.CityRing(FHex(-2, 0)).Num(), 0);
	TestEqual(TEXT("An off-map hex has no City Ring"), Territory.CityRing(FHex(5, 0)).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETerritoryChopNumbersTest, "DynastyOfEras.Rules.Territory.ChopNumbersOnlyOnForest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETerritoryChopNumbersTest::RunTest(const FString& Parameters)
{
	FTerritoryMap Map = MakeMap();
	Map.Terrain[FHex(2, -1)] = ETerrain::Forest;
	Map.Terrain[FHex(-1, 3)] = ETerrain::Forest;

	FRandomStream Random(11);
	DrawChopNumbers(Map, Random);
	TestEqual(TEXT("Every Forest hex and nothing else draws a Chop number"), Map.ChopNumbers.Num(), 2);
	for (const TPair<FHex, int32>& Chop : Map.ChopNumbers)
	{
		TestTrue(TEXT("A drawn Chop number is a die face"), Chop.Value >= 1 && Chop.Value <= 6);
	}

	const TOptional<FTerritory> Territory = FTerritory::CreateInitial(Map);
	if (!TestTrue(TEXT("A map with Chop numbers on its Forest creates a Territory"), Territory.IsSet()))
	{
		return false;
	}
	TestEqual(TEXT("The Forest keeps its Chop number"), Territory->GetChopNumber(FHex(2, -1)), TOptional<int32>(Map.ChopNumbers[FHex(2, -1)]));
	TestEqual(TEXT("Forest terrain is kept"), Territory->GetTerrain(FHex(-1, 3)), TOptional<ETerrain>(ETerrain::Forest));
	TestFalse(TEXT("A Plains hex has no Chop number"), Territory->GetChopNumber(FHex(0, 1)).IsSet());

	FTerritoryMap NotForest = Map;
	NotForest.ChopNumbers.Add(FHex(0, 1), 3);
	TestFalse(TEXT("A Chop number on a hex that is not Forest is rejected"), FTerritory::CreateInitial(NotForest).IsSet());

	FTerritoryMap TooHigh = Map;
	TooHigh.ChopNumbers[FHex(2, -1)] = 7;
	TestFalse(TEXT("A Chop number above 6 is rejected"), FTerritory::CreateInitial(TooHigh).IsSet());

	FTerritoryMap Zero = Map;
	Zero.ChopNumbers[FHex(2, -1)] = 0;
	TestFalse(TEXT("A Chop number below 1 is rejected"), FTerritory::CreateInitial(Zero).IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETerritoryCityRingTerrainTest, "DynastyOfEras.Rules.Territory.CityRingTerrainCount",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETerritoryCityRingTerrainTest::RunTest(const FString& Parameters)
{
	// The map has a River at (1, 0) and a Mountain at (3, -3); everything else is Plains.
	FTerritory Territory = FTerritory::CreateInitial(MakeMap()).GetValue();
	const FPlacedTile Settlement(TEXT("Settlement"), ETileCategory::Settlement, 2);

	// (2, -1): ring (3, -1), (3, -2), (2, -2), (1, -1), (1, 0) River, (2, 0).
	Territory.PlaceTile(FHex(2, -1), Settlement);
	TestEqual(TEXT("Five of the six ring hexes are Plains"), Territory.CountCityRingTerrain(FHex(2, -1), ETerrain::Plains), 5);
	TestEqual(TEXT("One ring hex is River"), Territory.CountCityRingTerrain(FHex(2, -1), ETerrain::River), 1);
	TestEqual(TEXT("No ring hex is Hills"), Territory.CountCityRingTerrain(FHex(2, -1), ETerrain::Hills), 0);

	// (3, -2): an edge Settlement; its ring is the four hexes on the Territory, the Mountain at (3, -3) among them.
	Territory.PlaceTile(FHex(3, -2), Settlement);
	TestEqual(TEXT("A ring cut by the edge counts the Mountain on it"), Territory.CountCityRingTerrain(FHex(3, -2), ETerrain::Mountain), 1);
	TestEqual(TEXT("And only its three other hexes on the Territory as Plains"), Territory.CountCityRingTerrain(FHex(3, -2), ETerrain::Plains), 3);

	TestEqual(TEXT("A hex without a Settlement has no ring to count"), Territory.CountCityRingTerrain(FHex(-2, 0), ETerrain::Plains), 0);
	return true;
}

#endif
