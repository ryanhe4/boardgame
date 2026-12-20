#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	DoE::Rules::FPlayerStock EraEndStockOf(const ADoEPlayerState* Player)
	{
		return DoE::GAS::GetStock(*Player->GetAbilitySystemComponent());
	}

	/** "Era end: 1 Population for each Mining tile", like the Mine's. */
	FDoEPassive PopulationPerMiningTile()
	{
		FDoEPassive Passive;
		Passive.Kind = EDoEPassiveKind::EraEndIncome;
		Passive.Condition = EDoEPassiveCondition::Trait;
		Passive.ConditionTrait = FGameplayTag::RequestGameplayTag(TEXT("Tile.Trait.Mining"));
		Passive.BonusPopulation = 1;
		return Passive;
	}

	/** Adds a Development with the Mining Trait. */
	UDoETileDefinition* AddMiningTile(const FDoEGameTestWorld& Test, const TCHAR* Name)
	{
		UDoETileDefinition* Tile = Test.AddTile(Name, EDoETileCategory::Development);
		Tile->TraitTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Tile.Trait.Mining")));
		return Tile;
	}

	/** Starts a two-Player game and plays it up to the last turn of Era; each Era is 3 Rounds of four turns. */
	bool PlayToLastTurnOfEra(const FDoEGameTestWorld& Test, EDoEEra Era = EDoEEra::Ancient)
	{
		if (!Test.StartGame())
		{
			return false;
		}
		for (int32 Turn = 0; Turn < 12 * static_cast<int32>(Era) + 11; ++Turn)
		{
			Test.GrowActive();
		}
		return Test.GameState->GetProgress().Era == Era && Test.Active() != nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEEraEndIncomePerTileTest, "DynastyOfEras.Game.GameMode.Passive.EraEndIncome.PaysPerMatchingTileWithProduction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEEraEndIncomePerTileTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoETileDefinition* Farm = Test.GameMode->Eras[0]->MarketTiles[0].Tile;
	UDoETileDefinition* Quarry = AddMiningTile(Test, TEXT("Quarry"));
	UDoETileDefinition* Mine = AddMiningTile(Test, TEXT("Mine"));
	Mine->Production.Gold = 1;
	Mine->Passive = PopulationPerMiningTile();
	if (!TestTrue(TEXT("The game reaches the Era's last turn"), PlayToLastTurnOfEra(Test)))
	{
		return false;
	}
	// The Player who waits does nothing more this Era, so all they gain comes from its end.
	ADoEPlayerState* Owner = Test.Waiting();
	FDoEGameTestWorld::Place(Owner, Mine, FHex(1, 0));
	FDoEGameTestWorld::Place(Owner, Quarry, FHex(-1, 0));
	FDoEGameTestWorld::Place(Owner, Quarry, FHex(0, -1));
	FDoEGameTestWorld::Place(Owner, Farm, FHex(0, 1));
	const DoE::Rules::FPlayerStock Before = EraEndStockOf(Owner);
	Test.GrowActive();
	TestEqual(TEXT("The Classical Era has started"), Test.GameState->GetProgress().Era, EDoEEra::Classical);
	const DoE::Rules::FPlayerStock After = EraEndStockOf(Owner);
	TestEqual(TEXT("1 Population for the Mine and each of the two Quarries, none for the Farm"), After.Population - Before.Population, 3);
	TestEqual(TEXT("The Mine's Production is paid as well"), After.Resources.Gold - Before.Resources.Gold, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEEraEndIncomeOncePerTypeTest, "DynastyOfEras.Game.GameMode.Passive.EraEndIncome.SameTypeAppliesOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEEraEndIncomeOncePerTypeTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoETileDefinition* Farm = Test.GameMode->Eras[0]->MarketTiles[0].Tile;
	UDoETileDefinition* Mill = Test.AddTile(TEXT("Mill"), EDoETileCategory::Building);
	Mill->Passive.Kind = EDoEPassiveKind::EraEndIncome;
	Mill->Passive.Condition = EDoEPassiveCondition::TileType;
	Mill->Passive.ConditionTile = Farm;
	Mill->Passive.BonusResources.Food = 2;
	Mill->Passive.BonusResources.Luxuries = 1;
	if (!TestTrue(TEXT("The game reaches the Era's last turn"), PlayToLastTurnOfEra(Test)))
	{
		return false;
	}
	ADoEPlayerState* Owner = Test.Waiting();
	FDoEGameTestWorld::Place(Owner, Mill, FHex(1, 0));
	FDoEGameTestWorld::Place(Owner, Mill, FHex(-1, 0));
	FDoEGameTestWorld::Place(Owner, Farm, FHex(0, 1));
	FDoEGameTestWorld::Place(Owner, Farm, FHex(0, -1));
	const DoE::Rules::FPlayerStock Before = EraEndStockOf(Owner);
	Test.GrowActive();
	const DoE::Rules::FPlayerStock After = EraEndStockOf(Owner);
	TestEqual(TEXT("Two Mills, one tile type, give 2 Food for each of the two Farms once"), After.Resources.Food - Before.Resources.Food, 4);
	TestEqual(TEXT("and 1 Luxuries for each"), After.Resources.Luxuries - Before.Resources.Luxuries, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEEraEndIncomeLastTurnTest, "DynastyOfEras.Game.GameMode.Passive.EraEndIncome.TileBuiltOnTheLastTurnPaysThatEra",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEEraEndIncomeLastTurnTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoETileDefinition* Mine = AddMiningTile(Test, TEXT("Mine"));
	Mine->Passive = PopulationPerMiningTile();
	if (!TestTrue(TEXT("The game reaches the Era's last turn"), PlayToLastTurnOfEra(Test)))
	{
		return false;
	}
	ADoEPlayerState* Builder = Test.Active();
	FDoEGameTestWorld::ClaimGoldenAge(Builder, EDoEGoldenAgeChoice::Gold);
	Builder->GetMutableHoldingArea().Add(Mine->GetTileId(), Builder->GetRuleModifiers().HoldingAreaSlots);
	Builder->PublishPlayerMirrors();
	const int32 Before = EraEndStockOf(Builder).Population;
	// Action Die 1 went on the Lap 1 Grow.
	FDoEActionTargetData Build = FDoEGameTestWorld::Die(2);
	Build.HoldingAreaSlot = 1;
	Build.SetTargetHex(FHex(1, 0));
	TestTrue(TEXT("The Mine is Built"), Builder->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle()).IsActivated());
	TestEqual(TEXT("That Build ended the Era"), Test.GameState->GetProgress().Era, EDoEEra::Classical);
	TestEqual(TEXT("The Mine counts itself at once"), EraEndStockOf(Builder).Population - Before, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEEraEndIncomeLastEraTest, "DynastyOfEras.Game.GameMode.Passive.EraEndIncome.LastEraPaysAsTheGameEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEEraEndIncomeLastEraTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoETileDefinition* Farm = Test.GameMode->Eras[0]->MarketTiles[0].Tile;
	UDoETileDefinition* Treasury = Test.AddTile(TEXT("Treasury"), EDoETileCategory::Building);
	Treasury->Passive.Kind = EDoEPassiveKind::EraEndIncome;
	Treasury->Passive.Condition = EDoEPassiveCondition::TileCategory;
	Treasury->Passive.ConditionCategory = EDoETileCategory::Development;
	Treasury->Passive.BonusResources.Gold = 3;
	if (!TestTrue(TEXT("The game reaches its last turn"), PlayToLastTurnOfEra(Test, EDoEEra::Industrial)))
	{
		return false;
	}
	ADoEPlayerState* Owner = Test.Waiting();
	FDoEGameTestWorld::Place(Owner, Treasury, FHex(1, 0));
	FDoEGameTestWorld::Place(Owner, Farm, FHex(0, 1));
	FDoEGameTestWorld::Place(Owner, Farm, FHex(0, -1));
	const int32 Before = EraEndStockOf(Owner).Resources.Gold;
	Test.GrowActive();
	TestEqual(TEXT("The game is over"), Test.GameState->GetProgress().Phase, EDoEGamePhase::GameOver);
	TestEqual(TEXT("3 Gold for each of the two Developments, none for the Treasury, a Building"),
		EraEndStockOf(Owner).Resources.Gold - Before, 6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEEraEndIncomeInvalidTest, "DynastyOfEras.Game.GameMode.Passive.EraEndIncome.InvalidIncomeRefusesStart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEEraEndIncomeInvalidTest::RunTest(const FString& Parameters)
{
	const auto Starts = [](TFunctionRef<void(FDoEPassive&)> Change)
	{
		FDoEGameTestWorld Test(2);
		UDoETileDefinition* Mine = AddMiningTile(Test, TEXT("Mine"));
		Mine->Passive = PopulationPerMiningTile();
		Change(Mine->Passive);
		return Test.StartGame();
	};
	TestTrue(TEXT("The valid income starts"), Starts([](FDoEPassive&) {}));
	TestFalse(TEXT("No income refuses the start"), Starts([](FDoEPassive& Passive) { Passive.BonusPopulation = 0; }));
	TestFalse(TEXT("A negative amount refuses the start"), Starts([](FDoEPassive& Passive) { Passive.BonusResources.Gold = -1; }));
	TestFalse(TEXT("No condition, so nothing to count, refuses the start"),
		Starts([](FDoEPassive& Passive) { Passive.Condition = EDoEPassiveCondition::None; }));
	TestFalse(TEXT("Counting Sales instead of tiles refuses the start"),
		Starts([](FDoEPassive& Passive) { Passive.Condition = EDoEPassiveCondition::SoldWare; }));
	return true;
}

#endif
