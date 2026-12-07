#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Game/DoEReplicatedTypes.h"
#include "GAS/DoEActionEffects.h"

using DoE::Rules::FHex;
using DoE::Rules::FTerritory;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** A Forest next to the Capital. */
	const FHex NearForest(0, 1);
	/** A Forest next to no tile at the start. */
	const FHex FarForest(0, -3);

	/** Makes NearForest and FarForest Forest in the test Territory map, which is otherwise all Plains. Call before StartGame. */
	void PlantForests(const FDoEGameTestWorld& Test)
	{
		for (FDoEMapHex& Hex : Test.GameMode->TerritoryMap->Hexes)
		{
			if ((Hex.Q == NearForest.Q && Hex.R == NearForest.R) || (Hex.Q == FarForest.Q && Hex.R == FarForest.R))
			{
				Hex.Terrain = EDoETerrain::Forest;
			}
		}
	}

	int32 ChopNumberOf(const ADoEPlayerState* Player, const FHex& Hex)
	{
		return Player->GetTerritory()->GetChopNumber(Hex).Get(0);
	}

	/** Takes any Golden Age as Gold and gives Action Die 1 the value Die1. */
	void ChopSetUp(ADoEPlayerState* Player, int32 Die1)
	{
		// A Golden Age rolled by chance would hold every action back.
		FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, Die1);
	}

	/** A Chop of Hex paid by Action Die 1. */
	FDoEActionTargetData ChopAt(const FHex& Hex)
	{
		FDoEActionTargetData Request = FDoEGameTestWorld::Die(1);
		Request.SetTargetHex(Hex);
		return Request;
	}

	FDoEActionResult Chop(ADoEPlayerState* Player, const FDoEActionTargetData& Request)
	{
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Chop, Request.MakeHandle());
	}

	DoE::Rules::FPlayerStock ChopStockOf(const ADoEPlayerState* Player)
	{
		return DoE::GAS::GetStock(*Player->GetAbilitySystemComponent());
	}

	/** A die value other than Number. */
	int32 OtherThan(int32 Number)
	{
		return Number == 6 ? 1 : Number + 1;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEChopClearsForestTest, "DynastyOfEras.Game.Chop.ClearsTheForestForTwoMaterials",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEChopClearsForestTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	PlantForests(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const int32 Number = ChopNumberOf(Player, NearForest);
	ChopSetUp(Player, Number);
	FDoEGameTestWorld::FillHoldingArea(Player);
	const DoE::Rules::FPlayerStock Before = ChopStockOf(Player);
	const FName HeldBefore = Player->GetHoldingArea().GetSlot(1);
	const int32 TilesBefore = Player->GetTerritory()->GetTiles().Num();
	const ADoEPlayerState* Other = Test.Waiting();

	if (!TestTrue(TEXT("Chopping the Forest next to the Capital with its Chop number goes through"), Chop(Player, ChopAt(NearForest)).IsActivated()))
	{
		return false;
	}
	const DoE::Rules::FPlayerStock After = ChopStockOf(Player);
	TestEqual(TEXT("It gains 2 Materials"), After.Resources.Materials, Before.Resources.Materials + 2);
	TestEqual(TEXT("and no Gold"), After.Resources.Gold, Before.Resources.Gold);
	TestEqual(TEXT("nor Victory Points"), After.VictoryPoints, Before.VictoryPoints);
	TestEqual(TEXT("The hex is Plains"), Player->GetTerritory()->GetTerrain(NearForest), TOptional<DoE::Rules::ETerrain>(DoE::Rules::ETerrain::Plains));
	TestFalse(TEXT("and its Chop number is gone"), Player->GetTerritory()->GetChopNumber(NearForest).IsSet());
	TestEqual(TEXT("No tile is placed"), Player->GetTerritory()->GetTiles().Num(), TilesBefore);
	TestEqual(TEXT("The Holding Area is not used"), Player->GetHoldingArea().GetSlot(1), HeldBefore);
	TestEqual(TEXT("The Leader stays where it was"), Player->GetTerritory()->GetLeaderHex(), FTerritory::Center());
	TestTrue(TEXT("Action Die 1 is spent"), FDoEGameTestWorld::HasTag(Player, DoE::Tags::State_ActionDie_1_Used));

	// What every Player sees of this Territory is its replicated state.
	const TOptional<FTerritory> Published = Player->GetTerritoryState().ToRules();
	if (TestTrue(TEXT("The Territory is published"), Published.IsSet()))
	{
		TestEqual(TEXT("Everyone sees Plains there"), Published->GetTerrain(NearForest), TOptional<DoE::Rules::ETerrain>(DoE::Rules::ETerrain::Plains));
		TestFalse(TEXT("and no Chop number"), Published->GetChopNumber(NearForest).IsSet());
		TestTrue(TEXT("The other Forest keeps its number"), Published->GetChopNumber(FarForest).IsSet());
	}
	TestEqual(TEXT("Another Player's Forest at the same hex stays"), Other->GetTerritory()->GetTerrain(NearForest),
		TOptional<DoE::Rules::ETerrain>(DoE::Rules::ETerrain::Forest));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEChopRefusedTest, "DynastyOfEras.Game.Chop.RefusedWithReasonAndNoChange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEChopRefusedTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	PlantForests(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const int32 Number = ChopNumberOf(Player, NearForest);
	ChopSetUp(Player, Number);
	const DoE::Rules::FPlayerStock Before = ChopStockOf(Player);

	TestEqual(TEXT("No hex named: refused"), Chop(Player, FDoEGameTestWorld::Die(1)).Rejection, EDoEActionRejection::MissingActionData);
	TestEqual(TEXT("A hex off the Territory: refused"), Chop(Player, ChopAt(FHex(4, 0))).Rejection, EDoEActionRejection::HexOffTerritory);
	TestEqual(TEXT("A Plains hex: refused"), Chop(Player, ChopAt(FHex(1, 0))).Rejection, EDoEActionRejection::NotForest);
	ChopSetUp(Player, ChopNumberOf(Player, FarForest));
	TestEqual(TEXT("A Forest next to none of the Player's tiles: refused"), Chop(Player, ChopAt(FarForest)).Rejection,
		EDoEActionRejection::ForestNotNextToTile);
	ChopSetUp(Player, OtherThan(Number));
	TestEqual(TEXT("A die that is not the Chop number: refused"), Chop(Player, ChopAt(NearForest)).Rejection, EDoEActionRejection::ChopNumberMismatch);

	TestTrue(TEXT("The refusals left the Player's resources alone"), ChopStockOf(Player) == Before);
	TestEqual(TEXT("and the Forest"), Player->GetTerritory()->GetTerrain(NearForest), TOptional<DoE::Rules::ETerrain>(DoE::Rules::ETerrain::Forest));
	TestFalse(TEXT("and Action Die 1"), FDoEGameTestWorld::HasTag(Player, DoE::Tags::State_ActionDie_1_Used));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEChopAdjustedDieTest, "DynastyOfEras.Game.Chop.ChopsWithTheAdjustedDieValue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEChopAdjustedDieTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	PlantForests(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const int32 Number = ChopNumberOf(Player, NearForest);
	// One below the Chop number, wrapping 1 to 6, raised by one step.
	ChopSetUp(Player, Number == 1 ? 6 : Number - 1);
	DoE::Rules::FPlayerStock OnePopulation;
	OnePopulation.Population = 1;
	DoE::GAS::ApplyStockChange(*Player->GetAbilitySystemComponent(), OnePopulation);
	const int32 PopulationBefore = ChopStockOf(Player).Population;

	FDoEActionTargetData Request = ChopAt(NearForest);
	Request.DieSteps = 1;
	TestTrue(TEXT("A die raised to the Chop number Chops"), Chop(Player, Request).IsActivated());
	TestEqual(TEXT("The step costs one Population"), ChopStockOf(Player).Population, PopulationBefore - 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEChopFreeActionTest, "DynastyOfEras.Game.Chop.RefusedForAFreeActionTheTurnHolds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEChopFreeActionTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	PlantForests(Test);
	UDoETileDefinition* Village = Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
	Village->FreeActions = 1;
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	ChopSetUp(Player, 1);

	// A Settlement three hexes from the Capital, next to a Farm with Tile Value 1, gives a Free Action.
	FDoEGameTestWorld::Place(Player, Test.GameMode->Eras[0]->MarketTiles[0].Tile, FHex(2, 0));
	Player->GetMutableHoldingArea().Add(Village->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
	FDoEActionTargetData BuildVillage = FDoEGameTestWorld::Die(1);
	BuildVillage.HoldingAreaSlot = 1;
	BuildVillage.SetTargetHex(FHex(3, 0));
	if (!TestTrue(TEXT("The Village earns a Free Action"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, BuildVillage.MakeHandle()).IsActivated()
		&& Test.GameState->GetProgress().CountPendingActions(EDoEPendingActionKind::FreeAction) == 1))
	{
		return false;
	}
	FDoEActionTargetData FreeAction;
	FreeAction.bFreeAction = true;
	FreeAction.FreeActionValue = ChopNumberOf(Player, NearForest);
	FreeAction.SetTargetHex(NearForest);
	TestEqual(TEXT("Chopping with it is refused"), Chop(Player, FreeAction).Rejection, EDoEActionRejection::NoChopAsFreeAction);
	TestEqual(TEXT("The Free Action is still there"), Test.GameState->GetProgress().CountPendingActions(EDoEPendingActionKind::FreeAction), 1);
	TestEqual(TEXT("and the Forest"), Player->GetTerritory()->GetTerrain(NearForest), TOptional<DoE::Rules::ETerrain>(DoE::Rules::ETerrain::Forest));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEChopBonusLapTest, "DynastyOfEras.Game.Chop.BonusLapTurnCanChop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEChopBonusLapTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	PlantForests(Test);
	ADoEPlayerState* Chooser = Test.PlayToBonusLap();
	if (!TestNotNull(TEXT("The Player takes the Bonus Lap turn"), Chooser))
	{
		return false;
	}
	ChopSetUp(Chooser, ChopNumberOf(Chooser, NearForest));
	const int32 MaterialsBefore = ChopStockOf(Chooser).Resources.Materials;

	TestTrue(TEXT("The Bonus Lap's Action Die Chops"), Chop(Chooser, ChopAt(NearForest)).IsActivated());
	TestEqual(TEXT("for 2 Materials"), ChopStockOf(Chooser).Resources.Materials, MaterialsBefore + 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEChopThenBuildTest, "DynastyOfEras.Game.Chop.ChoppedHexCanBeBuiltOnLater",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEChopThenBuildTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	PlantForests(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	ChopSetUp(Player, ChopNumberOf(Player, NearForest));
	// The test Farm allows only Plains.
	const int32 FarmSlot = Player->GetMutableHoldingArea().Add(TEXT("Farm"), Player->GetRuleModifiers().HoldingAreaSlots).Get(0);
	Player->PublishPlayerMirrors();

	FDoEActionTargetData BuildFirst = FDoEGameTestWorld::Die(2);
	BuildFirst.HoldingAreaSlot = FarmSlot;
	BuildFirst.SetTargetHex(NearForest);
	TestEqual(TEXT("A Plains-only Farm is not Built on the Forest"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, BuildFirst.MakeHandle()).Rejection, EDoEActionRejection::TerrainNotAllowed);

	if (!TestTrue(TEXT("The Forest is Chopped"), Chop(Player, ChopAt(NearForest)).IsActivated()))
	{
		return false;
	}
	// The Chop took the turn; on the Player's next turn the other Action Die Builds.
	Test.GrowActive();
	if (!TestTrue(TEXT("The Player's turn comes again"), Test.Active() == Player))
	{
		return false;
	}
	TestTrue(TEXT("Then the Farm is Built on the cleared hex"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, BuildFirst.MakeHandle()).IsActivated());
	const DoE::Rules::FPlacedTile* Built = Player->GetTerritory()->GetTile(NearForest);
	TestTrue(TEXT("The Farm stands there"), Built && Built->TileId == FName(TEXT("Farm")));
	return true;
}

#endif
