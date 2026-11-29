#include "Misc/AutomationTest.h"
#include "Rules/DoEActionDie.h"

#if WITH_DEV_AUTOMATION_TESTS

using DoE::Rules::AdjustActionDie;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionDieWrapTest, "DynastyOfEras.Rules.ActionDie.Wrap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionDieWrapTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("6 + 1 wraps to 1"), AdjustActionDie(6, +1), 1);
	TestEqual(TEXT("1 - 1 wraps to 6"), AdjustActionDie(1, -1), 6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionDieInteriorTest, "DynastyOfEras.Rules.ActionDie.Interior",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionDieInteriorTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("1 + 1 is 2"), AdjustActionDie(1, +1), 2);
	TestEqual(TEXT("2 + 1 is 3"), AdjustActionDie(2, +1), 3);
	TestEqual(TEXT("3 + 1 is 4"), AdjustActionDie(3, +1), 4);
	TestEqual(TEXT("4 + 1 is 5"), AdjustActionDie(4, +1), 5);
	TestEqual(TEXT("5 + 1 is 6"), AdjustActionDie(5, +1), 6);
	TestEqual(TEXT("2 - 1 is 1"), AdjustActionDie(2, -1), 1);
	TestEqual(TEXT("3 - 1 is 2"), AdjustActionDie(3, -1), 2);
	TestEqual(TEXT("4 - 1 is 3"), AdjustActionDie(4, -1), 3);
	TestEqual(TEXT("5 - 1 is 4"), AdjustActionDie(5, -1), 4);
	TestEqual(TEXT("6 - 1 is 5"), AdjustActionDie(6, -1), 5);
	return true;
}

#endif
