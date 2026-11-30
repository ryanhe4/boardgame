#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"

using DoE::Test::FDoEGameTestWorld;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPlayerControllerOffTurnTest, "DynastyOfEras.Game.PlayerController.RejectsOffTurnRequest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPlayerControllerOffTurnTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Active = Test.Active();
	ADoEPlayerState* Waiting = Test.Waiting();
	ADoEPlayerController* WaitingController = Test.ControllerOf(Waiting);
	const float PopulationBefore = Test.Attribute(Waiting, UDoEAttributeSet::GetPopulationAttribute());

	WaitingController->ServerRequestAction(DoE::Tags::Event_Action_Grow, Test.Die(1).MakeHandle());

	TestEqual(TEXT("The client is told its off-turn request was rejected"), WaitingController->GetLastActionRejection(),
		EDoEActionRejection::TurnNotActive);
	TestEqual(TEXT("The waiting Player gains nothing"), Test.Attribute(Waiting, UDoEAttributeSet::GetPopulationAttribute()),
		PopulationBefore);
	TestFalse(TEXT("The waiting Player spends no Action Die"), Test.HasTag(Waiting, DoE::Tags::State_ActionDie_1_Used));
	TestTrue(TEXT("The turn stays with the active Player"), Test.Active() == Active);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPlayerControllerInvalidActionTest, "DynastyOfEras.Game.PlayerController.RejectsInvalidAction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPlayerControllerInvalidActionTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Active = Test.Active();
	ADoEPlayerController* Controller = Test.ControllerOf(Active);
	const int32 DieValue = FMath::RoundToInt32(Test.Attribute(Active, UDoEAttributeSet::GetActionDie1Attribute()));
	const int32 OtherSector = DieValue % 6 + 1;

	FDoEActionTargetData Acquire = Test.Die(1);
	Acquire.MarketSector = OtherSector;
	Acquire.MarketTile = TEXT("Farm");
	Controller->ServerRequestAction(DoE::Tags::Event_Action_Acquire, Acquire.MakeHandle());

	TestEqual(TEXT("An Acquire from a Sector that does not match the Action Die is rejected"), Controller->GetLastActionRejection(),
		EDoEActionRejection::SectorDoesNotMatchDie);
	TestEqual(TEXT("The Market is unchanged"), Test.GameState->GetMarketSector(OtherSector).Num(), 3);
	TestTrue(TEXT("The Holding Area stays empty"), Active->GetHoldingArea().GetSlot(1).IsNone());
	TestFalse(TEXT("No Action Die is spent"), Test.HasTag(Active, DoE::Tags::State_ActionDie_1_Used));
	TestTrue(TEXT("The turn is not over"), Test.Active() == Active);

	Controller->ServerRequestAction(DoE::Tags::State_Turn_Active, Test.Die(1).MakeHandle());
	TestEqual(TEXT("A tag that is not an action is rejected"), Controller->GetLastActionRejection(), EDoEActionRejection::NotActionEvent);

	Controller->ServerRequestAction(DoE::Tags::Event_Action_Grow, Test.Die(1).MakeHandle());
	TestTrue(TEXT("A valid request still goes through and ends the turn"), Test.Active() != Active);
	return true;
}

#endif
