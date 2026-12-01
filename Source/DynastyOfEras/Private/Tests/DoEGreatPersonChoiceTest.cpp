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
	const FHex CornerSettlementHex(3, 0);
	const FHex CornerRingHexes[] = { FHex(2, 0), FHex(3, -1), FHex(2, 1) };

	constexpr int32 SpentForGold = 4;
	constexpr int32 SpentForPopulation = 3;

	const TArray<FName> GreatPeopleForChoice = { TEXT("Scholar"), TEXT("Polymath"), TEXT("MasterBuilder") };

	/**
	 * A game ready to start: a Settlement type, the Great People named, and rules data giving SpentForGold or
	 * SpentForPopulation for a spent Great Person.
	 */
	void SetUpGreatPersonGame(const FDoEGameTestWorld& Test, const TArray<FName>& GreatPeople = GreatPeopleForChoice)
	{
		Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
		for (const FName GreatPerson : GreatPeople)
		{
			Test.AddGreatPerson(*GreatPerson.ToString());
		}
		Test.GameMode->GameRules->GreatPersonGold = SpentForGold;
		Test.GameMode->GameRules->GreatPersonPopulation = SpentForPopulation;
	}

	UDoETileDefinition* GreatPersonTestTileOf(const FDoEGameTestWorld& Test, const TCHAR* Name)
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
	FDoEActionResult CompleteCornerCity(const FDoEGameTestWorld& Test)
	{
		ADoEPlayerState* Player = Test.Active();
		const UDoETileDefinition* Farm = GreatPersonTestTileOf(Test, TEXT("Farm"));
		FDoEGameTestWorld::Place(Player, GreatPersonTestTileOf(Test, TEXT("Village")), CornerSettlementHex);
		FDoEGameTestWorld::Place(Player, Farm, CornerRingHexes[0]);
		FDoEGameTestWorld::Place(Player, Farm, CornerRingHexes[1]);
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 1);
		Player->GetMutableHoldingArea().Add(Farm->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);

		FDoEActionTargetData Build = FDoEGameTestWorld::Die(1);
		Build.HoldingAreaSlot = 1;
		Build.SetTargetHex(CornerRingHexes[2]);
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle());
	}

	FDoEActionResult ChooseGreatPerson(ADoEPlayerState* Player, EDoEGreatPersonChoice Choice)
	{
		FDoEActionTargetData Data;
		Data.GreatPersonChoice = Choice;
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_ChooseGreatPerson, Data.MakeHandle());
	}

	const TArray<FName>& GreatPersonChoicesShown(const FDoEGameTestWorld& Test)
	{
		return Test.GameState->GetProgress().GreatPersonChoices;
	}

	DoE::Rules::FPlayerStock ChoiceStockOf(const ADoEPlayerState* Player)
	{
		return DoE::GAS::GetStock(*Player->GetAbilitySystemComponent());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonCityCompletionTest, "DynastyOfEras.Game.GameMode.GreatPerson.CityCompletionLeavesChoice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonCityCompletionTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	SetUpGreatPersonGame(Test);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Player = Test.Active();
	TestEqual(TEXT("No choice is shown before a City Completion"), GreatPersonChoicesShown(Test).Num(), 0);

	if (!TestTrue(TEXT("The Build completes a city"), CompleteCornerCity(Test).IsActivated()))
	{
		return false;
	}
	TestTrue(TEXT("The choice keeps the turn although the Lap's Action Die is spent"), Test.Active() == Player);
	if (!TestEqual(TEXT("The progress shows one Great Person to choose for"), GreatPersonChoicesShown(Test).Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("It is one of the game's Great People"), GreatPeopleForChoice.Contains(GreatPersonChoicesShown(Test)[0]));

	const DoE::Rules::FPlayerStock Before = ChoiceStockOf(Player);
	TestTrue(TEXT("The Player spends it for Gold"), ChooseGreatPerson(Player, EDoEGreatPersonChoice::Gold).IsActivated());
	TestEqual(TEXT("Gold gives the fixed Gold amount"), ChoiceStockOf(Player).Resources.Gold, Before.Resources.Gold + SpentForGold);
	TestEqual(TEXT("And no Population"), ChoiceStockOf(Player).Population, Before.Population);
	TestFalse(TEXT("With the choice made, the turn passes"), Test.Active() == Player);
	TestEqual(TEXT("No choice is shown any more"), GreatPersonChoicesShown(Test).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoESpentForPopulationTest, "DynastyOfEras.Game.GameMode.GreatPerson.PopulationGivesFixedAmount",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoESpentForPopulationTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	SetUpGreatPersonGame(Test);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Player = Test.Active();
	CompleteCornerCity(Test);

	const DoE::Rules::FPlayerStock Before = ChoiceStockOf(Player);
	TestTrue(TEXT("The Player spends it for Population"), ChooseGreatPerson(Player, EDoEGreatPersonChoice::Population).IsActivated());
	TestEqual(TEXT("Population gives the fixed Population amount"), ChoiceStockOf(Player).Population, Before.Population + SpentForPopulation);
	TestEqual(TEXT("And no Gold"), ChoiceStockOf(Player).Resources.Gold, Before.Resources.Gold);
	TestFalse(TEXT("The turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonTimeoutTest, "DynastyOfEras.Game.GameMode.GreatPerson.TimeoutTakesGold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonTimeoutTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	SetUpGreatPersonGame(Test);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Player = Test.Active();
	CompleteCornerCity(Test);
	const DoE::Rules::FPlayerStock Before = ChoiceStockOf(Player);

	// A timer set this frame starts counting on the timer manager's next tick.
	Test.AdvanceTimers(0.f);
	Test.AdvanceTimers(Test.GameMode->ActionTimeLimitSeconds - 1.f);
	TestTrue(TEXT("The choice waits until its time runs out"), Test.Active() == Player);
	Test.AdvanceTimers(2.f);
	TestEqual(TEXT("A choice that runs out of time takes Gold"), ChoiceStockOf(Player).Resources.Gold, Before.Resources.Gold + SpentForGold);
	TestEqual(TEXT("Not Population"), ChoiceStockOf(Player).Population, Before.Population);
	TestFalse(TEXT("And the turn goes on to the next Player"), Test.Active() == Player);
	TestEqual(TEXT("No choice is left"), GreatPersonChoicesShown(Test).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonRejectsTest, "DynastyOfEras.Game.GameMode.GreatPerson.RejectsChoiceWithoutGreatPerson",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonRejectsTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	SetUpGreatPersonGame(Test);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Player = Test.Active();
	const DoE::Rules::FPlayerStock Before = ChoiceStockOf(Player);

	TestEqual(TEXT("A choice with no Great Person to choose for is refused"), ChooseGreatPerson(Player, EDoEGreatPersonChoice::Gold).Rejection,
		EDoEActionRejection::NoGreatPersonChoice);
	TestEqual(TEXT("It gives nothing"), ChoiceStockOf(Player), Before);
	TestTrue(TEXT("The turn stays"), Test.Active() == Player);
	TestFalse(TEXT("No Action Die is spent"), FDoEGameTestWorld::HasTag(Player, DoE::Tags::State_ActionDie_1_Used));

	CompleteCornerCity(Test);
	const DoE::Rules::FPlayerStock AfterBuild = ChoiceStockOf(Player);
	TestEqual(TEXT("Choosing nothing is refused"), ChooseGreatPerson(Player, EDoEGreatPersonChoice::None).Rejection,
		EDoEActionRejection::GreatPersonChoiceNotAllowed);
	TestEqual(TEXT("It gives nothing"), ChoiceStockOf(Player), AfterBuild);
	TestEqual(TEXT("The choice still waits"), GreatPersonChoicesShown(Test).Num(), 1);

	ADoEPlayerState* Waiting = Test.Waiting();
	TestEqual(TEXT("A Player whose turn it is not cannot choose"), ChooseGreatPerson(Waiting, EDoEGreatPersonChoice::Gold).Rejection,
		EDoEActionRejection::TurnNotActive);
	TestEqual(TEXT("The choice still waits for the active Player"), GreatPersonChoicesShown(Test).Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonChoiceHoldsTurnTest, "DynastyOfEras.Game.GameMode.GreatPerson.PendingChoiceRefusesOtherActions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonChoiceHoldsTurnTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	SetUpGreatPersonGame(Test);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Player = Test.Active();
	if (!TestTrue(TEXT("The Build completes a city"), CompleteCornerCity(Test).IsActivated()))
	{
		return false;
	}
	// One Free Action left after the choice keeps the turn, so the test can show actions are allowed again.
	Test.GameMode->GrantFreeActions(*Player, 1);
	const UDoETileDefinition* Farm = GreatPersonTestTileOf(Test, TEXT("Farm"));
	Player->GetMutableHoldingArea().Add(Farm->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
	const DoE::Rules::FPlayerStock Before = ChoiceStockOf(Player);

	FDoEActionTargetData Build = FDoEGameTestWorld::Die(2);
	Build.HoldingAreaSlot = 1;
	Build.SetTargetHex(FHex(1, 0));
	TestEqual(TEXT("A Build with the unused Action Die is refused while a choice waits"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle()).Rejection, EDoEActionRejection::GreatPersonChoicePending);
	FDoEActionTargetData Acquire = FDoEGameTestWorld::Die(2);
	Acquire.MarketSector = 1;
	Acquire.MarketTile = Farm->GetTileId();
	TestEqual(TEXT("So is an Acquire"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Acquire, Acquire.MakeHandle()).Rejection, EDoEActionRejection::GreatPersonChoicePending);
	FDoEActionTargetData FreeGrow;
	FreeGrow.bFreeAction = true;
	FreeGrow.FreeActionValue = 1;
	TestEqual(TEXT("So is a Free Action"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Grow, FreeGrow.MakeHandle()).Rejection, EDoEActionRejection::GreatPersonChoicePending);
	TestEqual(TEXT("And declining one"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_DeclineFreeAction, FDoEActionTargetData().MakeHandle()).Rejection,
		EDoEActionRejection::GreatPersonChoicePending);

	TestEqual(TEXT("Nothing is gained or paid"), ChoiceStockOf(Player), Before);
	TestFalse(TEXT("Action Die 2 stays unused"), FDoEGameTestWorld::HasTag(Player, DoE::Tags::State_ActionDie_2_Used));
	TestEqual(TEXT("The Holding Area keeps the Farm"), Player->GetHoldingArea().GetSlot(1), Farm->GetTileId());
	TestTrue(TEXT("Nothing is Built"), Player->GetTerritory()->GetTile(FHex(1, 0)) == nullptr);
	TestEqual(TEXT("The Free Action is still left"), Test.GameMode->GetFreeActions(*Player), 1);
	TestEqual(TEXT("The choice still waits"), GreatPersonChoicesShown(Test).Num(), 1);

	if (!TestTrue(TEXT("Choosing goes through"), ChooseGreatPerson(Player, EDoEGreatPersonChoice::Gold).IsActivated()))
	{
		return false;
	}
	TestTrue(TEXT("The Free Action keeps the turn"), Test.Active() == Player);
	TestTrue(TEXT("Once chosen, the Free Action is allowed again"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Grow, FreeGrow.MakeHandle()).IsActivated());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonReceivedShownTest, "DynastyOfEras.Game.GameMode.GreatPerson.ReceivedGreatPeopleStayVisible",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonReceivedShownTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	SetUpGreatPersonGame(Test, { TEXT("Scholar") });
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* First = Test.Active();
	ADoEPlayerState* Second = Test.Waiting();
	TestEqual(TEXT("Nobody has received a Great Person at the start"), First->GetReceivedGreatPeople().Num(), 0);

	CompleteCornerCity(Test);
	TestEqual(TEXT("A Great Person earned shows as received before the choice"), First->GetReceivedGreatPeople(),
		TArray<FName>{ TEXT("Scholar") });
	ChooseGreatPerson(First, EDoEGreatPersonChoice::Gold);
	TestEqual(TEXT("It still shows once spent for Gold"), First->GetReceivedGreatPeople(), TArray<FName>{ TEXT("Scholar") });
	TestEqual(TEXT("The other Player received none"), Second->GetReceivedGreatPeople().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonPoolEmptyTest, "DynastyOfEras.Game.GameMode.GreatPerson.EmptyPoolGivesOnlyVictoryPoints",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonPoolEmptyTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	SetUpGreatPersonGame(Test, { TEXT("Scholar") });
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* First = Test.Active();
	CompleteCornerCity(Test);
	TestEqual(TEXT("The first City Completion earns the only Great Person"), GreatPersonChoicesShown(Test), TArray<FName>{ TEXT("Scholar") });
	ChooseGreatPerson(First, EDoEGreatPersonChoice::Gold);

	ADoEPlayerState* Second = Test.Active();
	const int32 PointsBefore = ChoiceStockOf(Second).VictoryPoints;
	if (!TestTrue(TEXT("The second Player completes a city"), CompleteCornerCity(Test).IsActivated()))
	{
		return false;
	}
	TestTrue(TEXT("The City Completion still scores Victory Points"), ChoiceStockOf(Second).VictoryPoints > PointsBefore);
	TestEqual(TEXT("No Great Person is left to earn"), GreatPersonChoicesShown(Test).Num(), 0);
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
		SetUpGreatPersonGame(Test);
		Test.GameMode->StartDynastyGame();
		CompleteCornerCity(Test);
		Choices = GreatPersonChoicesShown(Test);
	}
	TestEqual(TEXT("A game with the same seed earns the same Great Person"), Earned[0], Earned[1]);
	TestEqual(TEXT("One was earned"), Earned[0].Num(), 1);
	return true;
}

namespace
{
	/** A game whose only Great Person, Scholar, has a Passive. */
	void SetUpPantheonGame(const FDoEGameTestWorld& Test)
	{
		Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
		Test.AddGreatPerson(TEXT("Scholar"), EDoEGreatPersonPassiveKind::ExtraHoldingAreaSlot);
		Test.GameMode->GameRules->GreatPersonGold = SpentForGold;
		Test.GameMode->GameRules->GreatPersonPopulation = SpentForPopulation;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonKeepInPantheonTest, "DynastyOfEras.Game.GameMode.GreatPerson.KeepInPantheon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonKeepInPantheonTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	SetUpPantheonGame(Test);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* First = Test.Active();
	TestEqual(TEXT("A Pantheon starts empty"), First->GetPantheon().Num(), 0);
	CompleteCornerCity(Test);
	const DoE::Rules::FPlayerStock Before = ChoiceStockOf(First);

	if (!TestTrue(TEXT("The Player keeps the Great Person in their Pantheon"),
		ChooseGreatPerson(First, EDoEGreatPersonChoice::Pantheon).IsActivated()))
	{
		return false;
	}
	TestEqual(TEXT("The Pantheon holds it"), First->GetPantheon(), TArray<FName>{ TEXT("Scholar") });
	TestEqual(TEXT("Keeping it gives no Gold or Population"), ChoiceStockOf(First), Before);
	TestFalse(TEXT("With the choice made, the turn passes"), Test.Active() == First);

	ADoEPlayerState* Second = Test.Active();
	if (!TestTrue(TEXT("The second Player completes a city"), CompleteCornerCity(Test).IsActivated()))
	{
		return false;
	}
	TestEqual(TEXT("A kept Great Person does not go back to be earned again"), GreatPersonChoicesShown(Test).Num(), 0);
	TestEqual(TEXT("The second Player's Pantheon stays empty"), Second->GetPantheon().Num(), 0);
	TestEqual(TEXT("The first Player's Pantheon still holds it"), First->GetPantheon(), TArray<FName>{ TEXT("Scholar") });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonPantheonFullTest, "DynastyOfEras.Game.GameMode.GreatPerson.FullPantheonRefusesKeeping",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonPantheonFullTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	SetUpPantheonGame(Test);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Player = Test.Active();
	TestTrue(TEXT("A first Great Person is kept"), Player->KeepInPantheon(TEXT("Polymath")));
	TestTrue(TEXT("A second Great Person is kept"), Player->KeepInPantheon(TEXT("MasterBuilder")));
	const TArray<FName> FullPantheon = { TEXT("Polymath"), TEXT("MasterBuilder") };
	TestFalse(TEXT("A Pantheon holds at most two"), Player->KeepInPantheon(TEXT("Sage")));
	TestEqual(TEXT("The refused one is not kept"), Player->GetPantheon(), FullPantheon);

	CompleteCornerCity(Test);
	const DoE::Rules::FPlayerStock Before = ChoiceStockOf(Player);
	TestEqual(TEXT("Keeping a Great Person in a full Pantheon is refused"),
		ChooseGreatPerson(Player, EDoEGreatPersonChoice::Pantheon).Rejection, EDoEActionRejection::PantheonFull);
	TestEqual(TEXT("The Pantheon is unchanged"), Player->GetPantheon(), FullPantheon);
	TestEqual(TEXT("It gives nothing"), ChoiceStockOf(Player), Before);
	TestEqual(TEXT("The choice still waits"), GreatPersonChoicesShown(Test), TArray<FName>{ TEXT("Scholar") });
	TestTrue(TEXT("The turn stays"), Test.Active() == Player);

	TestTrue(TEXT("Spending it for Gold is still allowed"), ChooseGreatPerson(Player, EDoEGreatPersonChoice::Gold).IsActivated());
	TestEqual(TEXT("Gold gives the fixed Gold amount"), ChoiceStockOf(Player).Resources.Gold, Before.Resources.Gold + SpentForGold);
	TestFalse(TEXT("And the turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonWithoutPassiveTest, "DynastyOfEras.Game.GameMode.GreatPerson.OnlyPassiveCanBeKept",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonWithoutPassiveTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	SetUpGreatPersonGame(Test, { TEXT("Scholar") });
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Player = Test.Active();
	CompleteCornerCity(Test);
	const DoE::Rules::FPlayerStock Before = ChoiceStockOf(Player);

	TestEqual(TEXT("A Great Person without a Passive cannot be kept in a Pantheon"),
		ChooseGreatPerson(Player, EDoEGreatPersonChoice::Pantheon).Rejection, EDoEActionRejection::GreatPersonChoiceNotAllowed);
	TestEqual(TEXT("The Pantheon stays empty"), Player->GetPantheon().Num(), 0);
	TestEqual(TEXT("It gives nothing"), ChoiceStockOf(Player), Before);
	TestEqual(TEXT("The choice still waits"), GreatPersonChoicesShown(Test).Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonTimeoutDoesNotKeepTest, "DynastyOfEras.Game.GameMode.GreatPerson.TimeoutTakesGoldOverPantheon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonTimeoutDoesNotKeepTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	SetUpPantheonGame(Test);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Player = Test.Active();
	CompleteCornerCity(Test);
	const DoE::Rules::FPlayerStock Before = ChoiceStockOf(Player);

	Test.GameMode->HandleTurnTimeout();
	TestEqual(TEXT("A choice that runs out of time takes Gold"), ChoiceStockOf(Player).Resources.Gold, Before.Resources.Gold + SpentForGold);
	TestEqual(TEXT("Even with room in the Pantheon, it is not kept"), Player->GetPantheon().Num(), 0);
	TestFalse(TEXT("And the turn passes"), Test.Active() == Player);
	return true;
}

namespace
{
	/** A game whose only Great Person, Admiral, has a one-time effect that advances on the Play Order Track and keeps on top. */
	void SetUpOneShotGame(const FDoEGameTestWorld& Test)
	{
		Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
		Test.AddOneShotGreatPerson(TEXT("Admiral"));
		Test.GameMode->GameRules->GreatPersonGold = SpentForGold;
		Test.GameMode->GameRules->GreatPersonPopulation = SpentForPopulation;
	}

	TArray<ADoEPlayerState*> OneShotRoundOrder(const FDoEGameTestWorld& Test)
	{
		return ToRawPtrTArrayUnsafe(Test.GameState->GetProgress().RoundOrder);
	}

	/** The track mirror's place, or an empty one past the track's end. */
	FDoEPlayOrderPlace OneShotTrackPlace(const FDoEGameTestWorld& Test, int32 Place)
	{
		const TArray<FDoEPlayOrderPlace>& Track = Test.GameState->GetProgress().PlayOrderTrack;
		return Track.IsValidIndex(Place) ? Track[Place] : FDoEPlayOrderPlace();
	}

	TArray<ADoEPlayerState*> OneShotPlayersAt(const FDoEGameTestWorld& Test, int32 Place)
	{
		return ToRawPtrTArrayUnsafe(OneShotTrackPlace(Test, Place).Players);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonUseNowTest, "DynastyOfEras.Game.GameMode.GreatPerson.UseNowAdvancesAndKeepsOnTop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonUseNowTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	SetUpOneShotGame(Test);
	UDoETileDefinition* Temple = Test.AddTile(TEXT("Temple"), EDoETileCategory::Building);
	Temple->bAdvancesOnPlayOrderTrack = true;
	if (!TestTrue(TEXT("The game starts"), Test.GameMode->StartDynastyGame()))
	{
		return false;
	}
	const TArray<ADoEPlayerState*> FirstOrder = OneShotRoundOrder(Test);
	ADoEPlayerState* First = FirstOrder[0];
	ADoEPlayerState* Second = FirstOrder[1];

	Test.GrowActive();
	if (!TestTrue(TEXT("The second Player completes a city"), CompleteCornerCity(Test).IsActivated()))
	{
		return false;
	}
	TestEqual(TEXT("They earn the Admiral"), GreatPersonChoicesShown(Test), TArray<FName>{ TEXT("Admiral") });
	const DoE::Rules::FPlayerStock Before = ChoiceStockOf(Second);
	if (!TestTrue(TEXT("They use the Admiral now"), ChooseGreatPerson(Second, EDoEGreatPersonChoice::UseNow).IsActivated()))
	{
		return false;
	}
	TestEqual(TEXT("Using it gives no Gold or Population"), ChoiceStockOf(Second), Before);
	TestEqual(TEXT("A used Great Person is not kept in the Pantheon"), Second->GetPantheon().Num(), 0);
	TestEqual(TEXT("No choice is left"), GreatPersonChoicesShown(Test).Num(), 0);
	TestTrue(TEXT("The track mirror shows them one place ahead"),
		OneShotPlayersAt(Test, 0) == TArray<ADoEPlayerState*>{ First } && OneShotPlayersAt(Test, 1) == TArray<ADoEPlayerState*>{ Second });
	TestTrue(TEXT("Kept on top of that place"), OneShotTrackPlace(Test, 1).KeptOnTop == Second);
	TestTrue(TEXT("This Round's play order stays as it was"), OneShotRoundOrder(Test) == FirstOrder);

	Test.GrowActive();
	Test.GrowActive();
	TestEqual(TEXT("Round 2 has started"), Test.GameState->GetProgress().Round, 2);
	const TArray<ADoEPlayerState*> NextOrder = { Second, First };
	TestTrue(TEXT("The next Round's play order puts the Player who used the Admiral first"), OneShotRoundOrder(Test) == NextOrder);

	Test.GrowActive();
	First->GetMutableHoldingArea().Add(Temple->GetTileId(), First->GetRuleModifiers().HoldingAreaSlots);
	FDoEActionTargetData Build = FDoEGameTestWorld::Die(1);
	Build.HoldingAreaSlot = 1;
	Build.SetTargetHex(FHex(1, 0));
	if (!TestTrue(TEXT("The other Player Builds a Temple, which advances them"),
		First->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle()).IsActivated()))
	{
		return false;
	}
	const TArray<ADoEPlayerState*> KeptPlace = { Second, First };
	TestTrue(TEXT("A later Player stands just below the kept Player"), OneShotPlayersAt(Test, 1) == KeptPlace);
	TestTrue(TEXT("Who stays kept on top"), OneShotTrackPlace(Test, 1).KeptOnTop == Second);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonUseNowChoicesTest, "DynastyOfEras.Game.GameMode.GreatPerson.UseNowOnlyForOneTimeEffect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonUseNowChoicesTest::RunTest(const FString& Parameters)
{
	{
		FDoEGameTestWorld Test(2);
		SetUpOneShotGame(Test);
		Test.GameMode->StartDynastyGame();
		ADoEPlayerState* Player = Test.Active();
		CompleteCornerCity(Test);
		const DoE::Rules::FPlayerStock Before = ChoiceStockOf(Player);

		TestEqual(TEXT("A Great Person with a one-time effect cannot be kept in a Pantheon"),
			ChooseGreatPerson(Player, EDoEGreatPersonChoice::Pantheon).Rejection, EDoEActionRejection::GreatPersonChoiceNotAllowed);
		TestEqual(TEXT("The Pantheon stays empty"), Player->GetPantheon().Num(), 0);
		TestEqual(TEXT("It gives nothing"), ChoiceStockOf(Player), Before);
		TestEqual(TEXT("The choice still waits"), GreatPersonChoicesShown(Test).Num(), 1);

		Test.GameMode->HandleTurnTimeout();
		TestEqual(TEXT("A one-time Great Person's choice that runs out of time takes Gold"), ChoiceStockOf(Player).Resources.Gold,
			Before.Resources.Gold + SpentForGold);
		TestTrue(TEXT("Without using it"), OneShotPlayersAt(Test, 1).IsEmpty() && OneShotTrackPlace(Test, 0).KeptOnTop == nullptr);
	}
	{
		FDoEGameTestWorld Test(2);
		SetUpPantheonGame(Test);
		Test.GameMode->StartDynastyGame();
		ADoEPlayerState* Player = Test.Active();
		CompleteCornerCity(Test);
		const DoE::Rules::FPlayerStock Before = ChoiceStockOf(Player);

		TestEqual(TEXT("A Great Person with a Passive cannot be used now"),
			ChooseGreatPerson(Player, EDoEGreatPersonChoice::UseNow).Rejection, EDoEActionRejection::GreatPersonChoiceNotAllowed);
		TestEqual(TEXT("It gives nothing"), ChoiceStockOf(Player), Before);
		TestTrue(TEXT("Nobody advances"), OneShotPlayersAt(Test, 1).IsEmpty());
		TestEqual(TEXT("The choice still waits"), GreatPersonChoicesShown(Test).Num(), 1);
		TestTrue(TEXT("It can still be kept"), ChooseGreatPerson(Player, EDoEGreatPersonChoice::Pantheon).IsActivated());
	}
	return true;
}

#endif
