#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/Count.h"
#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"
#include "Rules/DoEWares.h"

using DoE::Rules::FWare;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	const FWare Ware3A{ TEXT("Ware3A"), 3 };
	const FWare Ware5A{ TEXT("Ware5A"), 5 };

	/** A Building type whose Build Effect is a limited Sell. Call before StartGame. */
	UDoETileDefinition* AddGranary(const FDoEGameTestWorld& Test)
	{
		UDoETileDefinition* Granary = Test.AddTile(TEXT("Granary"), EDoETileCategory::Building);
		Granary->LimitedSells = 1;
		return Granary;
	}

	/** Gives the Player exactly these Wares, in slot order. */
	void GiveWares(ADoEPlayerState* Player, TConstArrayView<FWare> Wares)
	{
		Player->GetMutableStockpile() = DoE::Rules::FStockpile();
		Player->GetMutableStockpile().Take(Wares);
		Player->PublishPlayerMirrors();
	}

	/** A limited Sell of every Ware of Kind: no Action Die pays for it. */
	FDoEActionTargetData LimitedSell(FName Kind)
	{
		FDoEActionTargetData Request;
		Request.bLimitedAction = true;
		Request.SoldWareKind = Kind;
		return Request;
	}

	FDoEActionResult Sell(ADoEPlayerState* Player, const FDoEActionTargetData& Request)
	{
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Sell, Request.MakeHandle());
	}

	DoE::Rules::FPlayerStock StockOf(const ADoEPlayerState* Player)
	{
		return DoE::GAS::GetStock(*Player->GetAbilitySystemComponent());
	}

	int32 LimitedSellsLeft(const FDoEGameTestWorld& Test)
	{
		return Algo::CountIf(Test.GameState->GetProgress().PendingActions,
			[](const FDoEPendingAction& Action) { return Action.Kind == EDoEPendingActionKind::LimitedSell; });
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedSellAnyNumberTest, "DynastyOfEras.Game.GameMode.LimitedSell.SellsEveryWareOfAKindWhateverItsNumber",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedSellAnyNumberTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->GameRules->SellVictoryPointsTwoPlayers = 3;
	const UDoETileDefinition* Granary = AddGranary(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	GiveWares(Player, { Ware3A, Ware3A, Ware5A });

	if (!TestTrue(TEXT("Building the Granary goes through"), Test.BuildNextToCapital(Granary).IsActivated()))
	{
		return false;
	}
	TestEqual(TEXT("It leaves a limited Sell waiting"), LimitedSellsLeft(Test), 1);
	TestTrue(TEXT("and the turn stays with the Player"), Test.Active() == Player);
	const DoE::Rules::FPlayerStock Before = StockOf(Player);

	// Action Die 2 shows whatever it rolled; the limited Sell ignores every die.
	if (!TestTrue(TEXT("The limited Sell sells the number 3 kind"), Sell(Player, LimitedSell(Ware3A.Type)).IsActivated()))
	{
		return false;
	}
	TestTrue(TEXT("Every Ware3A is gone"), !Player->GetStockpile().FindNumberOfKind(Ware3A.Type).IsSet());
	TestTrue(TEXT("and the Ware5A stays"), Player->GetStockpile().FindNumberOfKind(Ware5A.Type).IsSet());
	const DoE::Rules::FPlayerStock After = StockOf(Player);
	TestEqual(TEXT("2 Wares at 3 Victory Points each"), After.VictoryPoints, Before.VictoryPoints + 6);
	TestEqual(TEXT("and 1 Gold for the Sell"), After.Resources.Gold, Before.Resources.Gold + 1);
	TestFalse(TEXT("Action Die 2 is not spent"), FDoEGameTestWorld::HasTag(Player, DoE::Tags::State_ActionDie_2_Used));
	TestEqual(TEXT("The limited Sell is used up"), LimitedSellsLeft(Test), 0);
	TestFalse(TEXT("and the turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedSellPassiveTest, "DynastyOfEras.Game.GameMode.LimitedSell.SellBonusPassiveAndTallyApply",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedSellPassiveTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Granary = AddGranary(Test);
	UDoETileDefinition* PrintingPress = Test.AddTile(TEXT("PrintingPress"), EDoETileCategory::Building);
	PrintingPress->Passive.Kind = EDoEPassiveKind::ActionBonus;
	PrintingPress->Passive.BonusAction = EDoEBonusAction::Sell;
	PrintingPress->Passive.BonusResources.Gold = 1;
	if (!TestTrue(TEXT("The game starts with a Sell bonus Passive"), Test.StartGame()))
	{
		return false;
	}
	ADoEPlayerState* Player = Test.Active();
	FDoEGameTestWorld::Place(Player, PrintingPress, DoE::Rules::FHex(-1, 0));
	GiveWares(Player, { Ware5A, Ware5A, Ware5A });
	if (!TestTrue(TEXT("Building the Granary goes through"), Test.BuildNextToCapital(Granary).IsActivated()))
	{
		return false;
	}
	const int32 GoldBefore = StockOf(Player).Resources.Gold;

	if (!TestTrue(TEXT("The limited Sell goes through"), Sell(Player, LimitedSell(Ware5A.Type)).IsActivated()))
	{
		return false;
	}
	TestEqual(TEXT("1 Gold for the Sell and 1 more from the Printing Press"), StockOf(Player).Resources.Gold - GoldBefore, 2);
	TestEqual(TEXT("Three Wares are tallied as Sold"), Player->GetSoldWares(), 3);
	TestTrue(TEXT("of one kind"), Player->GetSoldWareKinds() == TArray<FName>{ Ware5A.Type });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedSellNoWaresTest, "DynastyOfEras.Game.GameMode.LimitedSell.LostWithoutWaresAndTheTurnGoesOn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedSellNoWaresTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Granary = AddGranary(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	GiveWares(Player, {});

	if (!TestTrue(TEXT("Building the Granary with an empty Stockpile goes through"), Test.BuildNextToCapital(Granary).IsActivated()))
	{
		return false;
	}
	TestEqual(TEXT("No limited Sell is left waiting"), LimitedSellsLeft(Test), 0);
	TestFalse(TEXT("so the turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedSellDeclineTest, "DynastyOfEras.Game.GameMode.LimitedSell.DeclineDiscardsItAndKeepsTheWares",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedSellDeclineTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Granary = AddGranary(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	GiveWares(Player, { Ware3A });
	if (!TestTrue(TEXT("Building the Granary leaves a limited Sell"), Test.BuildNextToCapital(Granary).IsActivated() && LimitedSellsLeft(Test) == 1))
	{
		return false;
	}
	FDoEActionTargetData DeclineFreeAction;
	TestEqual(TEXT("A decline of a Free Action finds none"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_DeclineFreeAction, DeclineFreeAction.MakeHandle()).Rejection,
		EDoEActionRejection::NoFreeAction);

	FDoEActionTargetData Decline;
	Decline.DeclinedAction = EDoEPendingActionKind::LimitedSell;
	TestTrue(TEXT("The Player declines the limited Sell"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_DeclineFreeAction, Decline.MakeHandle()).IsActivated());
	TestEqual(TEXT("It is gone"), LimitedSellsLeft(Test), 0);
	TestEqual(TEXT("the Ware stays"), Player->GetStockpile().CountOfKind(Ware3A.Type), 1);
	TestFalse(TEXT("and the turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedSellTimeoutTest, "DynastyOfEras.Game.GameMode.LimitedSell.TimeoutDiscardsItWithoutGrow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedSellTimeoutTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Granary = AddGranary(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	GiveWares(Player, { Ware3A });
	if (!TestTrue(TEXT("Building the Granary leaves a limited Sell"), Test.BuildNextToCapital(Granary).IsActivated() && LimitedSellsLeft(Test) == 1))
	{
		return false;
	}
	const DoE::Rules::FPlayerStock Before = StockOf(Player);

	Test.TimeOutActive();

	TestEqual(TEXT("The limited Sell is lost"), LimitedSellsLeft(Test), 0);
	TestEqual(TEXT("Nothing was Sold"), Player->GetStockpile().CountOfKind(Ware3A.Type), 1);
	TestTrue(TEXT("and nothing was gained: no Grow either"), StockOf(Player) == Before);
	TestFalse(TEXT("Action Die 2 is not spent"), FDoEGameTestWorld::HasTag(Player, DoE::Tags::State_ActionDie_2_Used));
	TestFalse(TEXT("The turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedSellRefusedTest, "DynastyOfEras.Game.GameMode.LimitedSell.InvalidRequestsAreRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedSellRefusedTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Granary = AddGranary(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	GiveWares(Player, { Ware3A });
	FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
	TestEqual(TEXT("Without a limited Sell waiting, one is refused"), Sell(Player, LimitedSell(Ware3A.Type)).Rejection,
		EDoEActionRejection::NoLimitedAction);
	if (!TestTrue(TEXT("Building the Granary leaves a limited Sell"), Test.BuildNextToCapital(Granary).IsActivated() && LimitedSellsLeft(Test) == 1))
	{
		return false;
	}
	const DoE::Rules::FPlayerStock Before = StockOf(Player);

	TestEqual(TEXT("A kind not held is refused"), Sell(Player, LimitedSell(Ware5A.Type)).Rejection, EDoEActionRejection::InvalidSoldWareKind);
	TestEqual(TEXT("No kind named is refused"), Sell(Player, LimitedSell(NAME_None)).Rejection, EDoEActionRejection::InvalidSoldWareKind);
	FDoEActionTargetData Adjusted = LimitedSell(Ware3A.Type);
	Adjusted.DieSteps = 1;
	TestEqual(TEXT("A die adjustment is refused"), Sell(Player, Adjusted).Rejection, EDoEActionRejection::InvalidDieAdjustment);
	FDoEActionTargetData AlsoFree = LimitedSell(Ware3A.Type);
	AlsoFree.bFreeAction = true;
	AlsoFree.FreeActionValue = 3;
	TestEqual(TEXT("A request naming a Free Action too is refused"), Sell(Player, AlsoFree).Rejection, EDoEActionRejection::NotALimitedAction);
	FDoEActionTargetData FreeSell;
	FreeSell.bFreeAction = true;
	FreeSell.FreeActionValue = 3;
	FreeSell.SoldWareKind = Ware3A.Type;
	TestEqual(TEXT("A Free Action still cannot Sell"), Sell(Player, FreeSell).Rejection, EDoEActionRejection::NoSellAsFreeAction);
	FDoEActionTargetData LimitedGrow;
	LimitedGrow.bLimitedAction = true;
	TestEqual(TEXT("The limited Sell cannot pay for a Grow"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Grow, LimitedGrow.MakeHandle()).Rejection, EDoEActionRejection::NotALimitedAction);

	TestEqual(TEXT("The limited Sell is still waiting"), LimitedSellsLeft(Test), 1);
	TestEqual(TEXT("the Ware is still held"), Player->GetStockpile().CountOfKind(Ware3A.Type), 1);
	TestTrue(TEXT("and nothing was gained"), StockOf(Player) == Before);
	return true;
}

#endif
