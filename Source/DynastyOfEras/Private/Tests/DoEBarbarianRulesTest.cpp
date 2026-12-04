#include "Misc/AutomationTest.h"
#include "Rules/DoEBarbarians.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace DoE::Rules;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBarbarianLowestMilitaryTest, "DynastyOfEras.Rules.Barbarians.LowestMilitaryIsStruck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBarbarianLowestMilitaryTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("The one Player with the lowest Military is struck"), FindBarbarianTargets({ 3, 1, 4, 2 }) == TArray<int32>{ 1 });
	TestTrue(TEXT("Every Player tied for the lowest Military is struck"), FindBarbarianTargets({ 2, 5, 2, 3 }) == TArray<int32>({ 0, 2 }));
	TestTrue(TEXT("With no Military anywhere, every Player is struck"), FindBarbarianTargets({ 0, 0, 0 }) == TArray<int32>({ 0, 1, 2 }));
	TestTrue(TEXT("All equal above 0: every Player is struck"), FindBarbarianTargets({ 4, 4 }) == TArray<int32>({ 0, 1 }));
	TestTrue(TEXT("A lone 0 is the lowest"), FindBarbarianTargets({ 6, 0, 1 }) == TArray<int32>{ 1 });
	TestTrue(TEXT("No Players, nobody is struck"), FindBarbarianTargets({}).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBarbarianLossStopsAtZeroTest, "DynastyOfEras.Rules.Barbarians.LossStopsAtZero",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBarbarianLossStopsAtZeroTest::RunTest(const FString& Parameters)
{
	FPlayerStock Penalty;
	Penalty.Resources.Gold = 3;
	Penalty.Resources.Food = 2;
	Penalty.Resources.Materials = 1;
	Penalty.Resources.Luxuries = 4;
	Penalty.VictoryPoints = 5;

	FPlayerStock Rich;
	Rich.Resources = { 10, 10, 10, 10 };
	Rich.Population = 3;
	Rich.VictoryPoints = 20;
	TestTrue(TEXT("A Player who holds enough loses the whole penalty"), BarbarianLoss(Penalty, Rich) == Penalty);

	FPlayerStock Poor;
	Poor.Resources.Gold = 1;
	Poor.Resources.Materials = 1;
	Poor.Population = 4;
	Poor.VictoryPoints = 2;
	const FPlayerStock Loss = BarbarianLoss(Penalty, Poor);
	TestEqual(TEXT("Gold lost stops at what they hold"), Loss.Resources.Gold, 1);
	TestEqual(TEXT("No Food to lose, none lost"), Loss.Resources.Food, 0);
	TestEqual(TEXT("Materials lost in full when held"), Loss.Resources.Materials, 1);
	TestEqual(TEXT("No Luxuries to lose, none lost"), Loss.Resources.Luxuries, 0);
	TestEqual(TEXT("Victory Points lost stop at 0"), Loss.VictoryPoints, 2);
	TestEqual(TEXT("Population is never lost"), Loss.Population, 0);
	return true;
}

#endif
