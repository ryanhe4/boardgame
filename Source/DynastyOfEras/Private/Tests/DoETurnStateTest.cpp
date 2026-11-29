#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEActionTestWorld.h"

using DoE::Test::FDoEActionTestWorld;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETurnStateTurnActiveTest, "DynastyOfEras.GAS.TurnState.TurnActiveGatesActions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETurnStateTurnActiveTest::RunTest(const FString& Parameters)
{
	FDoEActionTestWorld Test;

	Test.PlayerState->SetTurnActive(true);
	TestTrue(TEXT("Starting the turn grants State.Turn.Active"), Test.Asc().HasMatchingGameplayTag(DoE::Tags::State_Turn_Active));
	TestTrue(TEXT("An action runs during the turn"), Test.PlayerState->HandleActionOnServer(DoE::Tags::Event_Action_Acquire).IsActivated());

	// Starting the turn twice must not need two ends.
	Test.PlayerState->SetTurnActive(true);
	Test.PlayerState->SetTurnActive(false);
	TestFalse(TEXT("Ending the turn removes State.Turn.Active"), Test.Asc().HasMatchingGameplayTag(DoE::Tags::State_Turn_Active));

	const float GoldBefore = Test.Gold();
	const FDoEActionResult AfterTurn = Test.PlayerState->HandleActionOnServer(DoE::Tags::Event_Action_Acquire);
	TestEqual(TEXT("An action after the turn is rejected as off-turn"), AfterTurn.Rejection, EDoEActionRejection::TurnNotActive);
	TestEqual(TEXT("Gold is unchanged after the turn"), Test.Gold(), GoldBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETurnStateDieUsedTest, "DynastyOfEras.GAS.TurnState.MarksActionDiceUsed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETurnStateDieUsedTest::RunTest(const FString& Parameters)
{
	FDoEActionTestWorld Test;
	const UAbilitySystemComponent& Asc = Test.Asc();

	TestTrue(TEXT("Die 1 can be marked used"), Test.PlayerState->MarkActionDieUsed(1));
	TestTrue(TEXT("Die 1 is used"), Asc.HasMatchingGameplayTag(DoE::Tags::State_ActionDie_1_Used));
	TestFalse(TEXT("Die 2 is still free"), Asc.HasMatchingGameplayTag(DoE::Tags::State_ActionDie_2_Used));

	TestTrue(TEXT("Die 2 can be marked used"), Test.PlayerState->MarkActionDieUsed(2));
	TestTrue(TEXT("Marking die 2 again is harmless"), Test.PlayerState->MarkActionDieUsed(2));
	TestTrue(TEXT("Die 2 is used"), Asc.HasMatchingGameplayTag(DoE::Tags::State_ActionDie_2_Used));

	TestFalse(TEXT("There is no die 0"), Test.PlayerState->MarkActionDieUsed(0));
	TestFalse(TEXT("There is no die 3"), Test.PlayerState->MarkActionDieUsed(3));

	Test.PlayerState->ClearActionDiceUsed();
	TestFalse(TEXT("Clearing frees die 1"), Asc.HasMatchingGameplayTag(DoE::Tags::State_ActionDie_1_Used));
	TestFalse(TEXT("Clearing frees die 2, even after it was marked twice"), Asc.HasMatchingGameplayTag(DoE::Tags::State_ActionDie_2_Used));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETurnStateFindActionDieTest, "DynastyOfEras.GAS.TurnState.FindActionDie",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETurnStateFindActionDieTest::RunTest(const FString& Parameters)
{
	const TOptional<FDoEActionDie> Die1 = UDoEAttributeSet::FindActionDie(1);
	if (TestTrue(TEXT("Die 1 exists"), Die1.IsSet()))
	{
		TestTrue(TEXT("Die 1's value is ActionDie1"), Die1->Value == UDoEAttributeSet::GetActionDie1Attribute());
		TestEqual(TEXT("Die 1's Used tag"), Die1->UsedTag, DoE::Tags::State_ActionDie_1_Used.GetTag());
	}

	const TOptional<FDoEActionDie> Die2 = UDoEAttributeSet::FindActionDie(2);
	if (TestTrue(TEXT("Die 2 exists"), Die2.IsSet()))
	{
		TestTrue(TEXT("Die 2's value is ActionDie2"), Die2->Value == UDoEAttributeSet::GetActionDie2Attribute());
		TestEqual(TEXT("Die 2's Used tag"), Die2->UsedTag, DoE::Tags::State_ActionDie_2_Used.GetTag());
	}

	TestFalse(TEXT("There is no die 0"), UDoEAttributeSet::FindActionDie(0).IsSet());
	TestFalse(TEXT("There is no die 3"), UDoEAttributeSet::FindActionDie(3).IsSet());
	return true;
}

#endif
