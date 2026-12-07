#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"
#include "GAS/DoEGameScoring.h"
#include "OnlineSubsystemTypes.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** A Building whose Science alone reaches Science thresholds: 3 reaches the first, 6 the first two. */
	UDoETileDefinition* AddLibrary(const FDoEGameTestWorld& Test, int32 Science, const TCHAR* Name = TEXT("Library"))
	{
		UDoETileDefinition* Library = Test.AddTile(Name, EDoETileCategory::Building);
		Library->Science = Science;
		return Library;
	}

	/** Pottery and Masonry (Ancient, no prerequisite), Writing (Ancient, after Pottery), Bronze Working (Classical). */
	void AddTechnologyTree(const FDoEGameTestWorld& Test)
	{
		UDoETechnologyDefinition* Pottery = Test.AddTechnology(TEXT("Pottery"));
		Test.AddTechnology(TEXT("Masonry"));
		Test.AddTechnology(TEXT("Writing"), EDoEEra::Ancient, Pottery);
		Test.AddTechnology(TEXT("BronzeWorking"), EDoEEra::Classical);
	}

	int32 ChoicesLeft(const ADoEPlayerState* Player)
	{
		return Player->GetActionHost()->GetTechnologyChoicesLeft(*Player);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyThresholdTest, "DynastyOfEras.Game.GameMode.Technology.ReachingThresholdLeavesChoice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyThresholdTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	AddTechnologyTree(Test);
	const UDoETileDefinition* Library = AddLibrary(Test, 3);
	const UDoETileDefinition* Scroll = AddLibrary(Test, 2, TEXT("Scroll"));
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	TestEqual(TEXT("No choice waits at the start"), ChoicesLeft(Player), 0);

	if (!TestTrue(TEXT("The Library is Built"), Test.BuildNextToCapital(Library).IsActivated()))
	{
		return false;
	}
	TestEqual(TEXT("Reaching the first Science threshold leaves one Technology to choose"), ChoicesLeft(Player), 1);
	TestEqual(TEXT("The Player's Science is shown"), Player->GetScience(), 3);
	TestTrue(TEXT("The choice keeps the turn although the Lap's Action Die is spent"), Test.Active() == Player);

	TestEqual(TEXT("Any other action waits for the choice, and says why"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Grow, FDoEGameTestWorld::Die(2).MakeHandle()).Rejection,
		EDoEActionRejection::TechnologyChoicePending);
	FDoEGameTestWorld::GiveGold(Player, 10);
	FDoEActionTargetData Purchase;
	Purchase.MarketTile = Test.GameState->GetBlackMarket()[0];
	TestEqual(TEXT("Even a Purchase"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Purchase, Purchase.MakeHandle()).Rejection,
		EDoEActionRejection::TechnologyChoicePending);

	TestEqual(TEXT("Not one whose prerequisite is not learned"), FDoEGameTestWorld::ChooseTechnology(Player, TEXT("Writing")).Rejection,
		EDoEActionRejection::TechnologyPrerequisiteNotLearned);
	TestEqual(TEXT("Not one of a later Era"), FDoEGameTestWorld::ChooseTechnology(Player, TEXT("BronzeWorking")).Rejection,
		EDoEActionRejection::TechnologyOfLaterEra);
	TestEqual(TEXT("Not one the game does not have"), FDoEGameTestWorld::ChooseTechnology(Player, TEXT("Gunpowder")).Rejection,
		EDoEActionRejection::UnknownTechnology);
	TestEqual(TEXT("The choice still waits"), ChoicesLeft(Player), 1);

	TestTrue(TEXT("The Player learns Pottery"), FDoEGameTestWorld::ChooseTechnology(Player, TEXT("Pottery")).IsActivated());
	TestEqual(TEXT("It is learned"), Player->GetLearnedTechnologies(), TArray<FName>{ TEXT("Pottery") });
	TestEqual(TEXT("No choice is left"), ChoicesLeft(Player), 0);
	TestFalse(TEXT("With the choice made, the turn passes"), Test.Active() == Player);

	ADoEPlayerState* Other = Test.Active();
	TestEqual(TEXT("A Player with no choice cannot choose"), FDoEGameTestWorld::ChooseTechnology(Other, TEXT("Pottery")).Rejection,
		EDoEActionRejection::NoTechnologyChoice);
	TestEqual(TEXT("A Player whose turn it is not cannot choose"), FDoEGameTestWorld::ChooseTechnology(Player, TEXT("Masonry")).Rejection,
		EDoEActionRejection::TurnNotActive);

	// The other Player passes; on their next turn the first Player's Science goes from 3 to 5, short of 6.
	Test.GrowActive();
	if (TestTrue(TEXT("The first Player's turn comes again"), Test.Active() == Player))
	{
		Test.GameMode->GrantPendingAction(*Player, { DoE::Rules::EPendingActionKind::FreeAction });
		TestTrue(TEXT("A Free Action Builds the Scroll"), Test.BuildNextToCapital(Scroll, /*bFreeAction=*/true, DoE::Rules::FHex(-1, 0)).IsActivated());
		TestEqual(TEXT("Science 5 reaches no new threshold"), ChoicesLeft(Player), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyTwoAtOnceTest, "DynastyOfEras.Game.GameMode.Technology.TwoThresholdsTwoChoices",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyTwoAtOnceTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	AddTechnologyTree(Test);
	const UDoETileDefinition* Academy = AddLibrary(Test, 6, TEXT("Academy"));
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();

	Test.BuildNextToCapital(Academy);
	TestEqual(TEXT("A Build that reaches two thresholds leaves two choices"), ChoicesLeft(Player), 2);
	TestTrue(TEXT("The first is learned"), FDoEGameTestWorld::ChooseTechnology(Player, TEXT("Pottery")).IsActivated());
	TestEqual(TEXT("One choice is left"), ChoicesLeft(Player), 1);
	TestTrue(TEXT("The turn waits for it"), Test.Active() == Player);
	TestTrue(TEXT("Pottery learned, Writing can now be chosen"), FDoEGameTestWorld::ChooseTechnology(Player, TEXT("Writing")).IsActivated());
	TestEqual(TEXT("Both are learned in order"), Player->GetLearnedTechnologies(), TArray<FName>({ TEXT("Pottery"), TEXT("Writing") }));
	TestFalse(TEXT("The turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyFreeActionTest, "DynastyOfEras.Game.GameMode.Technology.FreeActionBuildLeavesChoice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyFreeActionTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	AddTechnologyTree(Test);
	const UDoETileDefinition* Library = AddLibrary(Test, 3);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	Test.GameMode->GrantPendingAction(*Player, { DoE::Rules::EPendingActionKind::FreeAction });

	if (!TestTrue(TEXT("A Free Action Builds the Library"), Test.BuildNextToCapital(Library, /*bFreeAction=*/true).IsActivated()))
	{
		return false;
	}
	TestEqual(TEXT("It leaves a Technology to choose"), ChoicesLeft(Player), 1);
	TestFalse(TEXT("The Action Die is still unused"), FDoEGameTestWorld::HasTag(Player, DoE::Tags::State_ActionDie_1_Used));
	TestTrue(TEXT("The Player learns Masonry"), FDoEGameTestWorld::ChooseTechnology(Player, TEXT("Masonry")).IsActivated());
	TestTrue(TEXT("The turn goes on with the Action Die"), Test.Active() == Player);
	TestTrue(TEXT("Which acts again"), Test.GrowActive().IsActivated());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyTimeoutTest, "DynastyOfEras.Game.GameMode.Technology.TimeoutLearnsRandomChoosable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyTimeoutTest::RunTest(const FString& Parameters)
{
	TSet<FName> Seen;
	for (int32 Seed = 1; Seed <= 12; ++Seed)
	{
		FDoEGameTestWorld Test(2, Seed);
		AddTechnologyTree(Test);
		const UDoETileDefinition* Library = AddLibrary(Test, 3);
		Test.StartGame();
		ADoEPlayerState* Player = Test.Active();
		FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
		Test.BuildNextToCapital(Library);
		if (!TestEqual(TEXT("A choice waits"), ChoicesLeft(Player), 1))
		{
			return false;
		}

		// A timer set this frame starts counting on the timer manager's next tick.
		Test.AdvanceTimers(0.f);
		Test.AdvanceTimers(Test.GameMode->ActionTimeLimitSeconds - 1.f);
		TestTrue(TEXT("The choice waits until its time runs out"), Test.Active() == Player && ChoicesLeft(Player) == 1);
		Test.AdvanceTimers(2.f);
		if (!TestEqual(TEXT("A choice that runs out of time learns one Technology"), Player->GetLearnedTechnologies().Num(), 1))
		{
			return false;
		}
		const FName Learned = Player->GetLearnedTechnologies()[0];
		TestTrue(TEXT("One that could be chosen: Pottery or Masonry"), Learned == TEXT("Pottery") || Learned == TEXT("Masonry"));
		TestEqual(TEXT("No choice is left"), ChoicesLeft(Player), 0);
		TestFalse(TEXT("And the turn goes on to the next Player"), Test.Active() == Player);
		Seen.Add(Learned);
	}
	TestEqual(TEXT("The timeout picks at random: over several seeds both come up"), Seen.Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyNothingChoosableTest, "DynastyOfEras.Game.GameMode.Technology.NothingChoosableSkipsChoice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyNothingChoosableTest::RunTest(const FString& Parameters)
{
	{
		FDoEGameTestWorld Test(2);
		const UDoETileDefinition* Library = AddLibrary(Test, 3);
		Test.StartGame();
		ADoEPlayerState* Player = Test.Active();
		Test.BuildNextToCapital(Library);
		TestEqual(TEXT("In a game without Technologies, nothing waits"), ChoicesLeft(Player), 0);
		TestFalse(TEXT("And the turn passes"), Test.Active() == Player);
	}
	{
		FDoEGameTestWorld Test(2);
		Test.AddTechnology(TEXT("Pottery"));
		Test.AddTechnology(TEXT("BronzeWorking"), EDoEEra::Classical);
		const UDoETileDefinition* Academy = AddLibrary(Test, 6, TEXT("Academy"));
		Test.StartGame();
		ADoEPlayerState* Player = Test.Active();
		Test.BuildNextToCapital(Academy);
		TestEqual(TEXT("Two thresholds reached"), ChoicesLeft(Player), 2);
		FDoEGameTestWorld::ChooseTechnology(Player, TEXT("Pottery"));
		TestEqual(TEXT("With nothing left to choose in this Era, the second choice is skipped"), ChoicesLeft(Player), 0);
		TestFalse(TEXT("And the turn passes"), Test.Active() == Player);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyEraEndProductionTest, "DynastyOfEras.Game.GameMode.Technology.EffectAddsEraEndProduction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyEraEndProductionTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	// Two more Food at the end of every Era for each placed Development.
	Test.AddTechnology(TEXT("Agriculture"), EDoEEra::Ancient, nullptr, 2);
	const UDoETileDefinition* Library = AddLibrary(Test, 3);
	Test.StartGame();
	ADoEPlayerState* Learner = Test.Active();
	ADoEPlayerState* Other = Test.Waiting();
	const UDoETileDefinition* Farm = Test.GameMode->FindTileDefinition(TEXT("Farm"));
	for (ADoEPlayerState* Player : { Learner, Other })
	{
		FDoEGameTestWorld::Place(Player, Farm, DoE::Rules::FHex(0, 1));
		FDoEGameTestWorld::Place(Player, Farm, DoE::Rules::FHex(0, -1));
	}
	Test.BuildNextToCapital(Library);
	FDoEGameTestWorld::ChooseTechnology(Learner, TEXT("Agriculture"));

	auto FoodOf = [](const ADoEPlayerState* Player) { return FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetFoodAttribute()); };
	const float LearnerBefore = FoodOf(Learner);
	const float OtherBefore = FoodOf(Other);
	const TArray<ADoEPlayerState*> Both = { Learner, Other };
	DoE::GAS::ApplyEraEndProduction(Both, *Test.GameMode);
	TestEqual(TEXT("The learner's two Developments each produce two more Food"), FoodOf(Learner) - LearnerBefore, 4.f);
	TestEqual(TEXT("A Player without the Technology gets nothing extra"), FoodOf(Other) - OtherBefore, 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyReconnectTest, "DynastyOfEras.Game.GameMode.Technology.ReconnectKeepsLearnedAndPending",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyReconnectTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	AddTechnologyTree(Test);
	const UDoETileDefinition* Academy = AddLibrary(Test, 6, TEXT("Academy"));
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	Test.BuildNextToCapital(Academy);
	FDoEGameTestWorld::ChooseTechnology(Player, TEXT("Pottery"));

	const TSharedRef<const FUniqueNetId> RawNetId = FUniqueNetIdString::Create(FString(TEXT("learner")), FName(TEXT("Test")));
	const FUniqueNetIdRepl NetId(RawNetId);
	Player->SetUniqueId(NetId);
	Test.ControllerOf(Player)->Destroy();
	ADoEPlayerController* Returning = Test.AddController();
	Test.PlayerOf(Returning)->SetUniqueId(NetId);
	if (!TestTrue(TEXT("The Player reconnects"), Test.GameMode->RestoreDisconnectedPlayer(Returning)))
	{
		return false;
	}
	TestTrue(TEXT("Into the same PlayerState"), Test.PlayerOf(Returning) == Player);
	TestEqual(TEXT("The learned Technology is kept"), Player->GetLearnedTechnologies(), TArray<FName>{ TEXT("Pottery") });
	TestEqual(TEXT("The choice still waiting is kept"), ChoicesLeft(Player), 1);
	// The choices left are turn state in the GameState's replicated progress, like a Great Person choice, so a
	// reconnecting client receives them.
	TestEqual(TEXT("And published in the progress"), Test.GameState->GetProgress().TechnologyChoices, 1);
	TestTrue(TEXT("And can still be made"), FDoEGameTestWorld::ChooseTechnology(Player, TEXT("Masonry")).IsActivated());

	// The learned Technologies replicate on the PlayerState.
	const FProperty* Learned = ADoEPlayerState::StaticClass()->FindPropertyByName(TEXT("LearnedTechnologies"));
	TestTrue(TEXT("The learned Technologies replicate"), Learned && Learned->HasAnyPropertyFlags(CPF_Net));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyInvalidContentTest, "DynastyOfEras.Game.GameMode.Technology.InvalidTechnologiesDoNotStart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyInvalidContentTest::RunTest(const FString& Parameters)
{
	{
		FDoEGameTestWorld Test(2);
		UDoETechnologyDefinition* Writing = Test.AddTechnology(TEXT("Writing"));
		Writing->Prerequisite = NewObject<UDoETechnologyDefinition>(Test.GameMode, TEXT("Unlisted"));
		Writing->Prerequisite->Effect.Production.Food = 1;
		TestFalse(TEXT("A prerequisite that is not one of the game's Technologies stops the start"), Test.GameMode->StartDynastyGame());
	}
	{
		FDoEGameTestWorld Test(2);
		Test.AddTechnology(TEXT("Pottery"))->Effect.Production.Food = 0;
		TestFalse(TEXT("An invalid Technology stops the start"), Test.GameMode->StartDynastyGame());
	}
	return true;
}

#endif
