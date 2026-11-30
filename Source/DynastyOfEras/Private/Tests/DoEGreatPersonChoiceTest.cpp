#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Data/DoEGameRulesDefinition.h"
#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** A Settlement at a corner of the Territory: its City Ring is the three hexes below. */
	const FHex SettlementHex(3, 0);
	const FHex RingHexes[] = { FHex(2, 0), FHex(3, -1), FHex(2, 1) };

	constexpr int32 GreatPersonGold = 4;
	constexpr int32 GreatPersonPopulation = 3;

	const TArray<FName> ThreeGreatPeople = { TEXT("Scholar"), TEXT("Polymath"), TEXT("MasterBuilder") };

	/**
	 * A game ready to start: a Settlement type, the Great People named, and rules data giving GreatPersonGold or
	 * GreatPersonPopulation for a spent Great Person.
	 */
	void SetUpGame(const FDoEGameTestWorld& Test, const TArray<FName>& GreatPeople = ThreeGreatPeople)
	{
		Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
		for (const FName GreatPerson : GreatPeople)
		{
			Test.AddGreatPerson(*GreatPerson.ToString());
		}
		UDoEGameRulesDefinition* Rules = NewObject<UDoEGameRulesDefinition>(Test.GameMode);
		Rules->GreatPersonGold = GreatPersonGold;
		Rules->GreatPersonPopulation = GreatPersonPopulation;
		Test.GameMode->GameRules = Rules;
	}

	UDoETileDefinition* TileOf(const FDoEGameTestWorld& Test, const TCHAR* Name)
	{
		for (const FDoEEraMarketEntry& Entry : Test.GameMode->Eras[0]->MarketTiles)
		{
			if (Entry.Tile->GetTileId() == Name)
			{
				return Entry.Tile;
			}
		}
		return nullptr;
	}

	/**
	 * The active Player completes a city: a Settlement with two of its three City Ring hexes filled, then a Farm
	 * Built with Action Die 1 on the last one. Returns the Build's result.
	 */
	FDoEActionResult CompleteCity(const FDoEGameTestWorld& Test)
	{
		ADoEPlayerState* Player = Test.Active();
		const UDoETileDefinition* Farm = TileOf(Test, TEXT("Farm"));
		FDoEGameTestWorld::Place(Player, TileOf(Test, TEXT("Village")), SettlementHex);
		FDoEGameTestWorld::Place(Player, Farm, RingHexes[0]);
		FDoEGameTestWorld::Place(Player, Farm, RingHexes[1]);
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 1);
		Player->GetMutableHoldingArea().Add(Farm->GetTileId());

		FDoEActionTargetData Build = FDoEGameTestWorld::Die(1);
		Build.HoldingAreaSlot = 1;
		Build.SetTargetHex(RingHexes[2]);
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle());
	}

	FDoEActionResult Choose(ADoEPlayerState* Player, EDoEGreatPersonChoice Choice)
	{
		FDoEActionTargetData Data;
		Data.GreatPersonChoice = Choice;
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_ChooseGreatPerson, Data.MakeHandle());
	}

	const TArray<FName>& ChoicesShown(const FDoEGameTestWorld& Test)
	{
		return Test.GameState->GetProgress().GreatPersonChoices;
	}

	DoE::Rules::FPlayerStock StockOf(const ADoEPlayerState* Player)
	{
		return DoE::GAS::GetStock(*Player->GetAbilitySystemComponent());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonCityCompletionTest, "DynastyOfEras.Game.GameMode.GreatPerson.CityCompletionLeavesChoice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonCityCompletionTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	SetUpGame(Test);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Player = Test.Active();
	TestEqual(TEXT("No choice is shown before a City Completion"), ChoicesShown(Test).Num(), 0);

	if (!TestTrue(TEXT("The Build completes a city"), CompleteCity(Test).IsActivated()))
	{
		return false;
	}
	TestTrue(TEXT("The choice keeps the turn although the Lap's Action Die is spent"), Test.Active() == Player);
	if (!TestEqual(TEXT("The progress shows one Great Person to choose for"), ChoicesShown(Test).Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("It is one of the game's Great People"), ThreeGreatPeople.Contains(ChoicesShown(Test)[0]));

	const DoE::Rules::FPlayerStock Before = StockOf(Player);
	TestTrue(TEXT("The Player spends it for Gold"), Choose(Player, EDoEGreatPersonChoice::Gold).IsActivated());
	TestEqual(TEXT("Gold gives the fixed Gold amount"), StockOf(Player).Resources.Gold, Before.Resources.Gold + GreatPersonGold);
	TestEqual(TEXT("And no Population"), StockOf(Player).Population, Before.Population);
	TestFalse(TEXT("With the choice made, the turn passes"), Test.Active() == Player);
	TestEqual(TEXT("No choice is shown any more"), ChoicesShown(Test).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonPopulationTest, "DynastyOfEras.Game.GameMode.GreatPerson.PopulationGivesFixedAmount",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonPopulationTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	SetUpGame(Test);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Player = Test.Active();
	CompleteCity(Test);

	const DoE::Rules::FPlayerStock Before = StockOf(Player);
	TestTrue(TEXT("The Player spends it for Population"), Choose(Player, EDoEGreatPersonChoice::Population).IsActivated());
	TestEqual(TEXT("Population gives the fixed Population amount"), StockOf(Player).Population, Before.Population + GreatPersonPopulation);
	TestEqual(TEXT("And no Gold"), StockOf(Player).Resources.Gold, Before.Resources.Gold);
	TestFalse(TEXT("The turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonTimeoutTest, "DynastyOfEras.Game.GameMode.GreatPerson.TimeoutTakesGold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonTimeoutTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	SetUpGame(Test);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Player = Test.Active();
	CompleteCity(Test);
	const DoE::Rules::FPlayerStock Before = StockOf(Player);

	// A timer set this frame starts counting on the timer manager's next tick.
	Test.AdvanceTimers(0.f);
	Test.AdvanceTimers(Test.GameMode->ActionTimeLimitSeconds - 1.f);
	TestTrue(TEXT("The choice waits until its time runs out"), Test.Active() == Player);
	Test.AdvanceTimers(2.f);
	TestEqual(TEXT("A choice that runs out of time takes Gold"), StockOf(Player).Resources.Gold, Before.Resources.Gold + GreatPersonGold);
	TestEqual(TEXT("Not Population"), StockOf(Player).Population, Before.Population);
	TestFalse(TEXT("And the turn goes on to the next Player"), Test.Active() == Player);
	TestEqual(TEXT("No choice is left"), ChoicesShown(Test).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonRejectsTest, "DynastyOfEras.Game.GameMode.GreatPerson.RejectsChoiceWithoutGreatPerson",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonRejectsTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	SetUpGame(Test);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Player = Test.Active();
	const DoE::Rules::FPlayerStock Before = StockOf(Player);

	TestEqual(TEXT("A choice with no Great Person to choose for is refused"), Choose(Player, EDoEGreatPersonChoice::Gold).Rejection,
		EDoEActionRejection::NoGreatPersonChoice);
	TestEqual(TEXT("It gives nothing"), StockOf(Player), Before);
	TestTrue(TEXT("The turn stays"), Test.Active() == Player);
	TestFalse(TEXT("No Action Die is spent"), FDoEGameTestWorld::HasTag(Player, DoE::Tags::State_ActionDie_1_Used));

	CompleteCity(Test);
	const DoE::Rules::FPlayerStock AfterBuild = StockOf(Player);
	TestEqual(TEXT("Choosing nothing is refused"), Choose(Player, EDoEGreatPersonChoice::None).Rejection,
		EDoEActionRejection::GreatPersonChoiceNotAllowed);
	TestEqual(TEXT("It gives nothing"), StockOf(Player), AfterBuild);
	TestEqual(TEXT("The choice still waits"), ChoicesShown(Test).Num(), 1);

	ADoEPlayerState* Waiting = Test.Waiting();
	TestEqual(TEXT("A Player whose turn it is not cannot choose"), Choose(Waiting, EDoEGreatPersonChoice::Gold).Rejection,
		EDoEActionRejection::TurnNotActive);
	TestEqual(TEXT("The choice still waits for the active Player"), ChoicesShown(Test).Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonPoolEmptyTest, "DynastyOfEras.Game.GameMode.GreatPerson.EmptyPoolGivesOnlyVictoryPoints",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonPoolEmptyTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	SetUpGame(Test, { TEXT("Scholar") });
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* First = Test.Active();
	CompleteCity(Test);
	TestEqual(TEXT("The first City Completion earns the only Great Person"), ChoicesShown(Test), TArray<FName>{ TEXT("Scholar") });
	Choose(First, EDoEGreatPersonChoice::Gold);

	ADoEPlayerState* Second = Test.Active();
	const int32 PointsBefore = StockOf(Second).VictoryPoints;
	if (!TestTrue(TEXT("The second Player completes a city"), CompleteCity(Test).IsActivated()))
	{
		return false;
	}
	TestTrue(TEXT("The City Completion still scores Victory Points"), StockOf(Second).VictoryPoints > PointsBefore);
	TestEqual(TEXT("No Great Person is left to earn"), ChoicesShown(Test).Num(), 0);
	TestFalse(TEXT("So the turn passes at once"), Test.Active() == Second);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonSameSeedTest, "DynastyOfEras.Game.GameMode.GreatPerson.SameSeedEarnsSameGreatPerson",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonSameSeedTest::RunTest(const FString& Parameters)
{
	TArray<FName> Earned[2];
	for (TArray<FName>& Choices : Earned)
	{
		FDoEGameTestWorld Test(2, 99);
		SetUpGame(Test);
		Test.GameMode->StartDynastyGame();
		CompleteCity(Test);
		Choices = ChoicesShown(Test);
	}
	TestEqual(TEXT("A game with the same seed earns the same Great Person"), Earned[0], Earned[1]);
	TestEqual(TEXT("One was earned"), Earned[0].Num(), 1);
	return true;
}

#endif
