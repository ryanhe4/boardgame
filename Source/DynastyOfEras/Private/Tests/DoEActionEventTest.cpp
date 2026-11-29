#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEActionTestWorld.h"

using DoE::Test::FDoEActionTestWorld;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionEventOnTurnTest, "DynastyOfEras.GAS.ActionEvent.RunsAbilityOnTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionEventOnTurnTest::RunTest(const FString& Parameters)
{
	FDoEActionTestWorld Test;
	Test.StartTurn();
	const float GoldBefore = Test.Gold();

	const FDoEActionResult Result = Test.PlayerState->HandleActionOnServer(DoE::Tags::Event_Action_Acquire);

	TestTrue(TEXT("The action event activates the test Ability"), Result.IsActivated());
	TestEqual(TEXT("A successful action has no rejection reason"), Result.Rejection, EDoEActionRejection::None);
	TestEqual(TEXT("The test Ability's GameplayEffect adds 5 Gold"), Test.Gold(), GoldBefore + 5.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionEventOffTurnTest, "DynastyOfEras.GAS.ActionEvent.RejectedOffTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionEventOffTurnTest::RunTest(const FString& Parameters)
{
	FDoEActionTestWorld Test;
	const float GoldBefore = Test.Gold();

	const FDoEActionResult Result = Test.PlayerState->HandleActionOnServer(DoE::Tags::Event_Action_Acquire);

	TestFalse(TEXT("Without State.Turn.Active no Ability activates"), Result.IsActivated());
	TestEqual(TEXT("The rejection names the inactive turn"), Result.Rejection, EDoEActionRejection::TurnNotActive);
	TestEqual(TEXT("Gold is unchanged"), Test.Gold(), GoldBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionEventNonActionTagTest, "DynastyOfEras.GAS.ActionEvent.RejectsNonActionTag",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionEventNonActionTagTest::RunTest(const FString& Parameters)
{
	FDoEActionTestWorld Test;
	Test.StartTurn();
	const float GoldBefore = Test.Gold();

	const FDoEActionResult NotAnEvent = Test.PlayerState->HandleActionOnServer(DoE::Tags::State_Turn_Active);
	TestFalse(TEXT("A non-action tag activates nothing"), NotAnEvent.IsActivated());
	TestEqual(TEXT("A non-action tag is rejected as such"), NotAnEvent.Rejection, EDoEActionRejection::NotActionEvent);

	const FDoEActionResult ParentOnly = Test.PlayerState->HandleActionOnServer(DoE::Tags::Event_Action);
	TestFalse(TEXT("The bare Event.Action parent activates nothing"), ParentOnly.IsActivated());
	TestEqual(TEXT("The bare Event.Action parent is not an action"), ParentOnly.Rejection, EDoEActionRejection::NotActionEvent);

	const FDoEActionResult NoTag = Test.PlayerState->HandleActionOnServer(FGameplayTag());
	TestEqual(TEXT("An empty tag is not an action"), NoTag.Rejection, EDoEActionRejection::NotActionEvent);

	TestEqual(TEXT("Gold is unchanged"), Test.Gold(), GoldBefore);
	return true;
}

#endif
