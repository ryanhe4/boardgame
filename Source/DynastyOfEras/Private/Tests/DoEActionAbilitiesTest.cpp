#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEActionTestWorld.h"
#include "DoETestActionHost.h"
#include "GAS/DoEActionAbilities.h"
#include "GAS/DoEActionTargetData.h"

using namespace DoE::Rules;
using DoE::Test::FDoEActionTestWorld;

namespace
{
	/** A test world whose Player holds the real action Abilities, a Plains Territory, a test host and an active turn. */
	struct FActionsTest
	{
		FActionsTest()
			: World(DoE::GAS::GetActionAbilityClasses())
		{
			Host = NewObject<UDoETestActionHost>();
			Host->AddToRoot();
			Player().SetActionHost(Host);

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
			Player().InitTerritory(Map);
			World.StartTurn();
		}

		~FActionsTest()
		{
			Host->RemoveFromRoot();
		}

		ADoEPlayerState& Player() const { return *World.PlayerState; }

		void Roll(int32 Die1, int32 Die2) const
		{
			FActionDiceRoll Roll;
			Roll[0] = Die1;
			Roll[1] = Die2;
			Player().ApplyActionDiceRoll(Roll);
		}

		FDoEActionResult Act(const FGameplayTag& Event, const FDoEActionTargetData& Data) const
		{
			return Player().HandleActionOnServer(Event, Data.MakeHandle());
		}

		float Get(const FGameplayAttribute& Attribute) const { return World.Attribute(Attribute); }
		void Set(const FGameplayAttribute& Attribute, float Value) const { World.SetAttribute(Attribute, Value); }

		FDoEActionTestWorld World;
		UDoETestActionHost* Host = nullptr;
	};

	FDoEActionTargetData Die(int32 DieIndex)
	{
		FDoEActionTargetData Data;
		Data.ActionDie = DieIndex;
		return Data;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGrowAbilityTest, "DynastyOfEras.GAS.Actions.Grow.GainsPopulationAndSpendsDie",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGrowAbilityTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	Test.Roll(3, 5);

	const FDoEActionResult Result = Test.Act(DoE::Tags::Event_Action_Grow, Die(2));
	TestTrue(TEXT("Grow succeeds"), Result.IsActivated());
	TestEqual(TEXT("Grow gains 2 Population"), Test.Get(UDoEAttributeSet::GetPopulationAttribute()), 2.f);
	TestTrue(TEXT("Grow spends Action Die 2"), Test.World.HasTag(DoE::Tags::State_ActionDie_2_Used));
	TestFalse(TEXT("Action Die 1 stays free"), Test.World.HasTag(DoE::Tags::State_ActionDie_1_Used));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionDieChecksTest, "DynastyOfEras.GAS.Actions.ActionDie.RejectsUsedOrInvalidDie",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionDieChecksTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	Test.Roll(3, 5);
	Test.Act(DoE::Tags::Event_Action_Grow, Die(1));

	const FDoEActionResult Again = Test.Act(DoE::Tags::Event_Action_Grow, Die(1));
	TestEqual(TEXT("A used Action Die is rejected"), Again.Rejection, EDoEActionRejection::ActionDieUsed);
	TestEqual(TEXT("The rejected Grow gains nothing"), Test.Get(UDoEAttributeSet::GetPopulationAttribute()), 2.f);

	TestEqual(TEXT("Die 0 is rejected"), Test.Act(DoE::Tags::Event_Action_Grow, Die(0)).Rejection, EDoEActionRejection::InvalidActionDie);
	TestEqual(TEXT("Die 3 is rejected"), Test.Act(DoE::Tags::Event_Action_Grow, Die(3)).Rejection, EDoEActionRejection::InvalidActionDie);
	TestEqual(TEXT("An action without target data is rejected"),
		Test.Player().HandleActionOnServer(DoE::Tags::Event_Action_Grow).Rejection, EDoEActionRejection::MissingActionData);
	TestFalse(TEXT("Rejections spend no Action Die"), Test.World.HasTag(DoE::Tags::State_ActionDie_2_Used));

	TestTrue(TEXT("The other Action Die still works"), Test.Act(DoE::Tags::Event_Action_Grow, Die(2)).IsActivated());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionDieNotGivenTest, "DynastyOfEras.GAS.Actions.ActionDie.RejectsRequestWithoutDie",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionDieNotGivenTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	Test.Roll(3, 5);

	const FDoEActionResult Result = Test.Act(DoE::Tags::Event_Action_Grow, FDoEActionTargetData());
	TestEqual(TEXT("A request that names no Action Die is rejected"), Result.Rejection, EDoEActionRejection::InvalidActionDie);
	TestEqual(TEXT("It gains nothing"), Test.Get(UDoEAttributeSet::GetPopulationAttribute()), 0.f);
	TestFalse(TEXT("It spends no Action Die 1"), Test.World.HasTag(DoE::Tags::State_ActionDie_1_Used));
	TestFalse(TEXT("It spends no Action Die 2"), Test.World.HasTag(DoE::Tags::State_ActionDie_2_Used));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEAcquireAbilityTest, "DynastyOfEras.GAS.Actions.Acquire.TakesTileFromMatchingSector",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEAcquireAbilityTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	Test.Host->Market[3] = { TEXT("Farm"), TEXT("Mine") };
	Test.Roll(4, 2);

	FDoEActionTargetData Wrong = Die(2);
	Wrong.MarketSector = 4;
	Wrong.MarketTile = TEXT("Mine");
	TestEqual(TEXT("A Sector not matching the die is rejected"), Test.Act(DoE::Tags::Event_Action_Acquire, Wrong).Rejection,
		EDoEActionRejection::SectorDoesNotMatchDie);
	TestEqual(TEXT("The rejected Acquire leaves the Market"), Test.Host->Market[3].Num(), 2);

	FDoEActionTargetData Request = Die(1);
	Request.MarketSector = 4;
	Request.MarketTile = TEXT("Mine");
	TestTrue(TEXT("Acquire from the Sector matching the die succeeds"), Test.Act(DoE::Tags::Event_Action_Acquire, Request).IsActivated());
	TestEqual(TEXT("The tile goes into Holding Area slot 1"), Test.Player().GetHoldingArea().GetSlot(1), FName(TEXT("Mine")));
	TestEqual(TEXT("The tile leaves the Market"), Test.Host->Market[3], TArray<FName>{ TEXT("Farm") });
	TestTrue(TEXT("Acquire spends Action Die 1"), Test.World.HasTag(DoE::Tags::State_ActionDie_1_Used));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEAcquireGreatPersonAbilityTest, "DynastyOfEras.GAS.Actions.Acquire.RejectsGreatPerson",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEAcquireGreatPersonAbilityTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	Test.Host->AddTile(TEXT("Scientist"), EDoETileCategory::GreatPerson);
	Test.Host->Market[2] = { TEXT("Scientist") };
	Test.Roll(3, 5);

	FDoEActionTargetData Request = Die(1);
	Request.MarketSector = 3;
	Request.MarketTile = TEXT("Scientist");
	TestEqual(TEXT("Acquiring a Great Person is rejected"), Test.Act(DoE::Tags::Event_Action_Acquire, Request).Rejection,
		EDoEActionRejection::TileNotAcquirable);
	TestEqual(TEXT("The Great Person stays in the Market"), Test.Host->Market[2].Num(), 1);
	TestEqual(TEXT("The Holding Area stays empty"), Test.Player().GetHoldingArea().GetSlot(1), FName());
	TestFalse(TEXT("No Action Die is spent"), Test.World.HasTag(DoE::Tags::State_ActionDie_1_Used));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEAcquireAdjustedTest, "DynastyOfEras.GAS.Actions.Acquire.AdjustedDiePaysPopulation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEAcquireAdjustedTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	Test.Host->Market[0] = { TEXT("Farm") };
	Test.Host->Market[1] = { TEXT("Farm") };
	Test.Roll(6, 3);
	Test.Set(UDoEAttributeSet::GetPopulationAttribute(), 1.f);
	Test.Set(UDoEAttributeSet::GetGoldAttribute(), 5.f);

	// 6 up one wraps to 1, paid with Population.
	FDoEActionTargetData Request = Die(1);
	Request.DieSteps = 1;
	Request.MarketSector = 1;
	Request.MarketTile = TEXT("Farm");
	TestTrue(TEXT("A 6 adjusted up one takes from Sector 1"), Test.Act(DoE::Tags::Event_Action_Acquire, Request).IsActivated());
	TestEqual(TEXT("The step costs 1 Population"), Test.Get(UDoEAttributeSet::GetPopulationAttribute()), 0.f);
	TestEqual(TEXT("Action Die 1 now shows 1"), Test.Get(UDoEAttributeSet::GetActionDie1Attribute()), 1.f);

	// 3 down one to 2: 1 Population needed, none left. Gold does not pay for a step.
	FDoEActionTargetData Unaffordable = Die(2);
	Unaffordable.DieSteps = -1;
	Unaffordable.MarketSector = 2;
	Unaffordable.MarketTile = TEXT("Farm");
	TestEqual(TEXT("A step the Player cannot pay for is rejected"), Test.Act(DoE::Tags::Event_Action_Acquire, Unaffordable).Rejection,
		EDoEActionRejection::CannotAfford);
	TestEqual(TEXT("The rejected adjustment leaves the die"), Test.Get(UDoEAttributeSet::GetActionDie2Attribute()), 3.f);
	TestEqual(TEXT("The rejected adjustment leaves the Population"), Test.Get(UDoEAttributeSet::GetPopulationAttribute()), 0.f);
	TestEqual(TEXT("The rejected adjustment leaves the Gold"), Test.Get(UDoEAttributeSet::GetGoldAttribute()), 5.f);
	TestFalse(TEXT("The rejected adjustment spends no die"), Test.World.HasTag(DoE::Tags::State_ActionDie_2_Used));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEAcquireFullAbilityTest, "DynastyOfEras.GAS.Actions.Acquire.FullHoldingAreaNeedsDiscard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEAcquireFullAbilityTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	Test.Host->Market[4] = { TEXT("Port") };
	Test.Roll(5, 3);
	FHoldingArea& Holding = Test.Player().GetMutableHoldingArea();
	Holding.Add(TEXT("Farm"), FRuleModifiers().HoldingAreaSlots);
	Holding.Add(TEXT("Mine"), FRuleModifiers().HoldingAreaSlots);
	Holding.Add(TEXT("Temple"), FRuleModifiers().HoldingAreaSlots);

	FDoEActionTargetData Request = Die(1);
	Request.MarketSector = 5;
	Request.MarketTile = TEXT("Port");
	TestEqual(TEXT("A full Holding Area without a discard is rejected"), Test.Act(DoE::Tags::Event_Action_Acquire, Request).Rejection,
		EDoEActionRejection::HoldingAreaFull);

	Request.HoldingAreaSlot = 3;
	TestTrue(TEXT("Discarding slot 3 makes room"), Test.Act(DoE::Tags::Event_Action_Acquire, Request).IsActivated());
	TestEqual(TEXT("The new tile replaces the discarded one"), Test.Player().GetHoldingArea().GetSlot(3), FName(TEXT("Port")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBuildAbilityTest, "DynastyOfEras.GAS.Actions.Build.PlacesTileWithDieValue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBuildAbilityTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	UDoETileDefinition& Temple = Test.Host->AddTile(TEXT("Temple"), EDoETileCategory::Building);
	Temple.Military = 1;
	Temple.Cost.Materials = 3;
	Temple.OnBuildEffects.Add(UDoETestGoldEffect::StaticClass());
	Test.Player().GetMutableHoldingArea().Add(TEXT("Temple"), FRuleModifiers().HoldingAreaSlots);
	Test.Set(UDoEAttributeSet::GetMaterialsAttribute(), 3.f);
	Test.Roll(5, 1);

	FDoEActionTargetData Request = Die(1);
	Request.HoldingAreaSlot = 1;
	Request.SetTargetHex(FHex(1, 0));
	TestTrue(TEXT("Building next to the Capital succeeds"), Test.Act(DoE::Tags::Event_Action_Build, Request).IsActivated());

	const FPlacedTile* Placed = Test.Player().GetTerritory()->GetTile(FHex(1, 0));
	if (TestNotNull(TEXT("The tile is on the Territory"), Placed))
	{
		TestEqual(TEXT("It is the Temple"), Placed->TileId, FName(TEXT("Temple")));
		TestEqual(TEXT("Its Tile Value is the die value"), Placed->TileValue, TOptional<int32>(5));
	}
	TestEqual(TEXT("The Holding Area slot is empty"), Test.Player().GetHoldingArea().GetSlot(1), FName());
	TestEqual(TEXT("The cost is paid in Materials"), Test.Get(UDoEAttributeSet::GetMaterialsAttribute()), 0.f);
	TestEqual(TEXT("The placement effect is applied"), Test.Get(UDoEAttributeSet::GetGoldAttribute()), 5.f);
	TestTrue(TEXT("Build spends Action Die 1"), Test.World.HasTag(DoE::Tags::State_ActionDie_1_Used));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBuildEffectTest, "DynastyOfEras.GAS.Actions.Build.PaysBuildEffectAtOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBuildEffectTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	UDoETileDefinition& Market = Test.Host->AddTile(TEXT("Marketplace"), EDoETileCategory::Building);
	Market.Military = 1;
	Market.Cost.Materials = 1;
	Market.BuildEffect.Gold = 2;
	Market.BuildEffect.Luxuries = 1;
	Test.Player().GetMutableHoldingArea().Add(TEXT("Marketplace"), FRuleModifiers().HoldingAreaSlots);
	Test.Set(UDoEAttributeSet::GetMaterialsAttribute(), 1.f);
	Test.Roll(4, 2);

	FDoEActionTargetData Request = Die(1);
	Request.HoldingAreaSlot = 1;
	Request.SetTargetHex(FHex(1, 0));
	TestTrue(TEXT("The Build succeeds"), Test.Act(DoE::Tags::Event_Action_Build, Request).IsActivated());
	TestEqual(TEXT("The cost is paid"), Test.Get(UDoEAttributeSet::GetMaterialsAttribute()), 0.f);
	TestEqual(TEXT("The Build Effect's Gold is paid at once"), Test.Get(UDoEAttributeSet::GetGoldAttribute()), 2.f);
	TestEqual(TEXT("The Build Effect's goods are paid at once"), Test.Get(UDoEAttributeSet::GetLuxuriesAttribute()), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBuildRejectTest, "DynastyOfEras.GAS.Actions.Build.RejectionsChangeNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBuildRejectTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	Test.Host->AddTile(TEXT("Farm"));
	UDoETileDefinition& Palace = Test.Host->AddTile(TEXT("Palace"), EDoETileCategory::Building);
	Palace.Military = 2;
	Palace.Cost.Materials = 4;
	FHoldingArea& Holding = Test.Player().GetMutableHoldingArea();
	Holding.Add(TEXT("Farm"), FRuleModifiers().HoldingAreaSlots);
	Holding.Add(TEXT("Palace"), FRuleModifiers().HoldingAreaSlots);
	Holding.Add(TEXT("Unknown"), FRuleModifiers().HoldingAreaSlots);
	Test.Set(UDoEAttributeSet::GetMaterialsAttribute(), 3.f);
	Test.Roll(2, 4);

	FDoEActionTargetData Far = Die(1);
	Far.HoldingAreaSlot = 1;
	Far.SetTargetHex(FHex(3, 0));
	TestEqual(TEXT("A hex with no connecting neighbor is rejected"), Test.Act(DoE::Tags::Event_Action_Build, Far).Rejection,
		EDoEActionRejection::NoConnectingNeighbor);

	FDoEActionTargetData Costly = Die(1);
	Costly.HoldingAreaSlot = 2;
	Costly.SetTargetHex(FHex(1, 0));
	TestEqual(TEXT("A tile the Player cannot pay for is rejected"), Test.Act(DoE::Tags::Event_Action_Build, Costly).Rejection,
		EDoEActionRejection::CannotAfford);

	FDoEActionTargetData EmptySlot = Die(1);
	EmptySlot.SetTargetHex(FHex(1, 0));
	TestEqual(TEXT("A Build naming no slot is rejected"), Test.Act(DoE::Tags::Event_Action_Build, EmptySlot).Rejection,
		EDoEActionRejection::EmptyHoldingAreaSlot);

	FDoEActionTargetData NoHex = Die(1);
	NoHex.HoldingAreaSlot = 1;
	TestEqual(TEXT("A Build naming no hex is rejected"), Test.Act(DoE::Tags::Event_Action_Build, NoHex).Rejection,
		EDoEActionRejection::MissingActionData);

	FDoEActionTargetData Unknown = Die(1);
	Unknown.HoldingAreaSlot = 3;
	Unknown.SetTargetHex(FHex(1, 0));
	TestEqual(TEXT("A tile without a definition is rejected"), Test.Act(DoE::Tags::Event_Action_Build, Unknown).Rejection,
		EDoEActionRejection::UnknownTile);

	TestEqual(TEXT("Only the Capital is on the Territory"), Test.Player().GetTerritory()->GetTiles().Num(), 1);
	TestEqual(TEXT("The Holding Area keeps the Farm"), Test.Player().GetHoldingArea().GetSlot(1), FName(TEXT("Farm")));
	TestEqual(TEXT("Materials are unchanged"), Test.Get(UDoEAttributeSet::GetMaterialsAttribute()), 3.f);
	TestFalse(TEXT("No Action Die is spent"), Test.World.HasTag(DoE::Tags::State_ActionDie_1_Used));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETradeAbilityTest, "DynastyOfEras.GAS.Actions.Trade.ConvertsGoods",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETradeAbilityTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	Test.Set(UDoEAttributeSet::GetFoodAttribute(), 2.f);
	Test.Set(UDoEAttributeSet::GetLuxuriesAttribute(), 1.f);
	Test.Roll(3, 2);

	FDoEActionTargetData TooMany = Die(2);
	TooMany.TradeFood = 2;
	TooMany.TradeLuxuries = 1;
	TestEqual(TEXT("More goods than the die shows is rejected"), Test.Act(DoE::Tags::Event_Action_Trade, TooMany).Rejection,
		EDoEActionRejection::TradeExceedsActionDie);

	FDoEActionTargetData Missing = Die(1);
	Missing.TradeMaterials = 1;
	TestEqual(TEXT("Goods the Player does not hold are rejected"), Test.Act(DoE::Tags::Event_Action_Trade, Missing).Rejection,
		EDoEActionRejection::CannotAfford);

	FDoEActionTargetData Request = Die(1);
	Request.TradeFood = 2;
	Request.TradeLuxuries = 1;
	const float GoldBefore = Test.Get(UDoEAttributeSet::GetGoldAttribute());
	const float PointsBefore = Test.Get(UDoEAttributeSet::GetVictoryPointsAttribute());
	TestTrue(TEXT("Three goods with a 3 succeed"), Test.Act(DoE::Tags::Event_Action_Trade, Request).IsActivated());
	TestEqual(TEXT("The Food is paid"), Test.Get(UDoEAttributeSet::GetFoodAttribute()), 0.f);
	TestEqual(TEXT("The Luxuries are paid"), Test.Get(UDoEAttributeSet::GetLuxuriesAttribute()), 0.f);
	TestEqual(TEXT("Three goods gain 3 Gold"), Test.Get(UDoEAttributeSet::GetGoldAttribute()), GoldBefore + 3.f);
	TestEqual(TEXT("And no Victory Points"), Test.Get(UDoEAttributeSet::GetVictoryPointsAttribute()), PointsBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERollTest, "DynastyOfEras.GAS.Actions.GoldenAge.RollSetsDiceAndGoldenAge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERollTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	Test.Player().MarkActionDieUsed(1);

	Test.Roll(2, 5);
	TestEqual(TEXT("Action Die 1 shows the roll"), Test.Get(UDoEAttributeSet::GetActionDie1Attribute()), 2.f);
	TestEqual(TEXT("Action Die 2 shows the roll"), Test.Get(UDoEAttributeSet::GetActionDie2Attribute()), 5.f);
	TestFalse(TEXT("A roll frees the Action Dice"), Test.World.HasTag(DoE::Tags::State_ActionDie_1_Used));
	TestFalse(TEXT("A 2 and a 5 bring no Golden Age"), Test.World.HasTag(DoE::Tags::State_GoldenAge_Pending));

	Test.Roll(4, 4);
	TestTrue(TEXT("Two 4s bring a Golden Age"), Test.World.HasTag(DoE::Tags::State_GoldenAge_Pending));

	Test.Roll(1, 6);
	TestFalse(TEXT("An unclaimed Golden Age ends with the next roll"), Test.World.HasTag(DoE::Tags::State_GoldenAge_Pending));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEClaimGoldTest, "DynastyOfEras.GAS.Actions.GoldenAge.ClaimAsGold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEClaimGoldTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	FDoEActionTargetData Claim;
	Claim.GoldenAgeChoice = EDoEGoldenAgeChoice::Gold;

	Test.Roll(2, 5);
	TestFalse(TEXT("Without a Golden Age there is nothing to claim"), Test.Act(DoE::Tags::Event_Action_ClaimGoldenAge, Claim).IsActivated());

	Test.Roll(3, 3);
	FDoEActionTargetData NoChoice;
	TestEqual(TEXT("A claim without a choice is rejected"), Test.Act(DoE::Tags::Event_Action_ClaimGoldenAge, NoChoice).Rejection,
		EDoEActionRejection::InvalidGoldenAgeChoice);

	TestTrue(TEXT("The Golden Age can be claimed as Gold"), Test.Act(DoE::Tags::Event_Action_ClaimGoldenAge, Claim).IsActivated());
	TestEqual(TEXT("It gives 2 Gold"), Test.Get(UDoEAttributeSet::GetGoldAttribute()), 2.f);
	TestFalse(TEXT("It is no longer pending"), Test.World.HasTag(DoE::Tags::State_GoldenAge_Pending));
	TestFalse(TEXT("Claiming spends no Action Die"), Test.World.HasTag(DoE::Tags::State_ActionDie_1_Used));
	TestFalse(TEXT("It cannot be claimed twice"), Test.Act(DoE::Tags::Event_Action_ClaimGoldenAge, Claim).IsActivated());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEClaimBonusLapTest, "DynastyOfEras.GAS.Actions.GoldenAge.ClaimAsBonusLap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEClaimBonusLapTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	Test.Roll(3, 3);

	FDoEActionTargetData Claim;
	Claim.GoldenAgeChoice = EDoEGoldenAgeChoice::BonusLap;
	TestTrue(TEXT("The Golden Age can be taken as a Bonus Lap turn"), Test.Act(DoE::Tags::Event_Action_ClaimGoldenAge, Claim).IsActivated());
	TestTrue(TEXT("The Player has chosen the Bonus Lap"), Test.Player().HasChosenBonusLap());
	TestEqual(TEXT("A Bonus Lap gives no Gold"), Test.Get(UDoEAttributeSet::GetGoldAttribute()), 0.f);
	TestFalse(TEXT("It is no longer pending"), Test.Player().IsGoldenAgePending());
	TestFalse(TEXT("Claiming spends no Action Die"), Test.World.HasTag(DoE::Tags::State_ActionDie_1_Used));

	FDoEActionTargetData Gold;
	Gold.GoldenAgeChoice = EDoEGoldenAgeChoice::Gold;
	TestFalse(TEXT("A second claim in the Round is rejected"), Test.Act(DoE::Tags::Event_Action_ClaimGoldenAge, Gold).IsActivated());
	TestEqual(TEXT("The second claim gives no Gold"), Test.Get(UDoEAttributeSet::GetGoldAttribute()), 0.f);

	Test.Roll(2, 5);
	TestFalse(TEXT("The next Round's roll drops the Bonus Lap choice"), Test.Player().HasChosenBonusLap());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEClaimGoldNoBonusLapTest, "DynastyOfEras.GAS.Actions.GoldenAge.GoldGivesNoBonusLap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEClaimGoldNoBonusLapTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	Test.Roll(5, 5);

	FDoEActionTargetData Claim;
	Claim.GoldenAgeChoice = EDoEGoldenAgeChoice::Gold;
	TestTrue(TEXT("The Golden Age can be taken as Gold"), Test.Act(DoE::Tags::Event_Action_ClaimGoldenAge, Claim).IsActivated());
	TestEqual(TEXT("It gives 2 Gold"), Test.Get(UDoEAttributeSet::GetGoldAttribute()), 2.f);
	TestFalse(TEXT("Gold brings no Bonus Lap turn"), Test.Player().HasChosenBonusLap());
	TestFalse(TEXT("It is no longer pending"), Test.Player().IsGoldenAgePending());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGoldenAgePendingBlocksTest, "DynastyOfEras.GAS.Actions.GoldenAge.PendingChoiceBlocksActions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGoldenAgePendingBlocksTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	Test.Host->Market[3] = { TEXT("Farm") };
	Test.Host->BlackMarket = { TEXT("Mine") };
	Test.Player().GetMutableHoldingArea().Add(TEXT("Farm"), FRuleModifiers().HoldingAreaSlots);
	Test.Set(UDoEAttributeSet::GetFoodAttribute(), 2.f);
	Test.Set(UDoEAttributeSet::GetGoldAttribute(), 5.f);
	Test.Roll(4, 4);

	FDoEActionTargetData Acquire = Die(1);
	Acquire.MarketSector = 4;
	Acquire.MarketTile = TEXT("Farm");
	FDoEActionTargetData Build = Die(1);
	Build.HoldingAreaSlot = 1;
	Build.SetTargetHex(FHex(1, 0));
	FDoEActionTargetData Trade = Die(1);
	Trade.TradeFood = 2;
	FDoEActionTargetData Purchase;
	Purchase.MarketTile = TEXT("Mine");

	const TPair<FGameplayTag, FDoEActionTargetData> Requests[] = {
		{ DoE::Tags::Event_Action_Acquire, Acquire },
		{ DoE::Tags::Event_Action_Build, Build },
		{ DoE::Tags::Event_Action_Trade, Trade },
		{ DoE::Tags::Event_Action_Grow, Die(1) },
		{ DoE::Tags::Event_Action_Purchase, Purchase },
	};
	for (const TPair<FGameplayTag, FDoEActionTargetData>& Request : Requests)
	{
		TestEqual(FString::Printf(TEXT("%s waits for the Golden Age choice"), *Request.Key.ToString()),
			Test.Act(Request.Key, Request.Value).Rejection, EDoEActionRejection::GoldenAgeChoicePending);
	}
	TestEqual(TEXT("The Market keeps its tile"), Test.Host->Market[3].Num(), 1);
	TestEqual(TEXT("The Black Market keeps its tile"), Test.Host->BlackMarket.Num(), 1);
	TestEqual(TEXT("The Holding Area keeps its tile"), Test.Player().GetHoldingArea().GetSlot(1), FName(TEXT("Farm")));
	TestEqual(TEXT("No Food is traded"), Test.Get(UDoEAttributeSet::GetFoodAttribute()), 2.f);
	TestEqual(TEXT("No Gold is paid"), Test.Get(UDoEAttributeSet::GetGoldAttribute()), 5.f);
	TestEqual(TEXT("No Population is gained"), Test.Get(UDoEAttributeSet::GetPopulationAttribute()), 0.f);
	TestFalse(TEXT("No Action Die is spent"), Test.World.HasTag(DoE::Tags::State_ActionDie_1_Used));

	FDoEActionTargetData Claim;
	Claim.GoldenAgeChoice = EDoEGoldenAgeChoice::Gold;
	Test.Act(DoE::Tags::Event_Action_ClaimGoldenAge, Claim);
	TestTrue(TEXT("After the choice the Player may act"), Test.Act(DoE::Tags::Event_Action_Grow, Die(1)).IsActivated());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBonusLapTurnDiceTest, "DynastyOfEras.GAS.Actions.BonusLap.TurnStartsWithOneNewDie",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBonusLapTurnDiceTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	Test.Roll(2, 5);
	Test.Act(DoE::Tags::Event_Action_Grow, Die(1));
	Test.Act(DoE::Tags::Event_Action_Grow, Die(2));

	Test.Player().StartBonusLapTurn(5);
	TestEqual(TEXT("Action Die 1 shows the new roll"), Test.Get(UDoEAttributeSet::GetActionDie1Attribute()), 5.f);
	TestFalse(TEXT("Action Die 1 is free"), Test.World.HasTag(DoE::Tags::State_ActionDie_1_Used));
	TestTrue(TEXT("Action Die 2 is used"), Test.World.HasTag(DoE::Tags::State_ActionDie_2_Used));
	TestTrue(TEXT("The Player is taking a Bonus Lap turn"), Test.Player().IsBonusLapTurn());
	TestFalse(TEXT("A 5 next to the old 5 brings no Golden Age"), Test.Player().IsGoldenAgePending());

	TestEqual(TEXT("Action Die 2 cannot pay"), Test.Act(DoE::Tags::Event_Action_Grow, Die(2)).Rejection, EDoEActionRejection::ActionDieUsed);
	TestTrue(TEXT("The new die can Grow"), Test.Act(DoE::Tags::Event_Action_Grow, Die(1)).IsActivated());
	TestTrue(TEXT("After the action both dice are used"),
		Test.World.HasTag(DoE::Tags::State_ActionDie_1_Used) && Test.World.HasTag(DoE::Tags::State_ActionDie_2_Used));

	Test.Roll(1, 3);
	TestFalse(TEXT("The next Round's roll ends the Bonus Lap turn"), Test.Player().IsBonusLapTurn());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBonusLapNoAcquireTest, "DynastyOfEras.GAS.Actions.BonusLap.RejectsAcquire",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBonusLapNoAcquireTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	Test.Host->Market[3] = { TEXT("Farm") };
	Test.Roll(1, 2);
	Test.Player().StartBonusLapTurn(4);

	FDoEActionTargetData Acquire = Die(1);
	Acquire.MarketSector = 4;
	Acquire.MarketTile = TEXT("Farm");
	TestEqual(TEXT("A Bonus Lap turn cannot Acquire"), Test.Act(DoE::Tags::Event_Action_Acquire, Acquire).Rejection,
		EDoEActionRejection::NoAcquireInBonusLap);

	Test.Host->PendingActions = { DoE::Rules::FPendingAction{ DoE::Rules::EPendingActionKind::FreeAction } };
	FDoEActionTargetData FreeAcquire = Acquire;
	FreeAcquire.bFreeAction = true;
	FreeAcquire.FreeActionValue = 4;
	TestEqual(TEXT("Not even with a Free Action"), Test.Act(DoE::Tags::Event_Action_Acquire, FreeAcquire).Rejection,
		EDoEActionRejection::NoAcquireInBonusLap);

	TestEqual(TEXT("The Market keeps its tile"), Test.Host->Market[3].Num(), 1);
	TestEqual(TEXT("The Holding Area stays empty"), Test.Player().GetHoldingArea().GetSlot(1), FName());
	TestFalse(TEXT("The new die is not spent"), Test.World.HasTag(DoE::Tags::State_ActionDie_1_Used));
	TestEqual(TEXT("The Free Action is not spent"), Test.Host->PendingActions.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBonusLapAdjustedTradeTest, "DynastyOfEras.GAS.Actions.BonusLap.AdjustsNewDieAsUsual",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBonusLapAdjustedTradeTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	Test.Set(UDoEAttributeSet::GetFoodAttribute(), 4.f);
	Test.Set(UDoEAttributeSet::GetPopulationAttribute(), 1.f);
	Test.Roll(1, 2);
	Test.Player().StartBonusLapTurn(3);

	// The new die's 3 is raised to 4 with one Population, so it Trades four Food.
	FDoEActionTargetData Trade = Die(1);
	Trade.DieSteps = 1;
	Trade.TradeFood = 4;
	TestTrue(TEXT("The adjusted new die Trades"), Test.Act(DoE::Tags::Event_Action_Trade, Trade).IsActivated());
	TestEqual(TEXT("The step costs one Population"), Test.Get(UDoEAttributeSet::GetPopulationAttribute()), 0.f);
	TestEqual(TEXT("Four Food become four Gold"), Test.Get(UDoEAttributeSet::GetGoldAttribute()), 4.f);
	TestEqual(TEXT("The die shows its adjusted value"), Test.Get(UDoEAttributeSet::GetActionDie1Attribute()), 4.f);
	TestTrue(TEXT("Both dice are used"),
		Test.World.HasTag(DoE::Tags::State_ActionDie_1_Used) && Test.World.HasTag(DoE::Tags::State_ActionDie_2_Used));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGrowNoAdjustmentTest, "DynastyOfEras.GAS.Actions.Grow.RejectsDieAdjustment",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGrowNoAdjustmentTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	Test.Set(UDoEAttributeSet::GetPopulationAttribute(), 1.f);
	Test.Roll(3, 5);

	FDoEActionTargetData Adjusted = Die(1);
	Adjusted.DieSteps = 1;
	TestEqual(TEXT("Grow ignores the die value, so adjusting it is rejected"), Test.Act(DoE::Tags::Event_Action_Grow, Adjusted).Rejection,
		EDoEActionRejection::InvalidDieAdjustment);
	TestEqual(TEXT("No Population is paid"), Test.Get(UDoEAttributeSet::GetPopulationAttribute()), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEShipManyTypesSectorTest, "DynastyOfEras.GAS.Actions.Build.ShipKeepsThreeTypesOfASectorWithFourOrMore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEShipManyTypesSectorTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	// A Ship allowed on the test Territory's Plains.
	Test.Host->AddTile(TEXT("Ship"), EDoETileCategory::Ship);
	const FWare Held{ TEXT("Ware1A"), 1 };
	const TArray<FWare> Sector = { { TEXT("Ware2A"), 2 }, { TEXT("Ware3A"), 3 }, { TEXT("Ware3A"), 3 }, { TEXT("Ware4A"), 4 },
		{ TEXT("Ware5A"), 5 } };
	Test.Host->Storehouse[3] = Sector;
	Test.Player().GetMutableStockpile().Take({ Held });
	Test.Roll(5, 1);
	const auto ShipKeeping = [&Test](TArray<FName> Kept)
	{
		Test.Player().GetMutableHoldingArea().Add(TEXT("Ship"), FRuleModifiers().HoldingAreaSlots);
		FDoEActionTargetData Request = Die(1);
		Request.HoldingAreaSlot = 1;
		Request.SetTargetHex(FHex(1, 0));
		Request.StorehouseSector = 4;
		Request.KeptWareTypes = MoveTemp(Kept);
		return Test.Act(DoE::Tags::Event_Action_Build, Request);
	};

	TestEqual(TEXT("A Sector of four types needs three kept"), ShipKeeping({}).Rejection, EDoEActionRejection::InvalidKeptWareTypes);
	Test.Player().GetMutableHoldingArea().Remove(1);
	TestEqual(TEXT("not two"), ShipKeeping({ TEXT("Ware3A"), TEXT("Ware4A") }).Rejection, EDoEActionRejection::InvalidKeptWareTypes);
	Test.Player().GetMutableHoldingArea().Remove(1);
	TestEqual(TEXT("The refusals leave the Sector"), Test.Host->Storehouse[3].Num(), Sector.Num());

	if (!TestTrue(TEXT("Keeping three of the five types Builds the Ship"),
		ShipKeeping({ TEXT("Ware3A"), TEXT("Ware1A"), TEXT("Ware5A") }).IsActivated()))
	{
		return false;
	}
	const FStockpile& Stockpile = Test.Player().GetStockpile();
	TestTrue(TEXT("The held type stays in slot 1"), Stockpile.GetSlot(1) == FStockpileSlot{ TEXT("Ware1A"), 1, 1 });
	TestTrue(TEXT("Both Wares of a kept incoming type are taken"), Stockpile.GetSlot(2) == FStockpileSlot{ TEXT("Ware3A"), 3, 2 });
	TestTrue(TEXT("and the other kept type"), Stockpile.GetSlot(3) == FStockpileSlot{ TEXT("Ware5A"), 5, 1 });
	TestEqual(TEXT("The whole Sector is taken, the other types dropped"), Test.Host->Storehouse[3].Num(), 0);
	return true;
}

#endif
