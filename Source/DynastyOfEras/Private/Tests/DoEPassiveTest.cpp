#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	float VictoryPointsOf(const ADoEPlayerState* Player)
	{
		return FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetVictoryPointsAttribute());
	}

	/** An end-game scoring Passive worth VictoryPoints, with no condition. */
	FDoEPassive FixedEndGameScore(int32 VictoryPoints)
	{
		FDoEPassive Passive;
		Passive.Kind = EDoEPassiveKind::EndGameScore;
		Passive.VictoryPoints = VictoryPoints;
		return Passive;
	}

	/** An end-game scoring Passive worth VictoryPoints per placed tile of Category. */
	FDoEPassive EndGameScorePer(EDoETileCategory Category, int32 VictoryPoints)
	{
		FDoEPassive Passive = FixedEndGameScore(VictoryPoints);
		Passive.Condition = EDoEPassiveCondition::TileCategory;
		Passive.ConditionCategory = Category;
		return Passive;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPassiveFixedEndGameScoreTest, "DynastyOfEras.Game.GameMode.Passive.FixedEndGameScoreIsPaidAtGameEnd",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPassiveFixedEndGameScoreTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.ScoreOnlyPassives();
	UDoETileDefinition* Wonder = Test.AddTile(TEXT("Pyramid"), EDoETileCategory::Wonder);
	Wonder->Passive = FixedEndGameScore(6);
	if (!TestTrue(TEXT("The game starts with a Wonder that has a Passive"), Test.StartGame()))
	{
		return false;
	}
	ADoEPlayerState* Owner = Test.GameState->GetPlayOrder()[0];
	ADoEPlayerState* Other = Test.GameState->GetPlayOrder()[1];
	FDoEGameTestWorld::Place(Owner, Wonder, FHex(1, 0));

	// One Era: 3 Rounds x 2 Laps x 2 Players.
	for (int32 Turn = 0; Turn < 12; ++Turn)
	{
		Test.TimeOutActive();
	}
	TestEqual(TEXT("An Era end does not pay end-game scoring"), VictoryPointsOf(Owner), 0.f);

	Test.PlayToGameEnd();
	TestEqual(TEXT("The game is over"), Test.GameState->GetProgress().Phase, EDoEGamePhase::GameOver);
	TestEqual(TEXT("The Wonder's Passive pays its Victory Points at the end of the game"), VictoryPointsOf(Owner), 6.f);
	TestEqual(TEXT("A Player without the Wonder scores nothing"), VictoryPointsOf(Other), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPassiveCategoryEndGameScoreTest, "DynastyOfEras.Game.GameMode.Passive.EndGameScoreCountsTilesOfItsCategory",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPassiveCategoryEndGameScoreTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.ScoreOnlyPassives();
	UDoETileDefinition* Monastery = Test.AddTile(TEXT("Monastery"), EDoETileCategory::Building);
	Monastery->Passive = EndGameScorePer(EDoETileCategory::Building, 2);
	UDoETileDefinition* Temple = Test.AddTile(TEXT("Temple"), EDoETileCategory::Building);
	UDoETileDefinition* Farm = Test.GameMode->Eras[0]->MarketTiles[0].Tile;
	Test.StartGame();
	ADoEPlayerState* Owner = Test.GameState->GetPlayOrder()[0];
	FDoEGameTestWorld::Place(Owner, Monastery, FHex(1, 0));
	FDoEGameTestWorld::Place(Owner, Temple, FHex(-1, 0));
	FDoEGameTestWorld::Place(Owner, Farm, FHex(0, 1));
	FDoEGameTestWorld::Place(Owner, Farm, FHex(0, -1));

	Test.PlayToGameEnd();
	TestEqual(TEXT("Two Buildings, the Monastery itself and the Temple, score 2 each; Developments do not count"),
		VictoryPointsOf(Owner), 4.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPassiveOncePerTypeTest, "DynastyOfEras.Game.GameMode.Passive.SameTypeAppliesOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPassiveOncePerTypeTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.ScoreOnlyPassives();
	UDoETileDefinition* Theater = Test.AddTile(TEXT("Theater"), EDoETileCategory::Building);
	Theater->Passive = EndGameScorePer(EDoETileCategory::Settlement, 2);
	UDoETileDefinition* Obelisk = Test.AddTile(TEXT("Obelisk"), EDoETileCategory::Building);
	Obelisk->Passive = FixedEndGameScore(3);
	Test.StartGame();
	ADoEPlayerState* Owner = Test.GameState->GetPlayOrder()[0];
	FDoEGameTestWorld::Place(Owner, Theater, FHex(1, 0));
	FDoEGameTestWorld::Place(Owner, Theater, FHex(-1, 0));
	FDoEGameTestWorld::Place(Owner, Obelisk, FHex(0, 1));
	FDoEGameTestWorld::Place(Owner, Obelisk, FHex(0, -1));

	Test.PlayToGameEnd();
	TestEqual(TEXT("Two Theaters count the one Settlement (the Capital) once, and two Obelisks pay their 3 once"),
		VictoryPointsOf(Owner), 2.f + 3.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPassiveTypeAndTraitTest, "DynastyOfEras.Game.GameMode.Passive.EndGameScoreCountsTileTypeOrTrait",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPassiveTypeAndTraitTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.ScoreOnlyPassives();
	const FGameplayTag Mining = FGameplayTag::RequestGameplayTag(TEXT("Tile.Trait.Mining"));
	UDoETileDefinition* Farm = Test.GameMode->Eras[0]->MarketTiles[0].Tile;
	UDoETileDefinition* Quarry = Test.AddTile(TEXT("Quarry"), EDoETileCategory::Development);
	Quarry->TraitTags.AddTag(Mining);
	UDoETileDefinition* Granary = Test.AddTile(TEXT("Granary"), EDoETileCategory::Building);
	Granary->Passive = FixedEndGameScore(1);
	Granary->Passive.Condition = EDoEPassiveCondition::TileType;
	Granary->Passive.ConditionTile = Farm;
	UDoETileDefinition* Guild = Test.AddTile(TEXT("Guild"), EDoETileCategory::Building);
	Guild->Passive = FixedEndGameScore(5);
	Guild->Passive.Condition = EDoEPassiveCondition::Trait;
	Guild->Passive.ConditionTrait = Mining;
	Test.StartGame();

	ADoEPlayerState* Owner = Test.GameState->GetPlayOrder()[0];
	FDoEGameTestWorld::Place(Owner, Granary, FHex(1, 0));
	FDoEGameTestWorld::Place(Owner, Guild, FHex(-1, 0));
	FDoEGameTestWorld::Place(Owner, Farm, FHex(0, 1));
	FDoEGameTestWorld::Place(Owner, Farm, FHex(0, -1));
	FDoEGameTestWorld::Place(Owner, Quarry, FHex(1, -1));

	Test.PlayToGameEnd();
	TestEqual(TEXT("The Granary scores 1 per Farm (2), the Guild 5 per Mining tile (the Quarry, not the Farms)"),
		VictoryPointsOf(Owner), 2.f + 5.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPassiveSoldWaresTest, "DynastyOfEras.Game.GameMode.Passive.EndGameScoreCountsSoldWareKindsOrWares",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPassiveSoldWaresTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.ScoreOnlyPassives();
	UDoETileDefinition* ResearchLab = Test.AddTile(TEXT("ResearchLab"), EDoETileCategory::Building);
	ResearchLab->Passive = FixedEndGameScore(3);
	ResearchLab->Passive.Condition = EDoEPassiveCondition::SoldWareKind;
	UDoETileDefinition* Exchange = Test.AddTile(TEXT("Exchange"), EDoETileCategory::Building);
	Exchange->Passive = FixedEndGameScore(1);
	Exchange->Passive.Condition = EDoEPassiveCondition::SoldWare;
	if (!TestTrue(TEXT("The game starts with Passives that count what was Sold"), Test.StartGame()))
	{
		return false;
	}
	ADoEPlayerState* Owner = Test.GameState->GetPlayOrder()[0];
	ADoEPlayerState* Other = Test.GameState->GetPlayOrder()[1];
	FDoEGameTestWorld::Place(Owner, ResearchLab, FHex(1, 0));
	FDoEGameTestWorld::Place(Owner, ResearchLab, FHex(-1, 0));
	FDoEGameTestWorld::Place(Owner, Exchange, FHex(0, 1));
	Owner->RecordSell(TEXT("Spice"), 2);
	Owner->RecordSell(TEXT("Silk"), 1);
	Owner->RecordSell(TEXT("Spice"), 1);
	Other->RecordSell(TEXT("Spice"), 3);

	Test.PlayToGameEnd();
	TestEqual(TEXT("The Research Labs score 3 once per Sold kind (2), the Exchange 1 per Sold Ware (4)"), VictoryPointsOf(Owner), 3.f * 2 + 4.f);
	TestEqual(TEXT("Selling without those tiles scores nothing at the end"), VictoryPointsOf(Other), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPassiveLivestockKindsTest, "DynastyOfEras.Game.GameMode.Passive.EndGameScoreCountsLivestockKinds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPassiveLivestockKindsTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.ScoreOnlyPassives();
	const auto AddAnimal = [&Test](const TCHAR* Name, const TCHAR* Trait)
	{
		UDoETileDefinition* Animal = Test.AddTile(Name, EDoETileCategory::Development);
		Animal->TraitTags.AddTag(FGameplayTag::RequestGameplayTag(Trait));
		return Animal;
	};
	UDoETileDefinition* Cattle = AddAnimal(TEXT("Cattle"), TEXT("Tile.Trait.Livestock.Cattle"));
	UDoETileDefinition* Sheep = AddAnimal(TEXT("Sheep"), TEXT("Tile.Trait.Livestock.Sheep"));
	UDoETileDefinition* Quarry = AddAnimal(TEXT("Quarry"), TEXT("Tile.Trait.Mining"));
	UDoETileDefinition* Ranch = Test.AddTile(TEXT("Ranch"), EDoETileCategory::Building);
	Ranch->Passive = FixedEndGameScore(4);
	Ranch->Passive.Condition = EDoEPassiveCondition::LivestockKinds;
	if (!TestTrue(TEXT("The game starts with a Passive that counts Livestock kinds"), Test.StartGame()))
	{
		return false;
	}
	ADoEPlayerState* Owner = Test.GameState->GetPlayOrder()[0];
	FDoEGameTestWorld::Place(Owner, Ranch, FHex(1, 0));
	FDoEGameTestWorld::Place(Owner, Ranch, FHex(-1, 0));
	FDoEGameTestWorld::Place(Owner, Cattle, FHex(3, 0));
	FDoEGameTestWorld::Place(Owner, Cattle, FHex(-3, 0));
	FDoEGameTestWorld::Place(Owner, Sheep, FHex(0, 3));
	FDoEGameTestWorld::Place(Owner, Quarry, FHex(0, -3));

	Test.PlayToGameEnd();
	TestEqual(TEXT("Two Ranches score 4 once per Livestock animal kind: Cattle (twice placed) and Sheep, not the Quarry"),
		VictoryPointsOf(Owner), 2.f * 4.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPassiveCityCompletionsTest, "DynastyOfEras.Game.GameMode.Passive.EndGameScoreCountsCityCompletions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPassiveCityCompletionsTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.ScoreOnlyPassives();
	UDoETileDefinition* Village = Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
	UDoETileDefinition* Guildhall = Test.AddTile(TEXT("Guildhall"), EDoETileCategory::Building);
	Guildhall->Passive = FixedEndGameScore(2);
	Guildhall->Passive.Condition = EDoEPassiveCondition::CityCompletions;
	UDoETileDefinition* Farm = Test.GameMode->Eras[0]->MarketTiles[0].Tile;
	if (!TestTrue(TEXT("The game starts with a Passive that counts City Completions"), Test.StartGame()))
	{
		return false;
	}
	ADoEPlayerState* Owner = Test.GameState->GetPlayOrder()[0];
	FDoEGameTestWorld::Place(Owner, Guildhall, FHex(1, 0));
	FDoEGameTestWorld::Place(Owner, Guildhall, FHex(-1, 0));
	// A Village on the edge, its City Ring of three hexes on the Territory filled: one City Completion.
	FDoEGameTestWorld::Place(Owner, Village, FHex(3, 0));
	FDoEGameTestWorld::Place(Owner, Farm, FHex(2, 0));
	FDoEGameTestWorld::Place(Owner, Farm, FHex(3, -1));
	FDoEGameTestWorld::Place(Owner, Farm, FHex(2, 1));
	// A Village whose City Ring is not filled: no City Completion.
	FDoEGameTestWorld::Place(Owner, Village, FHex(-3, 0));

	Test.PlayToGameEnd();
	TestEqual(TEXT("Two Guildhalls score 2 once per City Completion; the open Village and the Capital do not count"),
		VictoryPointsOf(Owner), 2.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPassiveDecidesWinnerTest, "DynastyOfEras.Game.GameMode.Passive.EndGameScoreDecidesWinner",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPassiveDecidesWinnerTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.ScoreOnlyPassives();
	UDoETileDefinition* Wonder = Test.AddTile(TEXT("Pyramid"), EDoETileCategory::Wonder);
	Wonder->Passive = FixedEndGameScore(1);
	Test.StartGame();
	ADoEPlayerState* Owner = Test.GameState->GetPlayOrder()[0];
	ADoEPlayerState* Rich = Test.GameState->GetPlayOrder()[1];
	FDoEGameTestWorld::Place(Owner, Wonder, FHex(1, 0));
	// Without the Passive the Players would tie on Victory Points and City Completions, and the richer would win.
	DoE::Rules::FPlayerStock Gold;
	Gold.Resources.Gold = 50;
	DoE::GAS::ApplyStockChange(*Rich->GetAbilitySystemComponent(), Gold);

	Test.PlayToGameEnd();
	TestTrue(TEXT("The Passive's Victory Point makes its owner the only winner"),
		Test.GameState->GetWinners().Num() == 1 && Test.GameState->GetWinners()[0] == Owner);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPassiveInvalidRefusesStartTest, "DynastyOfEras.Game.GameMode.Passive.InvalidPassiveRefusesStart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPassiveInvalidRefusesStartTest::RunTest(const FString& Parameters)
{
	const auto RefusesStart = [this](const TCHAR* What, TFunctionRef<void(FDoEPassive&)> Break)
	{
		FDoEGameTestWorld Test(2);
		UDoETileDefinition* Wonder = Test.AddTile(TEXT("Pyramid"), EDoETileCategory::Wonder);
		Wonder->Passive = FixedEndGameScore(6);
		Break(Wonder->Passive);
		TestFalse(What, Test.StartGame());
		TestEqual(TEXT("Nothing is in progress"), Test.GameState->GetProgress().Phase, EDoEGamePhase::WaitingToStart);
	};
	RefusesStart(TEXT("A Passive worth 0 Victory Points refuses the start"), [](FDoEPassive& Passive) { Passive.VictoryPoints = 0; });
	RefusesStart(TEXT("A tile type condition naming no tile refuses the start"),
		[](FDoEPassive& Passive) { Passive.Condition = EDoEPassiveCondition::TileType; });
	RefusesStart(TEXT("A Trait condition naming no Trait refuses the start"),
		[](FDoEPassive& Passive) { Passive.Condition = EDoEPassiveCondition::Trait; });
	RefusesStart(TEXT("A Trait condition naming a tag outside Tile.Trait refuses the start"), [](FDoEPassive& Passive)
	{
		Passive.Condition = EDoEPassiveCondition::Trait;
		Passive.ConditionTrait = DoE::Tags::Tile_Category_Building;
	});
	return true;
}

#endif
