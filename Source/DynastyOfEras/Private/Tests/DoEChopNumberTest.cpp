#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Game/DoEReplicatedTypes.h"

using DoE::Rules::FHex;
using DoE::Rules::FTerritory;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** The Forest hexes of the test map (ForestTerritory), away from the Capital. */
	const FHex ForestHexes[] = { FHex(2, -1), FHex(-1, 2), FHex(0, -3), FHex(3, 0), FHex(-3, 1), FHex(1, 1), FHex(-2, 0), FHex(2, -3) };

	/** Makes ForestHexes Forest in the test Territory map, which is otherwise all Plains. Call before StartDynastyGame. */
	void ForestTerritory(const FDoEGameTestWorld& Test)
	{
		for (FDoEMapHex& Hex : Test.GameMode->TerritoryMap->Hexes)
		{
			for (const FHex& Forest : ForestHexes)
			{
				if (Hex.Q == Forest.Q && Hex.R == Forest.R)
				{
					Hex.Terrain = EDoETerrain::Forest;
				}
			}
		}
	}

	/** The Chop numbers of a started game's first Player's Territory, in ForestHexes order (0 where a hex has none). */
	TArray<int32> ChopNumbersOfGame(int32 Seed)
	{
		FDoEGameTestWorld Test(2, Seed);
		ForestTerritory(Test);
		Test.StartGame();
		TArray<int32> Numbers;
		const FTerritory* Territory = FDoEGameTestWorld::PlayerOf(Test.Controllers[0])->GetTerritory();
		for (const FHex& Forest : ForestHexes)
		{
			Numbers.Add(Territory ? Territory->GetChopNumber(Forest).Get(0) : 0);
		}
		return Numbers;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEChopNumbersSameEverywhereTest, "DynastyOfEras.Game.ChopNumbers.EveryForestHasTheSameNumberOnEveryTerritory",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEChopNumbersSameEverywhereTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(3);
	ForestTerritory(Test);
	if (!TestTrue(TEXT("The game starts"), Test.StartGame()))
	{
		return false;
	}

	const FTerritory* First = FDoEGameTestWorld::PlayerOf(Test.Controllers[0])->GetTerritory();
	if (!TestNotNull(TEXT("The first Player has a Territory"), First))
	{
		return false;
	}
	for (const FHex& Forest : ForestHexes)
	{
		const TOptional<int32> Number = First->GetChopNumber(Forest);
		TestTrue(FString::Printf(TEXT("Forest (%d, %d) has a Chop number from 1 to 6"), Forest.Q, Forest.R),
			Number.IsSet() && Number.GetValue() >= 1 && Number.GetValue() <= 6);
	}
	TestFalse(TEXT("A Plains hex has no Chop number"), First->GetChopNumber(FHex(1, 0)).IsSet());
	TestEqual(TEXT("Only the Forest hexes have Chop numbers"), First->GetChopNumbers().Num(), static_cast<int32>(UE_ARRAY_COUNT(ForestHexes)));

	for (ADoEPlayerController* Controller : Test.Controllers)
	{
		const ADoEPlayerState* Player = FDoEGameTestWorld::PlayerOf(Controller);
		const FTerritory* Territory = Player->GetTerritory();
		const TOptional<FTerritory> Published = Player->GetTerritoryState().ToRules();
		if (!TestNotNull(TEXT("Every Player has a Territory"), Territory) || !TestTrue(TEXT("Every Territory is published"), Published.IsSet()))
		{
			return false;
		}
		for (const FHex& Forest : ForestHexes)
		{
			TestEqual(FString::Printf(TEXT("Forest (%d, %d) has the same Chop number on every Territory"), Forest.Q, Forest.R),
				Territory->GetChopNumber(Forest), First->GetChopNumber(Forest));
			TestEqual(FString::Printf(TEXT("Forest (%d, %d)'s Chop number is published"), Forest.Q, Forest.R),
				Published->GetChopNumber(Forest), First->GetChopNumber(Forest));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEChopNumbersRandomTest, "DynastyOfEras.Game.ChopNumbers.DrawnAtRandomOncePerGame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEChopNumbersRandomTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("A seed draws the same Chop numbers every time"), ChopNumbersOfGame(7) == ChopNumbersOfGame(7));

	const TArray<int32> Seven = ChopNumbersOfGame(7);
	bool bSomeSeedDiffers = false;
	TSet<int32> SeenNumbers;
	for (int32 Seed = 1; Seed <= 6; ++Seed)
	{
		const TArray<int32> Numbers = ChopNumbersOfGame(Seed);
		bSomeSeedDiffers |= Numbers != Seven;
		SeenNumbers.Append(Numbers);
	}
	SeenNumbers.Append(Seven);
	TestTrue(TEXT("Other seeds draw other Chop numbers"), bSomeSeedDiffers);
	TestTrue(TEXT("The draws spread over the die faces, not one fixed number"), SeenNumbers.Num() >= 4);
	TestFalse(TEXT("No draw leaves a Forest without a number"), SeenNumbers.Contains(0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEForestBuildByTileDataTest, "DynastyOfEras.Game.ChopNumbers.TileDataDecidesWhatBuildsOnForest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEForestBuildByTileDataTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	// Next to the Capital, so any Tile Value connects.
	const FHex Forest(1, 0);
	for (FDoEMapHex& Hex : Test.GameMode->TerritoryMap->Hexes)
	{
		if (Hex.Q == Forest.Q && Hex.R == Forest.R)
		{
			Hex.Terrain = EDoETerrain::Forest;
		}
	}
	UDoETileDefinition* Lumberyard = Test.AddTile(TEXT("Lumberyard"), EDoETileCategory::Development);
	Lumberyard->AllowedTerrain = { EDoETerrain::Plains, EDoETerrain::Forest };
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	DoE::Rules::FActionDiceRoll Roll;
	Roll[0] = 2;
	Roll[1] = 3;
	Player->ApplyActionDiceRoll(Roll);
	const int32 Slots = Player->GetRuleModifiers().HoldingAreaSlots;
	const int32 FarmSlot = Player->GetMutableHoldingArea().Add(TEXT("Farm"), Slots).Get(0);
	const int32 LumberyardSlot = Player->GetMutableHoldingArea().Add(TEXT("Lumberyard"), Slots).Get(0);
	Player->PublishPlayerMirrors();

	FDoEActionTargetData Farm = Test.Die(1);
	Farm.HoldingAreaSlot = FarmSlot;
	Farm.SetTargetHex(Forest);
	TestEqual(TEXT("A tile whose data allows only Plains is not Built on Forest"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Farm.MakeHandle()).Rejection, EDoEActionRejection::TerrainNotAllowed);

	FDoEActionTargetData Lumber = Test.Die(1);
	Lumber.HoldingAreaSlot = LumberyardSlot;
	Lumber.SetTargetHex(Forest);
	TestTrue(TEXT("A tile whose data allows Forest is Built there"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Lumber.MakeHandle()).IsActivated());
	const DoE::Rules::FPlacedTile* Built = Player->GetTerritory()->GetTile(Forest);
	TestTrue(TEXT("The Lumberyard stands on the Forest"), Built && Built->TileId == FName(TEXT("Lumberyard")));
	return true;
}

#endif
