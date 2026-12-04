#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** Gives the Player exactly Food Food, after taking any Golden Age rolled by chance as Gold (it would hold every action back). */
	void GrowSetUp(ADoEPlayerState* Player, int32 Food)
	{
		FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
		UAbilitySystemComponent& Asc = *Player->GetAbilitySystemComponent();
		DoE::Rules::FPlayerStock Change;
		Change.Resources.Food = Food - DoE::GAS::GetStock(Asc).Resources.Food;
		DoE::GAS::ApplyStockChange(Asc, Change);
	}

	/** A Grow paid by Action Die 1 that spends Food Food. */
	FDoEActionTargetData GrowWithFood(int32 Food)
	{
		FDoEActionTargetData Request = FDoEGameTestWorld::Die(1);
		Request.GrowFood = static_cast<uint8>(Food);
		return Request;
	}

	FDoEActionResult Grow(ADoEPlayerState* Player, const FDoEActionTargetData& Request)
	{
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Grow, Request.MakeHandle());
	}

	DoE::Rules::FPlayerStock GrowStockOf(const ADoEPlayerState* Player)
	{
		return DoE::GAS::GetStock(*Player->GetAbilitySystemComponent());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGrowSpendsFoodTest, "DynastyOfEras.Game.Grow.EachFoodSpentGainsOneMorePopulation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGrowSpendsFoodTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	GrowSetUp(First, 3);
	const DoE::Rules::FPlayerStock Before = GrowStockOf(First);

	if (!TestTrue(TEXT("A Grow spending 2 Food goes ahead"), Grow(First, GrowWithFood(2)).IsActivated()))
	{
		return false;
	}
	const DoE::Rules::FPlayerStock After = GrowStockOf(First);
	TestEqual(TEXT("It gains 2 Population and 1 more for each Food"), After.Population, Before.Population + 4);
	TestEqual(TEXT("It pays the 2 Food"), After.Resources.Food, 1);
	TestEqual(TEXT("Nothing else changes"), After.Resources.Gold, Before.Resources.Gold);

	ADoEPlayerState* Second = Test.Active();
	GrowSetUp(Second, 1);
	const int32 SecondPopulation = GrowStockOf(Second).Population;
	TestTrue(TEXT("A Grow spending 1 Food goes ahead"), Grow(Second, GrowWithFood(1)).IsActivated());
	TestEqual(TEXT("It gains 3 Population"), GrowStockOf(Second).Population, SecondPopulation + 3);
	TestEqual(TEXT("It pays the Food"), GrowStockOf(Second).Resources.Food, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGrowWithoutFoodTest, "DynastyOfEras.Game.Grow.SpendingNoFoodGainsTheFixedPopulation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGrowWithoutFoodTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	GrowSetUp(First, 2);
	const DoE::Rules::FPlayerStock Before = GrowStockOf(First);
	TestTrue(TEXT("A Grow spending no Food goes ahead"), Grow(First, GrowWithFood(0)).IsActivated());
	TestEqual(TEXT("It gains 2 Population"), GrowStockOf(First).Population, Before.Population + 2);
	TestEqual(TEXT("It keeps the Food"), GrowStockOf(First).Resources.Food, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGrowRefusesFoodTest, "DynastyOfEras.Game.Grow.RefusesMoreFoodThanAllowedOrHeld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGrowRefusesFoodTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	GrowSetUp(First, 5);
	const DoE::Rules::FPlayerStock Before = GrowStockOf(First);

	TestEqual(TEXT("3 Food is more than a Grow may spend"), Grow(First, GrowWithFood(3)).Rejection, EDoEActionRejection::InvalidGrowFood);
	GrowSetUp(First, 1);
	TestEqual(TEXT("2 Food is more than the Player holds"), Grow(First, GrowWithFood(2)).Rejection, EDoEActionRejection::CannotAfford);
	TestEqual(TEXT("No Population is gained"), GrowStockOf(First).Population, Before.Population);
	TestEqual(TEXT("No Food is paid"), GrowStockOf(First).Resources.Food, 1);
	TestFalse(TEXT("Action Die 1 stays unused"), FDoEGameTestWorld::HasTag(First, DoE::Tags::State_ActionDie_1_Used));
	TestTrue(TEXT("The turn stays"), Test.Active() == First);
	return true;
}

#endif
