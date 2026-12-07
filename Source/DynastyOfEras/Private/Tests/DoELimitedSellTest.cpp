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

#endif
