#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoESmokeTest, "DynastyOfEras.Smoke",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoESmokeTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Project test harness runs"), true);
	return true;
}

#endif
