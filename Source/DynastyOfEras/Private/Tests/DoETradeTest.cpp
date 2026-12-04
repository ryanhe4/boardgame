#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** Gives the Player these goods on top of what they hold, and Action Die 1 the value Die1. */
	void TradeSetUp(ADoEPlayerState* Player, int32 Die1, int32 Food, int32 Materials, int32 Luxuries)
	{
		// A Golden Age rolled by chance would hold every action back.
		FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
		UAbilitySystemComponent& Asc = *Player->GetAbilitySystemComponent();
		DoE::Rules::FPlayerStock Goods;
		Goods.Resources.Food = Food;
		Goods.Resources.Materials = Materials;
		Goods.Resources.Luxuries = Luxuries;
		DoE::GAS::ApplyStockChange(Asc, Goods);
		DoE::GAS::SetActionDie(Asc, 1, Die1);
	}

	DoE::Rules::FPlayerStock TradeStockOf(const ADoEPlayerState* Player)
	{
		return DoE::GAS::GetStock(*Player->GetAbilitySystemComponent());
	}

	/** Every Player's Victory Points once a seeded 2-Player game is timed out to its end, after Prepare changed each Player. */
	TArray<float> VictoryPointsAtGameEnd(TFunctionRef<void(ADoEPlayerState*)> Prepare)
	{
		FDoEGameTestWorld Test(2);
		Test.StartGame();
		for (APlayerState* Player : Test.GameState->PlayerArray)
		{
			Prepare(Cast<ADoEPlayerState>(Player));
		}
		Test.PlayToGameEnd();
		TArray<float> Points;
		for (APlayerState* Player : Test.GameState->PlayerArray)
		{
			Points.Add(FDoEGameTestWorld::Attribute(Cast<ADoEPlayerState>(Player), UDoEAttributeSet::GetVictoryPointsAttribute()));
		}
		return Points;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETradeIntoGoldTest, "DynastyOfEras.Game.Trade.ConvertsGoodsIntoGoldOneForOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETradeIntoGoldTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	TradeSetUp(Player, 4, 1, 1, 2);
	const DoE::Rules::FPlayerStock Before = TradeStockOf(Player);

	FDoEActionTargetData Trade = FDoEGameTestWorld::Die(1);
	Trade.TradeFood = 1;
	Trade.TradeMaterials = 1;
	Trade.TradeLuxuries = 2;
	TestTrue(TEXT("Four goods trade with a 4"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Trade, Trade.MakeHandle()).IsActivated());

	const DoE::Rules::FPlayerStock After = TradeStockOf(Player);
	TestEqual(TEXT("The Food is paid"), After.Resources.Food, Before.Resources.Food - 1);
	TestEqual(TEXT("The Materials are paid"), After.Resources.Materials, Before.Resources.Materials - 1);
	TestEqual(TEXT("The Luxuries are paid"), After.Resources.Luxuries, Before.Resources.Luxuries - 2);
	TestEqual(TEXT("Four goods become 4 Gold"), After.Resources.Gold, Before.Resources.Gold + 4);
	TestEqual(TEXT("A Trade gains no Victory Points"), After.VictoryPoints, Before.VictoryPoints);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETradeGoodsScoreNothingTest, "DynastyOfEras.Game.Trade.GoodsLeftAtGameEndScoreNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETradeGoodsScoreNothingTest::RunTest(const FString& Parameters)
{
	// The same seeded game played the same way, once with plenty of goods left in every Player's stock.
	const TArray<float> Plain = VictoryPointsAtGameEnd([](ADoEPlayerState*) {});
	const TArray<float> WithGoods = VictoryPointsAtGameEnd([](ADoEPlayerState* Player)
	{
		DoE::Rules::FPlayerStock Goods;
		Goods.Resources.Food = 6;
		Goods.Resources.Materials = 6;
		Goods.Resources.Luxuries = 6;
		DoE::GAS::ApplyStockChange(*Player->GetAbilitySystemComponent(), Goods);
	});
	TestTrue(TEXT("Leftover Food, Materials and Luxuries add no Victory Points"), Plain == WithGoods);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETradeGoldScoresTest, "DynastyOfEras.Game.Trade.GoldLeftAtGameEndScores",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETradeGoldScoresTest::RunTest(const FString& Parameters)
{
	// The standard test scoring turns every 3 leftover Gold into 1 Victory Point.
	const TArray<float> Plain = VictoryPointsAtGameEnd([](ADoEPlayerState*) {});
	const TArray<float> WithGold = VictoryPointsAtGameEnd([](ADoEPlayerState* Player) { FDoEGameTestWorld::GiveGold(Player, 6); });
	if (TestEqual(TEXT("Both games have two Players"), WithGold.Num(), Plain.Num()))
	{
		for (int32 Index = 0; Index < Plain.Num(); ++Index)
		{
			TestEqual(TEXT("6 more leftover Gold score 2 more Victory Points"), WithGold[Index], Plain[Index] + 2.f);
		}
	}
	return true;
}

#endif
