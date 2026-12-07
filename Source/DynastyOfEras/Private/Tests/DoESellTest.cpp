#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"
#include "Rules/DoEWares.h"

using DoE::Rules::FWare;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	const FWare Ware3A{ TEXT("Ware3A"), 3 };
	const FWare Ware3B{ TEXT("Ware3B"), 3 };
	const FWare Ware5A{ TEXT("Ware5A"), 5 };

	/** Gives the Player exactly these Wares (slots filled in this order) and Action Die 1 the value Die1. */
	void SellSetUp(ADoEPlayerState* Player, TConstArrayView<FWare> Wares, int32 Die1)
	{
		// A Golden Age rolled by chance would hold every action back.
		FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
		Player->GetMutableStockpile() = DoE::Rules::FStockpile();
		Player->GetMutableStockpile().Take(Wares);
		Player->PublishPlayerMirrors();
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, Die1);
	}

	/** A Sell paid by Action Die 1 that names Kind as the Ware kind to sell. */
	FDoEActionTargetData SellKind(FName Kind)
	{
		FDoEActionTargetData Request = FDoEGameTestWorld::Die(1);
		Request.SoldWareKind = Kind;
		return Request;
	}

	FDoEActionResult Sell(ADoEPlayerState* Player, const FDoEActionTargetData& Request)
	{
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Sell, Request.MakeHandle());
	}

	DoE::Rules::FPlayerStock SellStockOf(const ADoEPlayerState* Player)
	{
		return DoE::GAS::GetStock(*Player->GetAbilitySystemComponent());
	}

	FDoEStockpileSlot SellSlotOf(const FWare& Ware, int32 Count)
	{
		FDoEStockpileSlot Slot;
		Slot.WareType = Ware.Type;
		Slot.Number = Ware.Number;
		Slot.Count = Count;
		return Slot;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoESellEveryWareOfTheKindTest, "DynastyOfEras.Game.Sell.SellsEveryWareOfTheChosenKindOnly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoESellEveryWareOfTheKindTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->GameRules->SellVictoryPointsTwoPlayers = 3;
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	// Two slots hold number 3 Wares: two Ware3A and one Ware3B. Slot 3 holds a Ware5A.
	SellSetUp(Player, { Ware3A, Ware3A, Ware3B, Ware5A }, 3);
	const DoE::Rules::FPlayerStock Before = SellStockOf(Player);

	if (!TestTrue(TEXT("Selling Ware3A goes through"), Sell(Player, SellKind(Ware3A.Type)).IsActivated()))
	{
		return false;
	}
	const TArray<FDoEStockpileSlot> Expected = { FDoEStockpileSlot(), SellSlotOf(Ware3B, 1), SellSlotOf(Ware5A, 1) };
	TestTrue(TEXT("Only the Ware3A slot is empty: the other number 3 kind stays"), Player->GetStockpileSlots() == Expected);
	const DoE::Rules::FPlayerStock After = SellStockOf(Player);
	TestEqual(TEXT("2 Wares of the chosen kind at 3 Victory Points each"), After.VictoryPoints, Before.VictoryPoints + 6);
	TestEqual(TEXT("and 1 Gold for the Sell"), After.Resources.Gold, Before.Resources.Gold + 1);
	TestTrue(TEXT("Action Die 1 is spent"), FDoEGameTestWorld::HasTag(Player, DoE::Tags::State_ActionDie_1_Used));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoESellPlayerCountTest, "DynastyOfEras.Game.Sell.VictoryPointsPerWareFollowThePlayerCount",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoESellPlayerCountTest::RunTest(const FString& Parameters)
{
	const int32 Expected[] = { 2, 7, 11 };
	for (int32 NumPlayers = 2; NumPlayers <= 4; ++NumPlayers)
	{
		FDoEGameTestWorld Test(NumPlayers);
		Test.GameMode->GameRules->SellVictoryPointsTwoPlayers = Expected[0];
		Test.GameMode->GameRules->SellVictoryPointsThreePlayers = Expected[1];
		Test.GameMode->GameRules->SellVictoryPointsFourPlayers = Expected[2];
		Test.StartGame();
		ADoEPlayerState* Player = Test.Active();
		SellSetUp(Player, { Ware5A }, 5);
		const int32 VictoryPointsBefore = SellStockOf(Player).VictoryPoints;
		TestTrue(FString::Printf(TEXT("%d Players: the Sell goes through"), NumPlayers), Sell(Player, SellKind(Ware5A.Type)).IsActivated());
		TestEqual(FString::Printf(TEXT("%d Players: one Ware gives the rules data's Victory Points"), NumPlayers),
			SellStockOf(Player).VictoryPoints - VictoryPointsBefore, Expected[NumPlayers - 2]);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoESellAdjustedDieTest, "DynastyOfEras.Game.Sell.SellsWithTheAdjustedDieValue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoESellAdjustedDieTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	SellSetUp(Player, { Ware3A, Ware5A }, 2);
	DoE::Rules::FPlayerStock OnePopulation;
	OnePopulation.Population = 1;
	DoE::GAS::ApplyStockChange(*Player->GetAbilitySystemComponent(), OnePopulation);
	const int32 PopulationBefore = SellStockOf(Player).Population;

	FDoEActionTargetData Request = SellKind(Ware3A.Type);
	Request.DieSteps = 1;
	if (!TestTrue(TEXT("A 2 raised to 3 Sells"), Sell(Player, Request).IsActivated()))
	{
		return false;
	}
	const TArray<FDoEStockpileSlot> Expected = { FDoEStockpileSlot(), SellSlotOf(Ware5A, 1), FDoEStockpileSlot() };
	TestTrue(TEXT("The number 3 Ware is sold"), Player->GetStockpileSlots() == Expected);
	TestEqual(TEXT("The step costs one Population"), SellStockOf(Player).Population, PopulationBefore - 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoESellRefusedTest, "DynastyOfEras.Game.Sell.RefusedWithReasonAndNoChange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoESellRefusedTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	SellSetUp(Player, { Ware3A, Ware5A }, 4);
	const TArray<FDoEStockpileSlot> StockpileBefore = Player->GetStockpileSlots();
	const DoE::Rules::FPlayerStock StockBefore = SellStockOf(Player);

	TestEqual(TEXT("No Ware of number 4: refused"), Sell(Player, SellKind(Ware3A.Type)).Rejection, EDoEActionRejection::NoWaresOfNumber);

	FDoEActionTargetData FreeAction;
	FreeAction.bFreeAction = true;
	FreeAction.FreeActionValue = 3;
	TestEqual(TEXT("A Free Action cannot Sell"), Sell(Player, FreeAction).Rejection, EDoEActionRejection::NoSellAsFreeAction);

	TestTrue(TEXT("The refusals left the Stockpile alone"), Player->GetStockpileSlots() == StockpileBefore);
	TestTrue(TEXT("and the Player's resources and Victory Points"), SellStockOf(Player) == StockBefore);
	TestFalse(TEXT("and Action Die 1"), FDoEGameTestWorld::HasTag(Player, DoE::Tags::State_ActionDie_1_Used));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoESellWrongKindTest, "DynastyOfEras.Game.Sell.RefusesAKindNotNamedHeldOrOfTheNumber",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoESellWrongKindTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	// Number 3 Wares are held, so a Sell with a 3 is judged on the kind it names.
	SellSetUp(Player, { Ware3A, Ware5A }, 3);
	const TArray<FDoEStockpileSlot> StockpileBefore = Player->GetStockpileSlots();
	const DoE::Rules::FPlayerStock StockBefore = SellStockOf(Player);

	TestEqual(TEXT("No kind named: refused"), Sell(Player, SellKind(NAME_None)).Rejection, EDoEActionRejection::InvalidSoldWareKind);
	TestEqual(TEXT("A held kind of another number: refused"), Sell(Player, SellKind(Ware5A.Type)).Rejection, EDoEActionRejection::InvalidSoldWareKind);
	TestEqual(TEXT("A kind of the number that is not held: refused"), Sell(Player, SellKind(Ware3B.Type)).Rejection,
		EDoEActionRejection::InvalidSoldWareKind);

	TestTrue(TEXT("The refusals left the Stockpile alone"), Player->GetStockpileSlots() == StockpileBefore);
	TestTrue(TEXT("and the Player's resources and Victory Points"), SellStockOf(Player) == StockBefore);
	TestFalse(TEXT("and Action Die 1"), FDoEGameTestWorld::HasTag(Player, DoE::Tags::State_ActionDie_1_Used));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoESellFreeActionTest, "DynastyOfEras.Game.Sell.RefusedForAFreeActionTheTurnHolds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoESellFreeActionTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoETileDefinition* Village = Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
	Village->FreeActions = 1;
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	SellSetUp(Player, { Ware3A }, 1);

	// A Settlement three hexes from the Capital, next to a Farm with Tile Value 1, gives a Free Action.
	FDoEGameTestWorld::Place(Player, Test.GameMode->Eras[0]->MarketTiles[0].Tile, DoE::Rules::FHex(2, 0));
	Player->GetMutableHoldingArea().Add(Village->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
	FDoEActionTargetData BuildVillage = FDoEGameTestWorld::Die(1);
	BuildVillage.HoldingAreaSlot = 1;
	BuildVillage.SetTargetHex(DoE::Rules::FHex(3, 0));
	if (!TestTrue(TEXT("The Village earns a Free Action"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, BuildVillage.MakeHandle()).IsActivated()
		&& Test.GameState->GetProgress().CountPendingActions(EDoEPendingActionKind::FreeAction) == 1))
	{
		return false;
	}
	FDoEActionTargetData FreeAction;
	FreeAction.bFreeAction = true;
	FreeAction.FreeActionValue = 3;
	TestEqual(TEXT("Selling with it is refused"), Sell(Player, FreeAction).Rejection, EDoEActionRejection::NoSellAsFreeAction);
	TestEqual(TEXT("The Free Action is still there"), Test.GameState->GetProgress().CountPendingActions(EDoEPendingActionKind::FreeAction), 1);
	TestEqual(TEXT("and the Ware"), Player->GetStockpile().GetSlot(1).Count, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoESellBonusLapTest, "DynastyOfEras.Game.Sell.BonusLapTurnCanSell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoESellBonusLapTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Chooser = Test.Active();
	FDoEGameTestWorld::RollGoldenAge(Chooser);
	FDoEGameTestWorld::ClaimGoldenAge(Chooser, EDoEGoldenAgeChoice::BonusLap);
	for (int32 Turn = 0; Turn < 4; ++Turn)
	{
		Test.GrowActive();
	}
	if (!TestTrue(TEXT("The Player takes the Bonus Lap turn"), Test.Active() == Chooser && Chooser->IsBonusLapTurn()))
	{
		return false;
	}
	SellSetUp(Chooser, { Ware3B }, 3);
	const int32 GoldBefore = SellStockOf(Chooser).Resources.Gold;

	TestTrue(TEXT("The Bonus Lap's Action Die Sells"), Sell(Chooser, SellKind(Ware3B.Type)).IsActivated());
	TestTrue(TEXT("The Ware is sold"), Chooser->GetStockpile().GetSlot(1).IsEmpty());
	TestEqual(TEXT("for 1 Gold"), SellStockOf(Chooser).Resources.Gold, GoldBefore + 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoESellGameEndTest, "DynastyOfEras.Game.Sell.WaresLeftAtGameEndScoreNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoESellGameEndTest::RunTest(const FString& Parameters)
{
	// The same seeded game played the same way, once with Wares left in every Stockpile.
	TArray<float> VictoryPoints[2];
	for (int32 Game = 0; Game < 2; ++Game)
	{
		FDoEGameTestWorld Test(2);
		Test.StartGame();
		if (Game == 1)
		{
			for (APlayerState* Player : Test.GameState->PlayerArray)
			{
				ADoEPlayerState* DoEPlayer = Cast<ADoEPlayerState>(Player);
				DoEPlayer->GetMutableStockpile().Take({ Ware3A, Ware3A, Ware3B, Ware5A });
				DoEPlayer->PublishPlayerMirrors();
			}
		}
		Test.PlayToGameEnd();
		TestEqual(TEXT("The game is over"), Test.GameState->GetProgress().Phase, EDoEGamePhase::GameOver);
		for (APlayerState* Player : Test.GameState->PlayerArray)
		{
			VictoryPoints[Game].Add(FDoEGameTestWorld::Attribute(Cast<ADoEPlayerState>(Player), UDoEAttributeSet::GetVictoryPointsAttribute()));
		}
	}
	TestTrue(TEXT("Wares left in the Stockpile add no Victory Points"), VictoryPoints[0] == VictoryPoints[1]);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoESellTimeoutGrowsTest, "DynastyOfEras.Game.Sell.TimeoutGrowsEvenWithWaresToSell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoESellTimeoutGrowsTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	// Action Die 1 shows 3 and the Stockpile holds number 3 Wares: a Sell could go through.
	SellSetUp(Player, { Ware3A, Ware3A, Ware5A }, 3);
	const TArray<FDoEStockpileSlot> StockpileBefore = Player->GetStockpileSlots();
	const DoE::Rules::FPlayerStock Before = SellStockOf(Player);

	Test.TimeOutActive();

	const DoE::Rules::FPlayerStock After = SellStockOf(Player);
	TestEqual(TEXT("The timed-out Player Grew by default"), After.Population, Before.Population + 2);
	TestTrue(TEXT("with their lowest unused Action Die"), FDoEGameTestWorld::HasTag(Player, DoE::Tags::State_ActionDie_1_Used));
	TestTrue(TEXT("Nothing was Sold: the Stockpile is as it was"), Player->GetStockpileSlots() == StockpileBefore);
	TestEqual(TEXT("and no Victory Points came from Wares"), After.VictoryPoints, Before.VictoryPoints);
	TestEqual(TEXT("nor the Sell's Gold"), After.Resources.Gold, Before.Resources.Gold);
	TestFalse(TEXT("The turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoESellTallyTest, "DynastyOfEras.Game.Sell.TalliesSoldWareKindsAndWares",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoESellTallyTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	TestEqual(TEXT("Nothing is Sold yet"), Player->GetSoldWares(), 0);
	TestEqual(TEXT("so no kind is"), Player->GetSoldWareKinds().Num(), 0);

	SellSetUp(Player, { Ware3A, Ware3A, Ware5A }, 3);
	TestTrue(TEXT("Two Ware3A Sell"), Sell(Player, SellKind(Ware3A.Type)).IsActivated());
	TestEqual(TEXT("Two Wares are tallied"), Player->GetSoldWares(), 2);
	TestTrue(TEXT("of one kind"), Player->GetSoldWareKinds() == TArray<FName>{ Ware3A.Type });

	const auto PlayUntilActive = [&Test, Player]()
	{
		for (int32 Turn = 0; Turn < 10; ++Turn)
		{
			Test.FinishRollGathering();
			if (Test.Active() == Player)
			{
				break;
			}
			Test.TimeOutActive();
		}
		FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
	};
	PlayUntilActive();
	Player->GetMutableStockpile().Take({ Ware5A });
	Player->PublishPlayerMirrors();
	DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 2, 5);
	FDoEActionTargetData SellWithDie2 = FDoEGameTestWorld::Die(2);
	SellWithDie2.SoldWareKind = Ware5A.Type;
	TestTrue(TEXT("Two Ware5A Sell on the next Lap"), Sell(Player, SellWithDie2).IsActivated());
	TestEqual(TEXT("Four Wares are tallied"), Player->GetSoldWares(), 4);
	TestTrue(TEXT("of two kinds"), Player->GetSoldWareKinds() == TArray<FName>({ Ware3A.Type, Ware5A.Type }));

	PlayUntilActive();
	SellSetUp(Player, { Ware3A }, 3);
	TestTrue(TEXT("A Ware3A Sells in the next Round"), Sell(Player, SellKind(Ware3A.Type)).IsActivated());
	TestEqual(TEXT("Five Wares are tallied"), Player->GetSoldWares(), 5);
	TestEqual(TEXT("A kind Sold again is still one kind"), Player->GetSoldWareKinds().Num(), 2);

	TestEqual(TEXT("A refused Sell tallies nothing"), Sell(Player, SellKind(Ware3A.Type)).IsActivated(), false);
	TestEqual(TEXT("still five Wares"), Player->GetSoldWares(), 5);

	for (const TCHAR* Name : { TEXT("SoldWareKinds"), TEXT("SoldWares") })
	{
		const FProperty* Property = FindFProperty<FProperty>(ADoEPlayerState::StaticClass(), Name);
		if (TestNotNull(FString::Printf(TEXT("The PlayerState holds %s"), Name), Property))
		{
			TestTrue(FString::Printf(TEXT("%s replicates, so every client and a reconnecting one sees it"), Name), Property->HasAnyPropertyFlags(CPF_Net));
		}
	}
	return true;
}

#endif
