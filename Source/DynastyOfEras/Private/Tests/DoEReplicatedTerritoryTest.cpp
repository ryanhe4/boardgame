#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Game/DoEReplicatedTypes.h"

using namespace DoE::Rules;
using DoE::Test::FDoEGameTestWorld;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETerritoryStateRoundTripTest, "DynastyOfEras.Game.ReplicatedTerritory.TerritoryStateRoundTrips",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETerritoryStateRoundTripTest::RunTest(const FString& Parameters)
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
	Map.Terrain[FHex(-3, 2)] = ETerrain::Forest;
	Map.ChopNumbers.Add(FHex(-3, 2), 5);
	FTerritory Territory = FTerritory::CreateInitial(Map).GetValue();
	Territory.PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
	Territory.PlaceTile(FHex(0, 3), FPlacedTile(TEXT("Village"), ETileCategory::Settlement, 6));
	Territory.UpgradeTile(FHex(1, 0));
	Territory.MoveLeader(FHex(1, 0));
	// One mark on an empty hex, one under a tile placed before it was marked (so the tile is not upgraded).
	Territory.MarkUpgrade(FHex(2, -1));
	Territory.MarkUpgrade(FHex(0, 3));

	const FDoETerritoryState State = FDoETerritoryState::FromRules(Territory);
	TestEqual(TEXT("The state lists every hex"), State.Terrain.Num(), 37);
	TestEqual(TEXT("The state lists every tile, the Capital included"), State.Tiles.Num(), 3);

	const TOptional<FTerritory> Rebuilt = State.ToRules();
	if (!TestTrue(TEXT("The state converts back to a Territory"), Rebuilt.IsSet()))
	{
		return false;
	}
	TestEqual(TEXT("Same hexes"), Rebuilt->NumHexes(), 37);
	TestTrue(TEXT("Same Terrain"), Rebuilt->GetTerrain(FHex(2, -1)) == TOptional<ETerrain>(ETerrain::River));
	TestTrue(TEXT("Same Forest"), Rebuilt->GetTerrain(FHex(-3, 2)) == TOptional<ETerrain>(ETerrain::Forest));
	TestEqual(TEXT("The Forest keeps its Chop number"), Rebuilt->GetChopNumber(FHex(-3, 2)), TOptional<int32>(5));
	TestEqual(TEXT("No other hex gets a Chop number"), Rebuilt->GetChopNumbers().Num(), 1);
	const FPlacedTile* Capital = Rebuilt->GetTile(FTerritory::Center());
	TestTrue(TEXT("The Capital is at the center"), Capital && Capital->bCapital);
	const FPlacedTile* Farm = Rebuilt->GetTile(FHex(1, 0));
	if (TestNotNull(TEXT("The Farm is placed"), Farm))
	{
		TestEqual(TEXT("Farm id"), Farm->TileId, FName(TEXT("Farm")));
		TestTrue(TEXT("Farm category"), Farm->Category == ETileCategory::Development);
		TestTrue(TEXT("Farm Tile Value"), Farm->TileValue == TOptional<int32>(3));
		TestFalse(TEXT("The Farm is not a Capital"), Farm->bCapital);
		TestTrue(TEXT("The Farm keeps its Upgrade"), Farm->bUpgraded);
	}
	const FPlacedTile* Village = Rebuilt->GetTile(FHex(0, 3));
	TestTrue(TEXT("The Village is a Settlement with its Tile Value"),
		Village && Village->Category == ETileCategory::Settlement && Village->TileValue == TOptional<int32>(6));
	TestTrue(TEXT("The Village is not upgraded"), Village && !Village->bUpgraded);
	TestTrue(TEXT("The Leader stands on the Farm"), Rebuilt->GetLeaderHex() == FHex(1, 0));
	TestEqual(TEXT("No other tile appears"), Rebuilt->GetTiles().Num(), 3);
	TestTrue(TEXT("The Upgrade marks are kept, on empty and occupied hexes alike"),
		Rebuilt->GetUpgradeMarks().Num() == 2 && Rebuilt->HasUpgradeMark(FHex(2, -1)) && Rebuilt->HasUpgradeMark(FHex(0, 3)));

	TestFalse(TEXT("An empty state is no Territory"), FDoETerritoryState().ToRules().IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEReplicatedTerritorySyncTest, "DynastyOfEras.Game.ReplicatedTerritory.ActionsUpdateReplicatedTerritory",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEReplicatedTerritorySyncTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	TestEqual(TEXT("The starting Territory is published with the Capital"), Player->GetTerritoryState().Tiles.Num(), 1);

	DoE::Rules::FActionDiceRoll Roll;
	Roll[0] = 2;
	Roll[1] = 3;
	Player->ApplyActionDiceRoll(Roll);
	FDoEActionTargetData Acquire = Test.Die(1);
	Acquire.MarketSector = 2;
	Acquire.MarketTile = TEXT("Farm");
	Player->HandleActionOnServer(DoE::Tags::Event_Action_Acquire, Acquire.MakeHandle());
	TestEqual(TEXT("The Acquired tile is published in Holding Area slot 1"), Player->GetHoldingAreaSlots()[0], FName(TEXT("Farm")));

	// Round 1, Lap 2: the Player's second turn.
	Test.GrowActive();
	if (!TestTrue(TEXT("The Player is active again"), Test.Active() == Player))
	{
		return false;
	}
	FDoEActionTargetData Build = Test.Die(2);
	Build.HoldingAreaSlot = 1;
	Build.SetTargetHex(FHex(1, 0));
	TestTrue(TEXT("The Player Builds the Farm next to the Capital"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle()).IsActivated());

	TestTrue(TEXT("The Holding Area slot is published empty"), Player->GetHoldingAreaSlots()[0].IsNone());
	const TOptional<FTerritory> Published = Player->GetTerritoryState().ToRules();
	const FPlacedTile* Farm = Published.IsSet() ? Published->GetTile(FHex(1, 0)) : nullptr;
	TestTrue(TEXT("The Built Farm is published with its Tile Value"), Farm && Farm->TileValue == TOptional<int32>(3));
	TestTrue(TEXT("The published Leader moved onto the Farm"), Published.IsSet() && Published->GetLeaderHex() == FHex(1, 0));
	return true;
}

#endif
