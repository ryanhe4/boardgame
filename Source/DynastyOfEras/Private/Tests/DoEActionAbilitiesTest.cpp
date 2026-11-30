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
			: World({ UDoEAcquireAbility::StaticClass(), UDoEBuildAbility::StaticClass(), UDoETradeAbility::StaticClass(),
				UDoEGrowAbility::StaticClass(), UDoEClaimGoldenAgeAbility::StaticClass(), UDoEInspireAbility::StaticClass() })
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEAcquireAdjustedTest, "DynastyOfEras.GAS.Actions.Acquire.AdjustedDiePaysPopulationOrGold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEAcquireAdjustedTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	Test.Host->Market[0] = { TEXT("Farm") };
	Test.Host->Market[1] = { TEXT("Farm") };
	Test.Roll(6, 3);
	Test.Set(UDoEAttributeSet::GetPopulationAttribute(), 1.f);
	Test.Set(UDoEAttributeSet::GetGoldAttribute(), 1.f);

	// 6 up one wraps to 1, paid with Population.
	FDoEActionTargetData Request = Die(1);
	Request.DieSteps = 1;
	Request.MarketSector = 1;
	Request.MarketTile = TEXT("Farm");
	TestTrue(TEXT("A 6 adjusted up one takes from Sector 1"), Test.Act(DoE::Tags::Event_Action_Acquire, Request).IsActivated());
	TestEqual(TEXT("The step costs 1 Population"), Test.Get(UDoEAttributeSet::GetPopulationAttribute()), 0.f);
	TestEqual(TEXT("Action Die 1 now shows 1"), Test.Get(UDoEAttributeSet::GetActionDie1Attribute()), 1.f);

	// 3 down one to 2, paid with Gold: 2 Gold needed, only 1 held.
	FDoEActionTargetData Unaffordable = Die(2);
	Unaffordable.DieSteps = -1;
	Unaffordable.GoldDieSteps = 1;
	Unaffordable.MarketSector = 2;
	Unaffordable.MarketTile = TEXT("Farm");
	TestEqual(TEXT("A step the Player cannot pay for is rejected"), Test.Act(DoE::Tags::Event_Action_Acquire, Unaffordable).Rejection,
		EDoEActionRejection::CannotAfford);
	TestEqual(TEXT("The rejected adjustment leaves the die"), Test.Get(UDoEAttributeSet::GetActionDie2Attribute()), 3.f);
	TestEqual(TEXT("The rejected adjustment leaves the Gold"), Test.Get(UDoEAttributeSet::GetGoldAttribute()), 1.f);
	TestFalse(TEXT("The rejected adjustment spends no die"), Test.World.HasTag(DoE::Tags::State_ActionDie_2_Used));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEAcquireFullAbilityTest, "DynastyOfEras.GAS.Actions.Acquire.FullHoldingAreaNeedsDiscard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEAcquireFullAbilityTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	Test.Host->Market[4] = { TEXT("Port") };
	Test.Roll(5, 5);
	FHoldingArea& Holding = Test.Player().GetMutableHoldingArea();
	Holding.Add(TEXT("Farm"));
	Holding.Add(TEXT("Mine"));
	Holding.Add(TEXT("Temple"));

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
	Temple.Cost.Gold = 3;
	Temple.OnBuildEffects.Add(UDoETestGoldEffect::StaticClass());
	Test.Player().GetMutableHoldingArea().Add(TEXT("Temple"));
	Test.Set(UDoEAttributeSet::GetGoldAttribute(), 3.f);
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
	// 3 Gold paid, then the placement effect adds 5.
	TestEqual(TEXT("The cost is paid and the placement effect applied"), Test.Get(UDoEAttributeSet::GetGoldAttribute()), 5.f);
	TestTrue(TEXT("Build spends Action Die 1"), Test.World.HasTag(DoE::Tags::State_ActionDie_1_Used));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBuildEffectTest, "DynastyOfEras.GAS.Actions.Build.PaysBuildEffectAtOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBuildEffectTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	UDoETileDefinition& Market = Test.Host->AddTile(TEXT("Marketplace"), EDoETileCategory::Building);
	Market.Cost.Materials = 1;
	Market.BuildEffect.Gold = 2;
	Market.BuildEffect.Luxuries = 1;
	Test.Player().GetMutableHoldingArea().Add(TEXT("Marketplace"));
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
	Test.Host->AddTile(TEXT("Palace"), EDoETileCategory::Building).Cost.Gold = 4;
	FHoldingArea& Holding = Test.Player().GetMutableHoldingArea();
	Holding.Add(TEXT("Farm"));
	Holding.Add(TEXT("Palace"));
	Holding.Add(TEXT("Unknown"));
	Test.Set(UDoEAttributeSet::GetGoldAttribute(), 3.f);
	Test.Roll(2, 2);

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
	TestEqual(TEXT("Gold is unchanged"), Test.Get(UDoEAttributeSet::GetGoldAttribute()), 3.f);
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
	Request.TradeFor = EDoETradeFor::VictoryPoints;
	TestTrue(TEXT("Three goods with a 3 succeed"), Test.Act(DoE::Tags::Event_Action_Trade, Request).IsActivated());
	TestEqual(TEXT("The Food is paid"), Test.Get(UDoEAttributeSet::GetFoodAttribute()), 0.f);
	TestEqual(TEXT("The Luxuries are paid"), Test.Get(UDoEAttributeSet::GetLuxuriesAttribute()), 0.f);
	TestEqual(TEXT("Three goods gain 3 Victory Points"), Test.Get(UDoEAttributeSet::GetVictoryPointsAttribute()), 3.f);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEClaimBonusTest, "DynastyOfEras.GAS.Actions.GoldenAge.BonusActionSpendsNoDie",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEClaimBonusTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	Test.Roll(3, 3);

	FDoEActionTargetData Bonus = Die(1);
	Bonus.bUseGoldenAgeBonus = true;
	TestEqual(TEXT("A bonus action before claiming one is rejected"), Test.Act(DoE::Tags::Event_Action_Grow, Bonus).Rejection,
		EDoEActionRejection::NoGoldenAgeBonus);

	FDoEActionTargetData Claim;
	Claim.GoldenAgeChoice = EDoEGoldenAgeChoice::BonusAction;
	TestTrue(TEXT("The Golden Age can be claimed as a bonus action"), Test.Act(DoE::Tags::Event_Action_ClaimGoldenAge, Claim).IsActivated());
	TestTrue(TEXT("The Player holds the bonus action"), Test.World.HasTag(DoE::Tags::State_GoldenAge_BonusAction));

	Test.Act(DoE::Tags::Event_Action_Grow, Die(1));
	TestTrue(TEXT("The bonus action may use a die already spent"), Test.Act(DoE::Tags::Event_Action_Grow, Bonus).IsActivated());
	TestEqual(TEXT("Both Grows gained Population"), Test.Get(UDoEAttributeSet::GetPopulationAttribute()), 4.f);
	TestFalse(TEXT("The bonus action is used up"), Test.World.HasTag(DoE::Tags::State_GoldenAge_BonusAction));
	TestFalse(TEXT("The bonus action spent no other die"), Test.World.HasTag(DoE::Tags::State_ActionDie_2_Used));
	TestEqual(TEXT("A second bonus action is rejected"), Test.Act(DoE::Tags::Event_Action_Grow, Bonus).Rejection,
		EDoEActionRejection::NoGoldenAgeBonus);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBonusAdjustmentTest, "DynastyOfEras.GAS.Actions.GoldenAge.BonusAdjustmentLastsOneAction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBonusAdjustmentTest::RunTest(const FString& Parameters)
{
	FActionsTest Test;
	Test.Host->Market[3] = { TEXT("Farm") };
	Test.Set(UDoEAttributeSet::GetPopulationAttribute(), 1.f);
	Test.Roll(3, 3);
	FDoEActionTargetData Claim;
	Claim.GoldenAgeChoice = EDoEGoldenAgeChoice::BonusAction;
	Test.Act(DoE::Tags::Event_Action_ClaimGoldenAge, Claim);

	// The bonus action uses die 1's 3, adjusted up one, without spending die 1.
	FDoEActionTargetData Bonus = Die(1);
	Bonus.bUseGoldenAgeBonus = true;
	Bonus.DieSteps = 1;
	Bonus.MarketSector = 4;
	Bonus.MarketTile = TEXT("Farm");
	TestTrue(TEXT("The adjusted bonus action takes from Sector 4"), Test.Act(DoE::Tags::Event_Action_Acquire, Bonus).IsActivated());
	TestEqual(TEXT("The unspent die keeps its rolled value"), Test.Get(UDoEAttributeSet::GetActionDie1Attribute()), 3.f);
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

namespace
{
	const FHex InspireFarmHex(1, 0);
	const FHex InspireLibraryHex(-1, 0);

	/** An action test whose Territory holds a Farm (Development) and a Library (Building), with a Scientist that upgrades Developments. */
	struct FInspireTest : FActionsTest
	{
		FInspireTest()
		{
			Host->AddTile(TEXT("Scientist"), EDoETileCategory::GreatPerson).UpgradableCategories = { EDoETileCategory::Development };
			Host->AddTile(TEXT("Architect"), EDoETileCategory::GreatPerson).UpgradableCategories = { EDoETileCategory::Building };
			Host->AddTile(TEXT("Farm"));
			Player().GetMutableTerritory()->PlaceTile(InspireFarmHex, FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
			Player().GetMutableTerritory()->PlaceTile(InspireLibraryHex, FPlacedTile(TEXT("Library"), ETileCategory::Building, 2));
			Roll(3, 5);
		}

		bool IsFarmUpgraded() const { return Player().GetTerritory()->GetTile(InspireFarmHex)->bUpgraded; }

		static FDoEActionTargetData MakeInspireData(int32 DieIndex, FName GreatPerson, const FHex& Hex)
		{
			FDoEActionTargetData Data = Die(DieIndex);
			Data.GreatPerson = GreatPerson;
			Data.SetTargetHex(Hex);
			return Data;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEInspireAbilityTest, "DynastyOfEras.GAS.Actions.Inspire.UpgradesTileAndSpendsGreatPerson",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEInspireAbilityTest::RunTest(const FString& Parameters)
{
	FInspireTest Test;
	TestTrue(TEXT("A Great Person can be granted"), Test.Player().GrantGreatPerson(TEXT("Scientist")));
	TestTrue(TEXT("The same Great Person can be granted again"), Test.Player().GrantGreatPerson(TEXT("Scientist")));
	TestEqual(TEXT("Each grant adds a Great Person"), Test.Player().GetGreatPeople().Num(), 2);
	TestTrue(TEXT("Great People are kept apart from the Holding Area"), Test.Player().GetHoldingArea().GetSlot(1).IsNone());

	const FDoEActionResult Result = Test.Act(DoE::Tags::Event_Action_Inspire, FInspireTest::MakeInspireData(2, TEXT("Scientist"), InspireFarmHex));
	TestTrue(TEXT("Inspire succeeds"), Result.IsActivated());
	TestTrue(TEXT("The Farm is upgraded"), Test.IsFarmUpgraded());
	TestEqual(TEXT("The Farm keeps its Tile Value"), Test.Player().GetTerritory()->GetTile(InspireFarmHex)->TileValue.Get(0), 3);
	TestEqual(TEXT("One Scientist is spent"), Test.Player().GetGreatPeople(), TArray<FName>{ TEXT("Scientist") });
	TestTrue(TEXT("Inspire spends Action Die 2"), Test.World.HasTag(DoE::Tags::State_ActionDie_2_Used));
	TestFalse(TEXT("Action Die 1 stays free"), Test.World.HasTag(DoE::Tags::State_ActionDie_1_Used));
	TestTrue(TEXT("The upgrade is published for replication"), Test.Player().GetTerritoryState().Tiles.ContainsByPredicate(
		[](const FDoEPlacedTileState& Tile) { return Tile.Q == 1 && Tile.R == 0 && Tile.bUpgraded; }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEInspireRejectTest, "DynastyOfEras.GAS.Actions.Inspire.RejectionsChangeNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEInspireRejectTest::RunTest(const FString& Parameters)
{
	FInspireTest Test;
	TestFalse(TEXT("A tile that is not a Great Person cannot be granted"), Test.Player().GrantGreatPerson(TEXT("Farm")));
	TestFalse(TEXT("An unknown tile cannot be granted"), Test.Player().GrantGreatPerson(TEXT("Nobody")));
	Test.Player().GrantGreatPerson(TEXT("Scientist"));
	Test.Set(UDoEAttributeSet::GetPopulationAttribute(), 3.f);

	FDoEActionTargetData Adjusted = FInspireTest::MakeInspireData(1, TEXT("Scientist"), InspireFarmHex);
	Adjusted.DieSteps = 1;
	TestEqual(TEXT("A die adjustment is refused, since Inspire ignores the value"), Test.Act(DoE::Tags::Event_Action_Inspire, Adjusted).Rejection,
		EDoEActionRejection::InvalidDieAdjustment);
	TestEqual(TEXT("A Great Person the Player does not hold is refused"),
		Test.Act(DoE::Tags::Event_Action_Inspire, FInspireTest::MakeInspireData(1, TEXT("Architect"), InspireLibraryHex)).Rejection,
		EDoEActionRejection::NoGreatPerson);
	TestEqual(TEXT("A tile outside the Great Person's categories is refused"),
		Test.Act(DoE::Tags::Event_Action_Inspire, FInspireTest::MakeInspireData(1, TEXT("Scientist"), InspireLibraryHex)).Rejection,
		EDoEActionRejection::UpgradeCategoryMismatch);
	TestEqual(TEXT("An empty hex is refused"),
		Test.Act(DoE::Tags::Event_Action_Inspire, FInspireTest::MakeInspireData(1, TEXT("Scientist"), FHex(2, 0))).Rejection,
		EDoEActionRejection::NoTileOnHex);
	FDoEActionTargetData NoHex = FInspireTest::MakeInspireData(1, TEXT("Scientist"), InspireFarmHex);
	NoHex.ClearTargetHex();
	TestEqual(TEXT("A request without a hex is refused"), Test.Act(DoE::Tags::Event_Action_Inspire, NoHex).Rejection,
		EDoEActionRejection::MissingActionData);

	Test.Player().SetTurnActive(false);
	TestEqual(TEXT("Inspire is refused outside the Player's turn"),
		Test.Act(DoE::Tags::Event_Action_Inspire, FInspireTest::MakeInspireData(1, TEXT("Scientist"), InspireFarmHex)).Rejection,
		EDoEActionRejection::TurnNotActive);
	Test.Player().SetTurnActive(true);

	TestFalse(TEXT("Refusals upgrade nothing"), Test.IsFarmUpgraded());
	TestEqual(TEXT("Refusals spend no Great Person"), Test.Player().GetGreatPeople().Num(), 1);
	TestFalse(TEXT("Refusals spend no Action Die"), Test.World.HasTag(DoE::Tags::State_ActionDie_1_Used));
	TestEqual(TEXT("Refusals pay no Population"), Test.Get(UDoEAttributeSet::GetPopulationAttribute()), 3.f);

	Test.Player().GetMutableTerritory()->PlaceTile(FHex(2, 0), FPlacedTile(TEXT("Mine"), ETileCategory::Development, 4));
	Test.Player().GrantGreatPerson(TEXT("Scientist"));
	TestTrue(TEXT("Inspire with Action Die 1 succeeds"),
		Test.Act(DoE::Tags::Event_Action_Inspire, FInspireTest::MakeInspireData(1, TEXT("Scientist"), InspireFarmHex)).IsActivated());
	TestEqual(TEXT("A used Action Die is refused"),
		Test.Act(DoE::Tags::Event_Action_Inspire, FInspireTest::MakeInspireData(1, TEXT("Scientist"), FHex(2, 0))).Rejection,
		EDoEActionRejection::ActionDieUsed);
	TestEqual(TEXT("An upgraded tile is refused"),
		Test.Act(DoE::Tags::Event_Action_Inspire, FInspireTest::MakeInspireData(2, TEXT("Scientist"), InspireFarmHex)).Rejection,
		EDoEActionRejection::AlreadyUpgraded);
	TestEqual(TEXT("Those refusals keep the remaining Scientist"), Test.Player().GetGreatPeople().Num(), 1);
	return true;
}

#endif
