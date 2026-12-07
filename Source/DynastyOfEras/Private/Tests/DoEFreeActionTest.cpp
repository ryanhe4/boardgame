#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** Where the first Settlement goes: three hexes from the Capital, next to a Farm placed at FarmHex with Tile Value 1. */
	const FHex SettlementHex(3, 0);
	const FHex FarmHex(2, 0);

	/** A Settlement type whose Build Effect is FreeActions Free Actions. Call before StartDynastyGame. */
	UDoETileDefinition* AddVillage(const FDoEGameTestWorld& Test, int32 FreeActions = 1)
	{
		UDoETileDefinition* Village = Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
		Village->FreeActions = FreeActions;
		return Village;
	}

	UDoETileDefinition* FarmOf(const FDoEGameTestWorld& Test)
	{
		return Test.GameMode->Eras[0]->MarketTiles[0].Tile;
	}

	/** The first Market Sector that offers a Farm, or INDEX_NONE if none does. */
	int32 FindFarmSector(const FDoEGameTestWorld& Test)
	{
		for (int32 Sector = 1; Sector <= 6; ++Sector)
		{
			if (Test.GameState->GetMarketSector(Sector).Contains(FName(TEXT("Farm"))))
			{
				return Sector;
			}
		}
		return INDEX_NONE;
	}

	/** A Free Action request with the chosen value. */
	FDoEActionTargetData FreeAction(int32 Value)
	{
		FDoEActionTargetData Data;
		Data.bFreeAction = true;
		Data.FreeActionValue = Value;
		return Data;
	}

	/** A Build request for the tile in Holding Area slot 1 on Hex. */
	FDoEActionTargetData WithBuild(FDoEActionTargetData Data, const FHex& Hex)
	{
		Data.HoldingAreaSlot = 1;
		Data.SetTargetHex(Hex);
		return Data;
	}

	/** The Player declines one Free Action. Returns the request's result. */
	FDoEActionResult Decline(ADoEPlayerState* Player)
	{
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_DeclinePendingAction, FDoEActionTargetData().MakeHandle());
	}

	int32 FreeActionsLeft(const FDoEGameTestWorld& Test)
	{
		return Test.GameState->GetProgress().CountPendingActions(EDoEPendingActionKind::FreeAction);
	}

	float PopulationOf(const ADoEPlayerState* Player)
	{
		return FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetPopulationAttribute());
	}

	/** The Player's resources, Population and Victory Points. */
	DoE::Rules::FPlayerStock StockOf(const ADoEPlayerState* Player)
	{
		return DoE::GAS::GetStock(*Player->GetAbilitySystemComponent());
	}

	/**
	 * The active Player Builds Tile with Action Die 1, set to 1, on SettlementHex next to a Farm with Tile Value 1.
	 * Returns the Build's result.
	 */
	FDoEActionResult BuildWithDie(const FDoEGameTestWorld& Test, const UDoETileDefinition* Tile)
	{
		ADoEPlayerState* Player = Test.Active();
		FDoEGameTestWorld::Place(Player, FarmOf(Test), FarmHex);
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 1);
		Player->GetMutableHoldingArea().Add(Tile->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, WithBuild(FDoEGameTestWorld::Die(1), SettlementHex).MakeHandle());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionKeepsTurnTest, "DynastyOfEras.Game.GameMode.FreeAction.SettlementKeepsTurnUntilFreeActionIsUsed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionKeepsTurnTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Village = AddVillage(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();

	if (!TestTrue(TEXT("The active Player Builds a Settlement with Action Die 1"), BuildWithDie(Test, Village).IsActivated()))
	{
		return false;
	}
	TestTrue(TEXT("The Settlement's Free Action keeps the turn although the Lap's Action Die is spent"), Test.Active() == Player);
	TestEqual(TEXT("The progress shows one Free Action left"), FreeActionsLeft(Test), 1);

	const float PopulationBefore = PopulationOf(Player);
	TestTrue(TEXT("The Player Grows with the Free Action"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Grow, FreeAction(4).MakeHandle()).IsActivated());
	TestEqual(TEXT("The Free Action Grow gains Population"), PopulationOf(Player), PopulationBefore + 2.f);
	TestTrue(TEXT("Action Die 1 stays used"), Test.HasTag(Player, DoE::Tags::State_ActionDie_1_Used));
	TestFalse(TEXT("The Free Action does not use Action Die 2"), Test.HasTag(Player, DoE::Tags::State_ActionDie_2_Used));
	TestFalse(TEXT("Using the last Free Action passes the turn"), Test.Active() == Player);
	TestEqual(TEXT("The next turn starts without Free Actions"), FreeActionsLeft(Test), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionPendingListTest, "DynastyOfEras.Game.GameMode.FreeAction.ProgressListsItAsAPendingAction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionPendingListTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Village = AddVillage(Test, 2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();

	if (!TestTrue(TEXT("The active Player Builds a Settlement with two Free Actions"), BuildWithDie(Test, Village).IsActivated()))
	{
		return false;
	}
	const TArray<FDoEPendingAction>& Pending = Test.GameState->GetProgress().PendingActions;
	if (TestEqual(TEXT("The progress lists each Free Action as a pending action"), Pending.Num(), 2))
	{
		for (const FDoEPendingAction& Action : Pending)
		{
			TestEqual(TEXT("It is a Free Action"), Action.Kind, EDoEPendingActionKind::FreeAction);
			TestTrue(TEXT("A Free Action has no target condition"), Action.HasNoTargets());
		}
	}

	TestTrue(TEXT("The Player declines one"), Decline(Player).IsActivated());
	TestEqual(TEXT("One pending action is left"), Test.GameState->GetProgress().PendingActions.Num(), 1);
	TestTrue(TEXT("The Player declines the other"), Decline(Player).IsActivated());
	TestTrue(TEXT("The next turn starts with no pending action"), Test.GameState->GetProgress().PendingActions.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionGrowFoodTest, "DynastyOfEras.Game.GameMode.FreeAction.GrowSpendsFoodForPopulation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionGrowFoodTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Village = AddVillage(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	if (!TestTrue(TEXT("The active Player Builds a Settlement with Action Die 1"), BuildWithDie(Test, Village).IsActivated()))
	{
		return false;
	}
	DoE::Rules::FPlayerStock GiveFood;
	GiveFood.Resources.Food = 2 - StockOf(Player).Resources.Food;
	DoE::GAS::ApplyStockChange(*Player->GetAbilitySystemComponent(), GiveFood);
	const DoE::Rules::FPlayerStock Before = StockOf(Player);

	FDoEActionTargetData Grow = FreeAction(4);
	Grow.GrowFood = 2;
	TestTrue(TEXT("The Free Action Grows spending 2 Food"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Grow, Grow.MakeHandle()).IsActivated());
	TestEqual(TEXT("It gains 2 Population and 1 more for each Food"), StockOf(Player).Population, Before.Population + 4);
	TestEqual(TEXT("It pays the Food"), StockOf(Player).Resources.Food, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionNoneFromFarmTest, "DynastyOfEras.Game.GameMode.FreeAction.TileWithoutFreeActionPassesTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionNoneFromFarmTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();

	TestTrue(TEXT("The active Player Builds a Farm"), BuildWithDie(Test, FarmOf(Test)).IsActivated());
	TestFalse(TEXT("A tile without Free Actions passes the turn at once"), Test.Active() == Player);
	TestEqual(TEXT("No Free Action is left"), FreeActionsLeft(Test), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionAcquireTest, "DynastyOfEras.Game.GameMode.FreeAction.AcquireUsesChosenSector",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionAcquireTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Village = AddVillage(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const int32 Sector = FindFarmSector(Test);
	if (!TestTrue(TEXT("The Market offers a Farm"), Sector != INDEX_NONE))
	{
		return false;
	}
	BuildWithDie(Test, Village);

	FDoEActionTargetData Acquire = FreeAction(DoE::Rules::AdjustActionDie(Sector, 1));
	Acquire.MarketSector = Sector;
	Acquire.MarketTile = TEXT("Farm");
	TestEqual(TEXT("A Free Action cannot Acquire from a Sector other than its chosen value"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Acquire, Acquire.MakeHandle()).Rejection, EDoEActionRejection::SectorDoesNotMatchDie);

	Acquire.FreeActionValue = Sector;
	TestTrue(TEXT("A Free Action Acquires from the Sector of its chosen value"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Acquire, Acquire.MakeHandle()).IsActivated());
	TestEqual(TEXT("The Farm is in the Holding Area"), Player->GetHoldingArea().GetSlot(1), FName(TEXT("Farm")));
	TestFalse(TEXT("The turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionBonusLapNoAcquireTest, "DynastyOfEras.Game.GameMode.FreeAction.BonusLapFreeActionCannotAcquire",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionBonusLapNoAcquireTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Village = AddVillage(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	FDoEGameTestWorld::RollGoldenAge(Player);
	FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::BonusLap);
	// Lap 1 and Lap 2 for both Players.
	for (int32 Turn = 0; Turn < 4; ++Turn)
	{
		Test.GrowActive();
	}
	if (!TestTrue(TEXT("The Player who chose it takes the Bonus Lap turn"), Test.Active() == Player && Player->IsBonusLapTurn()))
	{
		return false;
	}
	if (!TestTrue(TEXT("The Bonus Lap turn Builds a Settlement with the new die"), BuildWithDie(Test, Village).IsActivated()))
	{
		return false;
	}
	TestEqual(TEXT("The Settlement gives a Free Action"), FreeActionsLeft(Test), 1);

	const int32 Sector = FindFarmSector(Test);
	if (!TestTrue(TEXT("The Market offers a Farm"), Sector != INDEX_NONE))
	{
		return false;
	}
	const int32 SectorTilesBefore = Test.GameState->GetMarketSector(Sector).Num();
	FDoEActionTargetData Acquire = FreeAction(Sector);
	Acquire.MarketSector = Sector;
	Acquire.MarketTile = TEXT("Farm");
	TestEqual(TEXT("A Bonus Lap Free Action cannot Acquire"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Acquire, Acquire.MakeHandle()).Rejection, EDoEActionRejection::NoAcquireInBonusLap);
	TestEqual(TEXT("The Market keeps its tiles"), Test.GameState->GetMarketSector(Sector).Num(), SectorTilesBefore);
	TestEqual(TEXT("The Holding Area stays empty"), Player->GetHoldingArea().GetSlot(1), FName());
	TestEqual(TEXT("The Free Action is kept"), FreeActionsLeft(Test), 1);
	TestTrue(TEXT("The turn stays"), Test.Active() == Player);

	const float PopulationBefore = PopulationOf(Player);
	TestTrue(TEXT("The same Free Action Grows"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Grow, FreeAction(4).MakeHandle()).IsActivated());
	TestEqual(TEXT("The Grow gains Population"), PopulationOf(Player), PopulationBefore + 2.f);
	TestEqual(TEXT("The Round ends after the Bonus Lap"), Test.GameState->GetProgress().Round, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionBuildTest, "DynastyOfEras.Game.GameMode.FreeAction.BuildUsesChosenValueAsTileValue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionBuildTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Village = AddVillage(Test);
	UDoETileDefinition* Farm = FarmOf(Test);
	Farm->BuildEffect.Food = 2;
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	BuildWithDie(Test, Village);
	Player->GetMutableHoldingArea().Add(Farm->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
	const float FoodBefore = FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetFoodAttribute());

	// (2, -1) touches only the Farm at (2, 0), Tile Value 1: values 6, 1 and 2 connect, 4 does not.
	const FHex Target(2, -1);
	TestEqual(TEXT("A Free Action Build follows the connection rule for its chosen value"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, WithBuild(FreeAction(4), Target).MakeHandle()).Rejection,
		EDoEActionRejection::NoConnectingNeighbor);
	TestTrue(TEXT("A Free Action Builds next to a tile its chosen value connects to"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, WithBuild(FreeAction(2), Target).MakeHandle()).IsActivated());

	const DoE::Rules::FPlacedTile* Built = Player->GetTerritory()->GetTile(Target);
	if (TestNotNull(TEXT("The Farm is on the Territory"), Built))
	{
		TestEqual(TEXT("Its Tile Value is the chosen value"), Built->TileValue.Get(0), 2);
	}
	TestEqual(TEXT("Its Build Effect resources are gained"), FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetFoodAttribute()),
		FoodBefore + 2.f);
	TestTrue(TEXT("The Leader moves onto it"), Player->GetTerritory()->GetLeaderHex() == Target);
	TestFalse(TEXT("Action Die 2 stays unused"), Test.HasTag(Player, DoE::Tags::State_ActionDie_2_Used));
	TestFalse(TEXT("The turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionTradeTest, "DynastyOfEras.Game.GameMode.FreeAction.TradeIsCappedByChosenValue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionTradeTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Village = AddVillage(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	DoE::Rules::FPlayerStock Food;
	Food.Resources.Food = 5;
	DoE::GAS::ApplyStockChange(*Player->GetAbilitySystemComponent(), Food);
	BuildWithDie(Test, Village);
	const float GoldBefore = FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetGoldAttribute());

	FDoEActionTargetData Trade = FreeAction(2);
	Trade.TradeFood = 3;
	TestEqual(TEXT("A Free Action Trades at most its chosen value in goods"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Trade, Trade.MakeHandle()).Rejection, EDoEActionRejection::TradeExceedsActionDie);
	Trade.FreeActionValue = 3;
	TestTrue(TEXT("Three goods trade with a chosen 3"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Trade, Trade.MakeHandle()).IsActivated());
	TestEqual(TEXT("They become Gold"), FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetGoldAttribute()), GoldBefore + 3.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionChainTest, "DynastyOfEras.Game.GameMode.FreeAction.SettlementBuiltByFreeActionChains",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionChainTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Village = AddVillage(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	BuildWithDie(Test, Village);

	// Opposite the first Settlement, three hexes from it and from the Capital, next to another Farm.
	const FHex SecondSettlement(-3, 0);
	FDoEGameTestWorld::Place(Player, FarmOf(Test), FHex(-2, 0));
	Player->GetMutableHoldingArea().Add(Village->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
	TestTrue(TEXT("The Free Action Builds a second Settlement"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, WithBuild(FreeAction(1), SecondSettlement).MakeHandle()).IsActivated());
	TestEqual(TEXT("Its Build Effect gives a new Free Action"), FreeActionsLeft(Test), 1);
	TestTrue(TEXT("The turn goes on"), Test.Active() == Player);
	TestTrue(TEXT("The Leader stands on the last tile Built"), Player->GetTerritory()->GetLeaderHex() == SecondSettlement);

	TestTrue(TEXT("The chained Free Action Grows"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Grow, FreeAction(6).MakeHandle()).IsActivated());
	TestFalse(TEXT("Then the turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionRejectionsTest, "DynastyOfEras.Game.GameMode.FreeAction.InvalidRequestsAreRejected",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionRejectionsTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Village = AddVillage(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const auto Request = [Player](const FGameplayTag& Event, const FDoEActionTargetData& Data)
	{
		return Player->HandleActionOnServer(Event, Data.MakeHandle()).Rejection;
	};

	TestEqual(TEXT("Without a Free Action a Free Action request is rejected"),
		Request(DoE::Tags::Event_Action_Grow, FreeAction(3)), EDoEActionRejection::NoFreeAction);
	TestFalse(TEXT("It uses no Action Die"), Test.HasTag(Player, DoE::Tags::State_ActionDie_1_Used));

	BuildWithDie(Test, Village);
	const float PopulationBefore = PopulationOf(Player);
	FDoEActionTargetData Adjusted = FreeAction(3);
	Adjusted.DieSteps = 1;
	TestEqual(TEXT("A value of 0 is rejected"), Request(DoE::Tags::Event_Action_Grow, FreeAction(0)), EDoEActionRejection::InvalidFreeActionValue);
	TestEqual(TEXT("A value of 7 is rejected"), Request(DoE::Tags::Event_Action_Grow, FreeAction(7)), EDoEActionRejection::InvalidFreeActionValue);
	TestEqual(TEXT("A die adjustment is rejected"), Request(DoE::Tags::Event_Action_Grow, Adjusted), EDoEActionRejection::FreeActionAdjusted);
	TestEqual(TEXT("An action that spends no Action Die cannot be a Free Action"),
		Request(DoE::Tags::Event_Action_DeclinePendingAction, FreeAction(3)), EDoEActionRejection::NotAFreeAction);

	TestEqual(TEXT("Rejected requests keep the Free Action"), FreeActionsLeft(Test), 1);
	TestTrue(TEXT("and the turn"), Test.Active() == Player);
	TestEqual(TEXT("and change no Population"), PopulationOf(Player), PopulationBefore);
	TestFalse(TEXT("and leave Action Die 2 unused"), Test.HasTag(Player, DoE::Tags::State_ActionDie_2_Used));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionWaitingPlayerTest, "DynastyOfEras.Game.GameMode.FreeAction.WaitingPlayerCannotUseOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionWaitingPlayerTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Village = AddVillage(Test);
	Test.StartGame();
	ADoEPlayerState* Waiting = Test.Waiting();
	BuildWithDie(Test, Village);

	TestEqual(TEXT("The Free Action belongs to the active Player: a waiting Player's request is rejected"),
		Waiting->HandleActionOnServer(DoE::Tags::Event_Action_Grow, FreeAction(3).MakeHandle()).Rejection, EDoEActionRejection::TurnNotActive);
	TestEqual(TEXT("The active Player keeps it"), FreeActionsLeft(Test), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionTimeoutTest, "DynastyOfEras.Game.GameMode.FreeAction.TimeoutDiscardsFreeActionWithoutGrow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionTimeoutTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Village = AddVillage(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	BuildWithDie(Test, Village);
	const float PopulationBefore = PopulationOf(Player);

	Test.AdvanceTimers(0.f);
	Test.AdvanceTimers(Test.GameMode->ActionTimeLimitSeconds + 1.f);
	TestFalse(TEXT("When the Free Action's time runs out the turn passes"), Test.Active() == Player);
	TestEqual(TEXT("The lost Free Action is not turned into a Grow"), PopulationOf(Player), PopulationBefore);
	TestFalse(TEXT("Action Die 2 stays unused"), Test.HasTag(Player, DoE::Tags::State_ActionDie_2_Used));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionTwoTimeoutsTest, "DynastyOfEras.Game.GameMode.FreeAction.TwoTimeoutsDiscardBothFreeActions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionTwoTimeoutsTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Village = AddVillage(Test, 2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	if (!TestTrue(TEXT("The active Player Builds a Settlement with two Free Actions"), BuildWithDie(Test, Village).IsActivated()))
	{
		return false;
	}
	const DoE::Rules::FPlayerStock StockBefore = StockOf(Player);

	Test.AdvanceTimers(0.f);
	Test.AdvanceTimers(Test.GameMode->ActionTimeLimitSeconds + 1.f);
	TestTrue(TEXT("After the first timeout the turn goes on"), Test.Active() == Player);
	TestEqual(TEXT("One Free Action is left"), FreeActionsLeft(Test), 1);

	Test.AdvanceTimers(Test.GameMode->ActionTimeLimitSeconds + 1.f);
	TestFalse(TEXT("After the second timeout the turn passes"), Test.Active() == Player);
	TestEqual(TEXT("No Free Action is left"), FreeActionsLeft(Test), 0);
	TestTrue(TEXT("Neither timeout Grows or changes resources"), StockOf(Player) == StockBefore);
	TestFalse(TEXT("Action Die 2 stays unused"), Test.HasTag(Player, DoE::Tags::State_ActionDie_2_Used));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionDeclineTest, "DynastyOfEras.Game.GameMode.FreeAction.DeclineDiscardsOneFreeAction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionDeclineTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Village = AddVillage(Test, 2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	if (!TestTrue(TEXT("The active Player Builds a Settlement with two Free Actions"), BuildWithDie(Test, Village).IsActivated()))
	{
		return false;
	}
	const DoE::Rules::FPlayerStock StockBefore = StockOf(Player);

	FDoEActionTargetData Adjusted;
	Adjusted.DieSteps = 1;
	TestEqual(TEXT("A decline with a die adjustment is rejected"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_DeclinePendingAction, Adjusted.MakeHandle()).Rejection,
		EDoEActionRejection::InvalidDieAdjustment);
	TestEqual(TEXT("and keeps both Free Actions"), FreeActionsLeft(Test), 2);

	TestTrue(TEXT("The Player declines a Free Action"), Decline(Player).IsActivated());
	TestEqual(TEXT("One Free Action is left"), FreeActionsLeft(Test), 1);
	TestTrue(TEXT("The turn goes on while one is left"), Test.Active() == Player);

	TestTrue(TEXT("The Player declines the last Free Action"), Decline(Player).IsActivated());
	TestFalse(TEXT("Declining the last Free Action passes the turn"), Test.Active() == Player);
	TestEqual(TEXT("No Free Action is left"), FreeActionsLeft(Test), 0);
	TestTrue(TEXT("Declining changes no Population or resources"), StockOf(Player) == StockBefore);
	TestFalse(TEXT("Action Die 2 stays unused"), Test.HasTag(Player, DoE::Tags::State_ActionDie_2_Used));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionDeclineWithoutFreeActionTest, "DynastyOfEras.Game.GameMode.FreeAction.DeclineWithoutFreeActionIsRejected",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionDeclineWithoutFreeActionTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const DoE::Rules::FPlayerStock StockBefore = StockOf(Player);

	TestEqual(TEXT("Without a Free Action a decline is rejected"), Decline(Player).Rejection, EDoEActionRejection::NoFreeAction);
	TestTrue(TEXT("The turn stays"), Test.Active() == Player);
	TestFalse(TEXT("Action Die 1 stays unused"), Test.HasTag(Player, DoE::Tags::State_ActionDie_1_Used));
	TestTrue(TEXT("Population and resources are unchanged"), StockOf(Player) == StockBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionNegativeRefusesStartTest, "DynastyOfEras.Game.GameMode.FreeAction.NegativeFreeActionsRefuseStart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionNegativeRefusesStartTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	AddVillage(Test)->FreeActions = -1;
	TestFalse(TEXT("A tile with negative Free Actions refuses the start"), Test.StartGame());
	TestEqual(TEXT("Nothing is in progress"), Test.GameState->GetProgress().Phase, EDoEGamePhase::WaitingToStart);
	return true;
}

#endif
