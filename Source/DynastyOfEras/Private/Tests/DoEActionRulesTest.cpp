#include "Misc/AutomationTest.h"
#include "Rules/DoEActions.h"
#include "DoERulesTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace DoE::Rules;

namespace
{
	/** A radius-3 Territory of Plains, except a Mountain at (0, 2), with only the Capital on it. */
	FTerritory MakeTerritory()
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
		Map.Terrain[FHex(0, 2)] = ETerrain::Mountain;
		return FTerritory::CreateInitial(Map).GetValue();
	}

	FTileSpec MakeTile(FName TileId, ETileCategory Category = ETileCategory::Development)
	{
		FTileSpec Spec;
		Spec.TileId = TileId;
		Spec.Category = Category;
		Spec.AllowedTerrain = { ETerrain::Plains };
		return Spec;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBuildConnectionTest, "DynastyOfEras.Rules.Actions.Build.ConnectsWithinOneOfNeighborValue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBuildConnectionTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = MakeTerritory();
	// A Farm with Tile Value 3 at (1, 0), next to the Capital. (2, 0) touches the Farm but not the Capital.
	Territory.PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
	const FTileSpec Mine = MakeTile(TEXT("Mine"));
	const FHex NextToFarm(2, 0);

	TestEqual(TEXT("The same value as the neighbor connects"), CheckBuildPlacement(Territory, NextToFarm, Mine, 3, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::None);
	TestEqual(TEXT("One above the neighbor connects"), CheckBuildPlacement(Territory, NextToFarm, Mine, 4, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::None);
	TestEqual(TEXT("One below the neighbor connects"), CheckBuildPlacement(Territory, NextToFarm, Mine, 2, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::None);
	TestEqual(TEXT("Two above the neighbor does not connect"), CheckBuildPlacement(Territory, NextToFarm, Mine, 5, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::NoConnectingNeighbor);
	TestEqual(TEXT("Two below the neighbor does not connect"), CheckBuildPlacement(Territory, NextToFarm, Mine, 1, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::NoConnectingNeighbor);

	TestEqual(TEXT("A hex next to no tile does not connect"), CheckBuildPlacement(Territory, FHex(3, 0), Mine, 3, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::NoConnectingNeighbor);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBuildWrapTest, "DynastyOfEras.Rules.Actions.Build.SixAndOneConnect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBuildWrapTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = MakeTerritory();
	Territory.PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Farm6"), ETileCategory::Development, 6));
	Territory.PlaceTile(FHex(-1, 0), FPlacedTile(TEXT("Farm1"), ETileCategory::Development, 1));
	const FTileSpec Mine = MakeTile(TEXT("Mine"));

	TestEqual(TEXT("A 1 connects to a neighbor of 6"), CheckBuildPlacement(Territory, FHex(2, 0), Mine, 1, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::None);
	TestEqual(TEXT("A 6 connects to a neighbor of 1"), CheckBuildPlacement(Territory, FHex(-2, 0), Mine, 6, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::None);
	TestEqual(TEXT("A 2 does not connect to a neighbor of 6"), CheckBuildPlacement(Territory, FHex(2, 0), Mine, 2, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::NoConnectingNeighbor);
	TestEqual(TEXT("A 5 does not connect to a neighbor of 1"), CheckBuildPlacement(Territory, FHex(-2, 0), Mine, 5, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::NoConnectingNeighbor);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBuildCapitalTest, "DynastyOfEras.Rules.Actions.Build.AnyValueNextToCapital",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBuildCapitalTest::RunTest(const FString& Parameters)
{
	const FTerritory Territory = MakeTerritory();
	const FTileSpec Mine = MakeTile(TEXT("Mine"));
	for (int32 Value = ActionDieMin; Value <= ActionDieMax; ++Value)
	{
		TestEqual(FString::Printf(TEXT("A %d may be Built next to the Capital"), Value),
			CheckBuildPlacement(Territory, FHex(1, -1), Mine, Value, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::None);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBuildHexTest, "DynastyOfEras.Rules.Actions.Build.HexAndTerrain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBuildHexTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = MakeTerritory();
	// The Mountain at (0, 2) touches this Farm.
	Territory.PlaceTile(FHex(0, 1), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
	const FTileSpec Mine = MakeTile(TEXT("Mine"));
	const FHex Mountain(0, 2);

	TestEqual(TEXT("A hex off the Territory is rejected"), CheckBuildPlacement(Territory, FHex(4, 0), Mine, 3, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::HexOffTerritory);
	TestEqual(TEXT("An occupied hex is rejected"), CheckBuildPlacement(Territory, FHex(0, 0), Mine, 3, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::HexOccupied);
	TestEqual(TEXT("Terrain the tile does not allow is rejected"), CheckBuildPlacement(Territory, Mountain, Mine, 3, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::TerrainNotAllowed);

	FTileSpec Quarry = MakeTile(TEXT("Quarry"));
	Quarry.AllowedTerrain.Add(ETerrain::Mountain);
	TestEqual(TEXT("A tile that allows the Terrain may go on it"), CheckBuildPlacement(Territory, Mountain, Quarry, 3, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::None);

	const FTileSpec Sage = MakeTile(TEXT("Sage"), ETileCategory::GreatPerson);
	TestEqual(TEXT("A Great Person is not placed on the Territory"), CheckBuildPlacement(Territory, FHex(1, -1), Sage, 3, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::TileNotPlaceable);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBuildSettlementTest, "DynastyOfEras.Rules.Actions.Build.SettlementsThreeApart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBuildSettlementTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = MakeTerritory();
	// A road of tiles valued 3 leading east from the Capital, so every hex on it is connected for a 3.
	Territory.PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
	Territory.PlaceTile(FHex(2, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
	const FTileSpec Town = MakeTile(TEXT("Town"), ETileCategory::Settlement);
	const FTileSpec Mine = MakeTile(TEXT("Mine"));

	TestEqual(TEXT("A Settlement two hexes from the Capital is too close"), CheckBuildPlacement(Territory, FHex(2, -1), Town, 3, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::SettlementTooClose);
	TestEqual(TEXT("A Settlement three hexes from the Capital is far enough"), CheckBuildPlacement(Territory, FHex(3, 0), Town, 3, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::None);
	TestEqual(TEXT("Other tiles may sit close to the Capital"), CheckBuildPlacement(Territory, FHex(2, -1), Mine, 3, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::None);

	Territory.PlaceTile(FHex(3, 0), FPlacedTile(TEXT("Town"), ETileCategory::Settlement, 3));
	TestEqual(TEXT("Distance counts against every Settlement, not just the Capital"), CheckBuildPlacement(Territory, FHex(3, -1), Town, 3, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::SettlementTooClose);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBuildCityRingBuildingTest, "DynastyOfEras.Rules.Actions.Build.OneBuildingOfATypePerCityRing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBuildCityRingBuildingTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = MakeTerritory();
	// A Library valued 3 in the Capital's City Ring, east of the Capital.
	Territory.PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Library"), ETileCategory::Building, 3));
	const FTileSpec Library = MakeTile(TEXT("Library"), ETileCategory::Building);
	const FTileSpec Temple = MakeTile(TEXT("Temple"), ETileCategory::Building);
	const FTileSpec Farm = MakeTile(TEXT("Farm"));

	TestEqual(TEXT("A second Library in the Capital's City Ring is rejected"),
		CheckBuildPlacement(Territory, FHex(-1, 0), Library, 3, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::BuildingAlreadyInCityRing);
	TestEqual(TEXT("Another Building type may join it"), CheckBuildPlacement(Territory, FHex(-1, 0), Temple, 3, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::None);
	TestEqual(TEXT("A Development is not limited"), CheckBuildPlacement(Territory, FHex(-1, 0), Farm, 3, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::None);
	TestEqual(TEXT("A hex in no City Ring takes a Library next to one"),
		CheckBuildPlacement(Territory, FHex(2, 0), Library, 3, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::None);

	// A Town two hexes from the Capital, so (1, -1) lies in both City Rings; a Temple in the Town's ring only.
	Territory.PlaceTile(FHex(2, -1), FPlacedTile(TEXT("Town"), ETileCategory::Settlement, 3));
	Territory.PlaceTile(FHex(3, -1), FPlacedTile(TEXT("Temple"), ETileCategory::Building, 3));
	TestEqual(TEXT("A hex in two City Rings checks the Town's ring too"),
		CheckBuildPlacement(Territory, FHex(1, -1), Temple, 3, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::BuildingAlreadyInCityRing);
	TestEqual(TEXT("And the Capital's"), CheckBuildPlacement(Territory, FHex(1, -1), Library, 3, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::BuildingAlreadyInCityRing);
	TestEqual(TEXT("A hex in the Capital's ring only takes the Temple"),
		CheckBuildPlacement(Territory, FHex(-1, 0), Temple, 3, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBuildQueryHexesTest,"DynastyOfEras.Rules.Actions.Build.QueryBuildableHexes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBuildQueryHexesTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = MakeTerritory();
	// A Farm valued 5 at (1, 0). Its neighbors outside the Capital's ring are (2, -1), (2, 0) and (1, 1).
	Territory.PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 5));
	const FTileSpec Mine = MakeTile(TEXT("Mine"));

	const TArray<FHex> ForOne = FindBuildableHexes(Territory, Mine, 1, FRuleModifiers(), DoE::Test::NoTileSpec);
	// The Capital's ring holds 6 Plains hexes, one taken by the Farm.
	TestEqual(TEXT("A 1 can only go next to the Capital"), ForOne.Num(), 5);
	TestFalse(TEXT("A 1 cannot go beyond the Farm"), ForOne.Contains(FHex(2, 0)));
	TestTrue(TEXT("A 1 can go next to the Capital"), ForOne.Contains(FHex(-1, 0)));

	const TArray<FHex> ForSix = FindBuildableHexes(Territory, Mine, 6, FRuleModifiers(), DoE::Test::NoTileSpec);
	TestEqual(TEXT("A 6 also reaches beyond the Farm"), ForSix.Num(), 8);
	TestTrue(TEXT("A 6 can go beyond the Farm"), ForSix.Contains(FHex(2, 0)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBuildQueryValuesTest, "DynastyOfEras.Rules.Actions.Build.QueryBuildDieValues",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBuildQueryValuesTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = MakeTerritory();
	Territory.PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 6));
	const FTileSpec Mine = MakeTile(TEXT("Mine"));

	TestEqual(TEXT("Beyond a 6, a 5, 6 or 1 may be used"), FindBuildDieValues(Territory, FHex(2, 0), Mine, FRuleModifiers(), DoE::Test::NoTileSpec), TArray<int32>{ 1, 5, 6 });
	TestEqual(TEXT("Next to the Capital, every value may be used"), FindBuildDieValues(Territory, FHex(-1, 0), Mine, FRuleModifiers(), DoE::Test::NoTileSpec), TArray<int32>{ 1, 2, 3, 4, 5, 6 });
	TestTrue(TEXT("On an occupied hex, no value may be used"), FindBuildDieValues(Territory, FHex(1, 0), Mine, FRuleModifiers(), DoE::Test::NoTileSpec).IsEmpty());
	TestTrue(TEXT("Far from every tile, no value may be used"), FindBuildDieValues(Territory, FHex(-3, 0), Mine, FRuleModifiers(), DoE::Test::NoTileSpec).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEHoldingAreaTest, "DynastyOfEras.Rules.Actions.HoldingArea.ThreeSlots",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEHoldingAreaTest::RunTest(const FString& Parameters)
{
	FHoldingArea Holding;
	TestEqual(TEXT("The first tile goes into slot 1"), Holding.Add(TEXT("Farm"), FRuleModifiers().HoldingAreaSlots), TOptional<int32>(1));
	TestEqual(TEXT("The second tile goes into slot 2"), Holding.Add(TEXT("Mine"), FRuleModifiers().HoldingAreaSlots), TOptional<int32>(2));
	TestEqual(TEXT("The third tile goes into slot 3"), Holding.Add(TEXT("Temple"), FRuleModifiers().HoldingAreaSlots), TOptional<int32>(3));
	TestTrue(TEXT("Three tiles fill the Holding Area"), Holding.IsFull(FRuleModifiers().HoldingAreaSlots));
	TestFalse(TEXT("A fourth tile does not fit"), Holding.Add(TEXT("Port"), FRuleModifiers().HoldingAreaSlots).IsSet());

	TestEqual(TEXT("Removing slot 2 returns its tile"), Holding.Remove(2), FName(TEXT("Mine")));
	TestEqual(TEXT("Slot 2 is empty afterwards"), Holding.GetSlot(2), FName());
	TestEqual(TEXT("Slot 3 keeps its tile"), Holding.GetSlot(3), FName(TEXT("Temple")));
	TestEqual(TEXT("A new tile fills the freed slot"), Holding.Add(TEXT("Port"), FRuleModifiers().HoldingAreaSlots), TOptional<int32>(2));
	TestEqual(TEXT("There is no slot 4"), Holding.GetSlot(4), FName());
	TestEqual(TEXT("Removing slot 0 removes nothing"), Holding.Remove(0), FName());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEAcquireTest, "DynastyOfEras.Rules.Actions.Acquire.SectorMatchesDie",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEAcquireTest::RunTest(const FString& Parameters)
{
	const TArray<FName> Sector4 = { TEXT("Farm"), TEXT("Mine") };
	const FHoldingArea Empty;

	TestEqual(TEXT("A tile from the Sector matching the die is allowed"),
		CheckAcquire({ 4, TEXT("Mine") }, 4, Sector4, Empty, FRuleModifiers()), EActionRejection::None);
	TestEqual(TEXT("A Sector other than the die value is rejected"),
		CheckAcquire({ 3, TEXT("Mine") }, 4, Sector4, Empty, FRuleModifiers()), EActionRejection::SectorDoesNotMatchDie);
	TestEqual(TEXT("Sector 0 does not exist"), CheckAcquire({ 0, TEXT("Mine") }, 4, Sector4, Empty, FRuleModifiers()), EActionRejection::InvalidMarketSector);
	TestEqual(TEXT("Sector 7 does not exist"), CheckAcquire({ 7, TEXT("Mine") }, 4, Sector4, Empty, FRuleModifiers()), EActionRejection::InvalidMarketSector);
	TestEqual(TEXT("A tile not in the Sector is rejected"),
		CheckAcquire({ 4, TEXT("Temple") }, 4, Sector4, Empty, FRuleModifiers()), EActionRejection::TileNotInSector);
	TestEqual(TEXT("Naming a discard while there is room is rejected"),
		CheckAcquire({ 4, TEXT("Mine"), 1 }, 4, Sector4, Empty, FRuleModifiers()), EActionRejection::InvalidDiscardSlot);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEAcquireGreatPersonTest, "DynastyOfEras.Rules.Actions.Acquire.RejectsGreatPerson",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEAcquireGreatPersonTest::RunTest(const FString& Parameters)
{
	const TArray<FName> Sector5 = { TEXT("Scientist"), TEXT("Library") };
	const FHoldingArea Empty;

	TestEqual(TEXT("A Great Person in the Sector is rejected"),
		CheckAcquire({ 5, TEXT("Scientist") }, 5, Sector5, Empty, FRuleModifiers(), ETileCategory::GreatPerson), EActionRejection::TileNotAcquirable);
	TestEqual(TEXT("A Building in the same Sector is allowed"),
		CheckAcquire({ 5, TEXT("Library") }, 5, Sector5, Empty, FRuleModifiers(), ETileCategory::Building), EActionRejection::None);
	TestEqual(TEXT("A tile with no known category is judged as before"),
		CheckAcquire({ 5, TEXT("Library") }, 5, Sector5, Empty, FRuleModifiers(), {}), EActionRejection::None);
	TestEqual(TEXT("A Sector mismatch is reported before the category"),
		CheckAcquire({ 4, TEXT("Scientist") }, 5, Sector5, Empty, FRuleModifiers(), ETileCategory::GreatPerson), EActionRejection::SectorDoesNotMatchDie);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEAcquireFullTest, "DynastyOfEras.Rules.Actions.Acquire.FullHoldingAreaDiscardsFirst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEAcquireFullTest::RunTest(const FString& Parameters)
{
	const TArray<FName> Sector2 = { TEXT("Port") };
	FHoldingArea Full;
	Full.Add(TEXT("Farm"), FRuleModifiers().HoldingAreaSlots);
	Full.Add(TEXT("Mine"), FRuleModifiers().HoldingAreaSlots);
	Full.Add(TEXT("Temple"), FRuleModifiers().HoldingAreaSlots);

	TestEqual(TEXT("A full Holding Area without a discard is rejected"),
		CheckAcquire({ 2, TEXT("Port") }, 2, Sector2, Full, FRuleModifiers()), EActionRejection::HoldingAreaFull);
	TestEqual(TEXT("A discard outside slots 1-3 is rejected"),
		CheckAcquire({ 2, TEXT("Port"), 4 }, 2, Sector2, Full, FRuleModifiers()), EActionRejection::InvalidDiscardSlot);
	TestEqual(TEXT("A full Holding Area with a discard is allowed"),
		CheckAcquire({ 2, TEXT("Port"), 2 }, 2, Sector2, Full, FRuleModifiers()), EActionRejection::None);

	FHoldingArea Holding = Full;
	TestEqual(TEXT("Acquiring puts the tile in the discarded slot"), ApplyAcquire({ 2, TEXT("Port"), 2 }, Holding, FRuleModifiers()), 2);
	TestEqual(TEXT("The discarded tile is gone"), Holding.GetSlot(2), FName(TEXT("Port")));
	TestEqual(TEXT("Other slots are kept"), Holding.GetSlot(1), FName(TEXT("Farm")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETradeTest, "DynastyOfEras.Rules.Actions.Trade.UpToDieValue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETradeTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Trading as many goods as the die shows is allowed"), CheckTrade({ 1, 1, 1 }, 3), EActionRejection::None);
	TestEqual(TEXT("Trading fewer goods than the die shows is allowed"), CheckTrade({ 0, 2, 0 }, 5), EActionRejection::None);
	TestEqual(TEXT("Trading more goods than the die shows is rejected"), CheckTrade({ 2, 1, 1 }, 3), EActionRejection::TradeExceedsActionDie);
	TestEqual(TEXT("Trading nothing is rejected"), CheckTrade({ 0, 0, 0 }, 3), EActionRejection::NothingToTrade);
	TestEqual(TEXT("A negative amount is rejected"), CheckTrade({ 2, -1, 0 }, 3), EActionRejection::NothingToTrade);

	const FTradeRequest ForGold{ 1, 2, 0 };
	FPlayerStock ExpectedCost;
	ExpectedCost.Resources.Food = 1;
	ExpectedCost.Resources.Materials = 2;
	TestTrue(TEXT("The goods traded are the cost"), TradeCost(ForGold) == ExpectedCost);
	TestEqual(TEXT("Three goods trade for 3 Gold"), TradeGain(ForGold).Resources.Gold, 3);
	TestEqual(TEXT("A Trade gains no Victory Points"), TradeGain(ForGold).VictoryPoints, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGrowTest, "DynastyOfEras.Rules.Actions.Grow.FixedPopulation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGrowTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Grow gains 2 Population"), GrowGain().Population, 2);
	TestEqual(TEXT("Grow gains no Gold"), GrowGain().Resources.Gold, 0);
	TestEqual(TEXT("Each Food spent gains 1 more Population"), GrowGain(2).Population, 4);
	TestEqual(TEXT("The Food is the cost"), GrowCost(2).Resources.Food, 2);
	TestTrue(TEXT("0 to 2 Food may be spent"), CheckGrow(0) == EActionRejection::None && CheckGrow(2) == EActionRejection::None);
	TestTrue(TEXT("3 Food may not"), CheckGrow(3) == EActionRejection::InvalidGrowFood);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEDieAdjustmentTest, "DynastyOfEras.Rules.Actions.DieAdjustment.PaidWithPopulationPerStep",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEDieAdjustmentTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("No adjustment is valid"), CheckDieAdjustment({ 0 }), EActionRejection::None);
	TestEqual(TEXT("Up two is valid"), CheckDieAdjustment({ 2 }), EActionRejection::None);
	TestEqual(TEXT("Down three is valid"), CheckDieAdjustment({ -3 }), EActionRejection::None);
	TestEqual(TEXT("Up four is invalid: three reach every face"), CheckDieAdjustment({ 4 }), EActionRejection::InvalidDieAdjustment);
	TestEqual(TEXT("Down four is invalid"), CheckDieAdjustment({ -4 }), EActionRejection::InvalidDieAdjustment);

	const FPlayerStock UpTwo = DieAdjustmentCost({ 2 });
	TestEqual(TEXT("Up two costs 2 Population"), UpTwo.Population, 2);
	TestEqual(TEXT("A step costs no Gold"), UpTwo.Resources.Gold, 0);
	TestEqual(TEXT("Down three costs 3 Population"), DieAdjustmentCost({ -3 }).Population, 3);
	TestEqual(TEXT("No adjustment costs nothing"), DieAdjustmentCost({ 0 }).Population, 0);

	TestEqual(TEXT("6 up one wraps to 1"), ApplyDieAdjustment(6, { 1 }), 1);
	TestEqual(TEXT("1 down two wraps to 5"), ApplyDieAdjustment(1, { -2 }), 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPlayerStockTest, "DynastyOfEras.Rules.Actions.PlayerStock.Covers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPlayerStockTest::RunTest(const FString& Parameters)
{
	FPlayerStock Have;
	Have.Resources.Gold = 3;
	Have.Population = 1;

	FPlayerStock Cost;
	Cost.Resources.Gold = 3;
	TestTrue(TEXT("Exactly enough Gold covers the cost"), Have.Covers(Cost));
	Cost.Population = 2;
	TestFalse(TEXT("Too little Population does not cover the cost"), Have.Covers(Cost));

	FPlayerStock More;
	More.Resources.Food = 1;
	TestFalse(TEXT("Missing Food does not cover the cost"), Have.Covers(More));

	const FPlayerStock Sum = Cost + More;
	TestEqual(TEXT("Sums add Gold"), Sum.Resources.Gold, 3);
	TestEqual(TEXT("Sums add Food"), Sum.Resources.Food, 1);
	TestEqual(TEXT("Sums add Population"), Sum.Population, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGoldenAgeTest, "DynastyOfEras.Rules.Actions.GoldenAge.SameValues",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGoldenAgeTest::RunTest(const FString& Parameters)
{
	FActionDiceRoll GoldenAgeRoll;
	GoldenAgeRoll[0] = 4;
	GoldenAgeRoll[1] = 4;
	FActionDiceRoll Mixed;
	Mixed[0] = 4;
	Mixed[1] = 5;

	TestTrue(TEXT("Two dice showing 4 are a Golden Age"), IsGoldenAge(GoldenAgeRoll, FRuleModifiers()));
	TestFalse(TEXT("A 4 and a 5 are not a Golden Age"), IsGoldenAge(Mixed, FRuleModifiers()));
	TestEqual(TEXT("A Golden Age may be taken as 2 Gold"), GoldenAgeGoldGain().Resources.Gold, 2);
	return true;
}

#endif
