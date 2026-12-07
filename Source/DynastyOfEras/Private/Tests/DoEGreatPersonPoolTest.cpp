#include "Misc/AutomationTest.h"
#include "Rules/DoEGameFlow.h"
#include "Rules/DoEGreatPeople.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace DoE::Rules;

namespace
{
	TArray<FEraSpec> MakeGreatPersonEras()
	{
		TArray<FEraSpec> Eras;
		for (int32 Index = 0; Index < FGameFlow::NumEras; ++Index)
		{
			FEraSpec& Era = Eras.AddDefaulted_GetRef();
			Era.Era = static_cast<EEra>(Index);
			Era.MarketTiles.Add({ FName(TEXT("Farm")), 40 });
			Era.BlackMarketTiles.Add({ FName(TEXT("Farm")), 8 });
		}
		return Eras;
	}

	const TArray<FName> GreatPeopleForPool = { TEXT("Scholar"), TEXT("Polymath"), TEXT("MasterBuilder") };

	FGameFlow StartWithGreatPeople(const TArray<FName>& GreatPeople, int32 Seed = 7)
	{
		return FGameFlow::Start(2, MakeGreatPersonEras(), Seed, 5, GreatPeople).GetValue();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonEarnOneEachTest, "DynastyOfEras.Rules.GameFlow.GreatPeople.OnePerCityCompletion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonEarnOneEachTest::RunTest(const FString& Parameters)
{
	FRandomStream Draws(7);
	FGameFlow Flow = StartWithGreatPeople(GreatPeopleForPool);
	const int32 Active = Flow.GetActivePlayer();
	TestEqual(TEXT("Nobody has a Great Person to choose for at the start"), Flow.GetGreatPersonChoices(Active).Num(), 0);

	const TArray<FName> First = Flow.EarnGreatPeople(Active, 1, Draws);
	TestEqual(TEXT("One City Completion earns one Great Person"), First.Num(), 1);
	TestTrue(TEXT("It comes from the registered Great People"), GreatPeopleForPool.Contains(First[0]));
	TestEqual(TEXT("It waits for the Player's choice"), TArray<FName>(Flow.GetGreatPersonChoices(Active)), First);

	const TArray<FName> Next = Flow.EarnGreatPeople(Active, 2, Draws);
	TestEqual(TEXT("Two City Completions earn two Great People"), Next.Num(), 2);
	TestFalse(TEXT("A Great Person earned once is not earned again"), Next.Contains(First[0]));
	TestNotEqual(TEXT("Each of them is a different Great Person"), Next[0], Next[1]);
	TestEqual(TEXT("They wait in the order earned"), TArray<FName>(Flow.GetGreatPersonChoices(Active)),
		TArray<FName>{ First[0], Next[0], Next[1] });

	TestEqual(TEXT("Once the pool is empty, a City Completion earns nobody"), Flow.EarnGreatPeople(Active, 1, Draws).Num(), 0);
	TestEqual(TEXT("And nothing more waits"), Flow.GetGreatPersonChoices(Active).Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonPoolRunsOutTest, "DynastyOfEras.Rules.GameFlow.GreatPeople.PoolRunsOut",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonPoolRunsOutTest::RunTest(const FString& Parameters)
{
	FRandomStream Draws(7);
	FGameFlow Flow = StartWithGreatPeople({ TEXT("Scholar"), TEXT("Scholar") });
	const int32 Active = Flow.GetActivePlayer();
	TestEqual(TEXT("Only one copy of a Great Person exists, however often it is registered"),
		Flow.EarnGreatPeople(Active, 3, Draws), TArray<FName>{ TEXT("Scholar") });

	FGameFlow Empty = StartWithGreatPeople({});
	TestEqual(TEXT("A game without Great People earns nobody"), Empty.EarnGreatPeople(Empty.GetActivePlayer(), 1, Draws).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonSeedTest, "DynastyOfEras.Rules.GameFlow.GreatPeople.SeedPicksTheSame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonSeedTest::RunTest(const FString& Parameters)
{
	TArray<FName> Picks[2];
	for (TArray<FName>& Pick : Picks)
	{
		FGameFlow Flow = StartWithGreatPeople(GreatPeopleForPool, 42);
		FRandomStream GameDraws(42);
		Pick = Flow.EarnGreatPeople(Flow.GetActivePlayer(), 3, GameDraws);
	}
	TestEqual(TEXT("The same seeded stream earns the same Great People in the same order"), Picks[0], Picks[1]);

	bool bAnyOtherOrder = false;
	for (int32 Seed = 1; Seed <= 20 && !bAnyOtherOrder; ++Seed)
	{
		FGameFlow Flow = StartWithGreatPeople(GreatPeopleForPool, Seed);
		FRandomStream GameDraws(Seed);
		bAnyOtherOrder = Flow.EarnGreatPeople(Flow.GetActivePlayer(), 3, GameDraws) != Picks[0];
	}
	TestTrue(TEXT("Other seeds draw in other orders"), bAnyOtherOrder);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonChoiceKeepsTurnTest, "DynastyOfEras.Rules.GameFlow.GreatPeople.ChoiceKeepsTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonChoiceKeepsTurnTest::RunTest(const FString& Parameters)
{
	FRandomStream Draws(7);
	FGameFlow Flow = StartWithGreatPeople(GreatPeopleForPool);
	Flow.RollActionDice();
	const int32 Active = Flow.GetActivePlayer();
	const int32 Waiting = 1 - Active;
	TestEqual(TEXT("Only the active Player earns Great People"), Flow.EarnGreatPeople(Waiting, 1, Draws).Num(), 0);
	TestFalse(TEXT("And nobody else resolves a choice"), Flow.ResolveGreatPersonChoice(Waiting).IsSet());

	const TArray<FName> Earned = Flow.EarnGreatPeople(Active, 2, Draws);
	const FUsedActionDice OneDieUsed(true, false);
	TestFalse(TEXT("The turn does not end while a choice is left"), Flow.EndTurn(Active, OneDieUsed).IsSet());

	TestEqual(TEXT("Choosing resolves the first Great Person earned"), Flow.ResolveGreatPersonChoice(Active), TOptional<FName>(Earned[0]));
	TestFalse(TEXT("The turn still waits for the second choice"), Flow.EndTurn(Active, OneDieUsed).IsSet());
	TestEqual(TEXT("Then the second"), Flow.ResolveGreatPersonChoice(Active), TOptional<FName>(Earned[1]));
	TestFalse(TEXT("No choice is left to resolve"), Flow.ResolveGreatPersonChoice(Active).IsSet());
	TestTrue(TEXT("With every choice made, the turn ends"), Flow.EndTurn(Active, OneDieUsed).IsSet());
	TestEqual(TEXT("The next Player has no choice waiting"), Flow.GetGreatPersonChoices(Flow.GetActivePlayer()).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyChoiceKeepsTurnTest, "DynastyOfEras.Rules.GameFlow.Technologies.ChoiceKeepsTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyChoiceKeepsTurnTest::RunTest(const FString& Parameters)
{
	FGameFlow Flow = StartWithGreatPeople(GreatPeopleForPool);
	Flow.RollActionDice();
	const int32 Active = Flow.GetActivePlayer();
	const int32 Waiting = 1 - Active;
	TestEqual(TEXT("Nobody has a Technology to choose at the start"), Flow.GetTechnologyChoices(Active), 0);
	TestFalse(TEXT("Only the active Player is left Technologies to choose"), Flow.GrantTechnologyChoices(Waiting, 1));
	TestFalse(TEXT("Not a negative number of them"), Flow.GrantTechnologyChoices(Active, -1));
	TestFalse(TEXT("Nobody resolves a choice they do not have"), Flow.ResolveTechnologyChoice(Active));

	TestTrue(TEXT("The active Player is left two"), Flow.GrantTechnologyChoices(Active, 2));
	TestEqual(TEXT("Both wait"), Flow.GetTechnologyChoices(Active), 2);
	TestEqual(TEXT("Never for another Player"), Flow.GetTechnologyChoices(Waiting), 0);
	const FUsedActionDice OneDieUsed(true, false);
	TestFalse(TEXT("The turn does not end while a choice is left"), Flow.EndTurn(Active, OneDieUsed).IsSet());
	TestTrue(TEXT("One is made"), Flow.ResolveTechnologyChoice(Active));
	TestFalse(TEXT("The turn still waits for the second"), Flow.EndTurn(Active, OneDieUsed).IsSet());
	Flow.DropTechnologyChoices(Active);
	TestEqual(TEXT("Dropped when nothing is left to learn"), Flow.GetTechnologyChoices(Active), 0);
	TestTrue(TEXT("With none left, the turn ends"), Flow.EndTurn(Active, OneDieUsed).IsSet());
	TestEqual(TEXT("The next Player has no choice waiting"), Flow.GetTechnologyChoices(Flow.GetActivePlayer()), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonCheckChoiceTest, "DynastyOfEras.Rules.GreatPeople.CheckChoice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonCheckChoiceTest::RunTest(const FString& Parameters)
{
	FTileSpec Scholar;
	Scholar.TileId = TEXT("Scholar");
	Scholar.Category = ETileCategory::GreatPerson;
	const TArray<FName> EmptyPantheon;
	TestEqual(TEXT("Without a Great Person to choose for, any choice is refused"),
		CheckGreatPersonChoice(nullptr, EGreatPersonChoice::Gold, EmptyPantheon), EActionRejection::NoGreatPersonChoice);
	TestEqual(TEXT("Gold can be chosen"), CheckGreatPersonChoice(&Scholar, EGreatPersonChoice::Gold, EmptyPantheon), EActionRejection::None);
	TestEqual(TEXT("Population can be chosen"), CheckGreatPersonChoice(&Scholar, EGreatPersonChoice::Population, EmptyPantheon),
		EActionRejection::None);
	TestEqual(TEXT("Choosing nothing is refused"), CheckGreatPersonChoice(&Scholar, {}, EmptyPantheon), EActionRejection::GreatPersonChoiceNotAllowed);
	TestEqual(TEXT("A Great Person without a Passive cannot be kept"), CheckGreatPersonChoice(&Scholar, EGreatPersonChoice::Pantheon, EmptyPantheon),
		EActionRejection::GreatPersonChoiceNotAllowed);

	Scholar.GreatPersonPassive.Emplace();
	const TArray<FName> OneKept = { TEXT("Sage") };
	const TArray<FName> TwoKept = { TEXT("Sage"), TEXT("Polymath") };
	TestEqual(TEXT("A Great Person with a Passive can be kept in an empty Pantheon"),
		CheckGreatPersonChoice(&Scholar, EGreatPersonChoice::Pantheon, EmptyPantheon), EActionRejection::None);
	TestEqual(TEXT("And beside one other"), CheckGreatPersonChoice(&Scholar, EGreatPersonChoice::Pantheon, OneKept), EActionRejection::None);
	TestEqual(TEXT("Not in a Pantheon holding two"), CheckGreatPersonChoice(&Scholar, EGreatPersonChoice::Pantheon, TwoKept),
		EActionRejection::PantheonFull);
	TestEqual(TEXT("A full Pantheon still lets it be spent for Gold"), CheckGreatPersonChoice(&Scholar, EGreatPersonChoice::Gold, TwoKept),
		EActionRejection::None);

	const FGreatPersonRules Rules{ 4, 3 };
	FPlayerStock Gold;
	Gold.Resources.Gold = 4;
	FPlayerStock Population;
	Population.Population = 3;
	TestEqual(TEXT("Gold gives the fixed Gold amount"), GreatPersonGain(EGreatPersonChoice::Gold, Rules), Gold);
	TestEqual(TEXT("Population gives the fixed Population amount"), GreatPersonGain(EGreatPersonChoice::Population, Rules), Population);
	TestEqual(TEXT("Keeping it gives nothing"), GreatPersonGain(EGreatPersonChoice::Pantheon, Rules), FPlayerStock());
	return true;
}

#endif
