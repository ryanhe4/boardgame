#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Engine/LocalPlayer.h"
#include "GAS/DoEActionEffects.h"
#include "Presentation/DoEActionComposer.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** Makes Controller the controller of a local player, as on the machine of the human it belongs to, and returns its composer. */
	UDoEActionComposer* GoldenAgeComposerOf(ADoEPlayerController* Controller)
	{
		ULocalPlayer* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
		Controller->Player = LocalPlayer;
		LocalPlayer->PlayerController = Controller;
		return Controller->GetActionComposer();
	}

	int32 GoldenAgeComposerGoldOf(const ADoEPlayerState* Player)
	{
		return DoE::GAS::GetStock(*Player->GetAbilitySystemComponent()).Resources.Gold;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGoldenAgeComposerFirstTest, "DynastyOfEras.Presentation.ActionComposer.GoldenAge.ComesBeforeEveryAction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGoldenAgeComposerFirstTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = GoldenAgeComposerOf(Test.ControllerOf(Player));
	TestEqual(TEXT("Without a Golden Age the Player acts with an Action Die"), Composer->GetTask(), EDoEComposerTask::ActionDie);
	TestEqual(TEXT("No Golden Age choice is on"), Composer->GetGoldenAgeOption(EDoEGoldenAgeChoice::Gold).Block, EDoEComposerBlock::NoInput);

	FDoEGameTestWorld::RollGoldenAge(Player);
	TestEqual(TEXT("The Golden Age choice comes first"), Composer->GetTask(), EDoEComposerTask::GoldenAge);
	TestTrue(TEXT("Gold is on"), Composer->GetGoldenAgeOption(EDoEGoldenAgeChoice::Gold).bEnabled);
	TestTrue(TEXT("A Bonus Lap is on"), Composer->GetGoldenAgeOption(EDoEGoldenAgeChoice::BonusLap).bEnabled);
	TestFalse(TEXT("None is no choice"), Composer->ChooseGoldenAge(EDoEGoldenAgeChoice::None));

	for (int32 DieIndex = 1; DieIndex <= 2; ++DieIndex)
	{
		const FDoEComposerOption Die = Composer->GetDieOption(DieIndex);
		TestFalse(FString::Printf(TEXT("Action Die %d is off"), DieIndex), Die.bEnabled);
		TestEqual(FString::Printf(TEXT("Action Die %d: because the Golden Age waits"), DieIndex), Die.Rejection,
			EDoEActionRejection::GoldenAgeChoicePending);
	}
	TestFalse(TEXT("Choosing a die is refused"), Composer->ChooseDie(1));
	const FDoEComposerOption Grow = Composer->GetActionOption(EDoEComposedAction::Grow);
	TestFalse(TEXT("Grow is off"), Grow.bEnabled);
	TestEqual(TEXT("Because the Golden Age waits"), Grow.Rejection, EDoEActionRejection::GoldenAgeChoicePending);
	TestEqual(TEXT("Confirm waits for a choice"), Composer->GetConfirmOption().Block, EDoEComposerBlock::NoChoiceMade);
	TestEqual(TEXT("The other Player's composer takes no input"),
		GoldenAgeComposerOf(Test.ControllerOf(Test.Waiting()))->GetTask(), EDoEComposerTask::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGoldenAgeComposerGoldTest, "DynastyOfEras.Presentation.ActionComposer.GoldenAge.ConfirmsGold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGoldenAgeComposerGoldTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = GoldenAgeComposerOf(Test.ControllerOf(Player));
	FDoEGameTestWorld::RollGoldenAge(Player);
	const int32 GoldBefore = GoldenAgeComposerGoldOf(Player);

	TestTrue(TEXT("Gold is chosen"), Composer->ChooseGoldenAge(EDoEGoldenAgeChoice::Gold));
	TestEqual(TEXT("It is the chosen one"), Composer->GetChosenGoldenAgeChoice(), EDoEGoldenAgeChoice::Gold);
	TestTrue(TEXT("Confirm is on"), Composer->GetConfirmOption().bEnabled);
	TestTrue(TEXT("The request is sent"), Composer->Confirm());

	TestEqual(TEXT("The server gives 2 Gold"), GoldenAgeComposerGoldOf(Player), GoldBefore + 2);
	TestFalse(TEXT("The Golden Age is claimed"), Player->IsGoldenAgePending());
	TestFalse(TEXT("Gold brings no Bonus Lap"), Player->HasChosenBonusLap());
	TestEqual(TEXT("The choice is cleared"), Composer->GetChosenGoldenAgeChoice(), EDoEGoldenAgeChoice::None);
	TestFalse(TEXT("No request is in flight"), Composer->IsAwaitingResult());
	TestTrue(TEXT("The claim keeps the turn"), Test.Active() == Player);
	TestEqual(TEXT("The Player goes on with an Action Die"), Composer->GetTask(), EDoEComposerTask::ActionDie);
	TestTrue(TEXT("Action Die 1 is on now"), Composer->GetDieOption(1).bEnabled);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGoldenAgeComposerBonusLapTest, "DynastyOfEras.Presentation.ActionComposer.GoldenAge.ConfirmsBonusLap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGoldenAgeComposerBonusLapTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = GoldenAgeComposerOf(Test.ControllerOf(Player));
	FDoEGameTestWorld::RollGoldenAge(Player);
	const int32 GoldBefore = GoldenAgeComposerGoldOf(Player);

	// Holds the request on its way to the server, as the network would.
	TArray<TPair<FGameplayTag, FGameplayAbilityTargetDataHandle>> InFlight;
	Composer->SetRequestSender([&InFlight](FGameplayTag EventTag, const FGameplayAbilityTargetDataHandle& TargetData)
	{
		InFlight.Emplace(EventTag, TargetData);
	});
	TestTrue(TEXT("A Bonus Lap is chosen"), Composer->ChooseGoldenAge(EDoEGoldenAgeChoice::BonusLap));
	TestTrue(TEXT("The request is sent"), Composer->Confirm());
	if (!TestEqual(TEXT("One request is on its way"), InFlight.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("It claims the Golden Age"), InFlight[0].Key == DoE::Tags::Event_Action_ClaimGoldenAge);
	TestEqual(TEXT("Confirm is off meanwhile"), Composer->GetConfirmOption().Block, EDoEComposerBlock::AwaitingResult);
	TestFalse(TEXT("No other choice is taken meanwhile"), Composer->ChooseGoldenAge(EDoEGoldenAgeChoice::Gold));
	Test.ControllerOf(Player)->ServerRequestAction(InFlight[0].Key, InFlight[0].Value);
	Composer->SetRequestSender(nullptr);

	TestTrue(TEXT("The server marks the Bonus Lap chosen"), Player->HasChosenBonusLap());
	TestFalse(TEXT("The Golden Age is claimed"), Player->IsGoldenAgePending());
	TestEqual(TEXT("A Bonus Lap brings no Gold"), GoldenAgeComposerGoldOf(Player), GoldBefore);
	TestEqual(TEXT("The choice is cleared"), Composer->GetChosenGoldenAgeChoice(), EDoEGoldenAgeChoice::None);
	TestFalse(TEXT("No request is in flight"), Composer->IsAwaitingResult());
	TestEqual(TEXT("The Player goes on with an Action Die"), Composer->GetTask(), EDoEComposerTask::ActionDie);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGoldenAgeComposerBackTest, "DynastyOfEras.Presentation.ActionComposer.GoldenAge.BackAndTimeoutDropTheChoice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGoldenAgeComposerBackTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = GoldenAgeComposerOf(Test.ControllerOf(Player));
	FDoEGameTestWorld::RollGoldenAge(Player);

	Composer->ChooseGoldenAge(EDoEGoldenAgeChoice::BonusLap);
	Composer->Back();
	TestEqual(TEXT("Back drops the choice"), Composer->GetChosenGoldenAgeChoice(), EDoEGoldenAgeChoice::None);
	TestEqual(TEXT("Confirm waits for a choice again"), Composer->GetConfirmOption().Block, EDoEComposerBlock::NoChoiceMade);

	Composer->ChooseGoldenAge(EDoEGoldenAgeChoice::BonusLap);
	const int32 GoldBefore = GoldenAgeComposerGoldOf(Player);
	Test.TimeOutActive();
	TestEqual(TEXT("A choice not confirmed in time is cleared"), Composer->GetChosenGoldenAgeChoice(), EDoEGoldenAgeChoice::None);
	TestFalse(TEXT("The time out takes Gold, not the Bonus Lap"), Player->HasChosenBonusLap());
	TestEqual(TEXT("The time out gives 2 Gold"), GoldenAgeComposerGoldOf(Player), GoldBefore + 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBonusLapComposerTest, "DynastyOfEras.Presentation.ActionComposer.BonusLap.OneNewDieAndNoAcquire",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBonusLapComposerTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = GoldenAgeComposerOf(Test.ControllerOf(Player));
	FDoEGameTestWorld::RollGoldenAge(Player);
	Composer->ChooseGoldenAge(EDoEGoldenAgeChoice::BonusLap);
	Composer->Confirm();
	// Lap 1 and Lap 2 for both Players.
	for (int32 Turn = 0; Turn < 4; ++Turn)
	{
		Test.GrowActive();
	}
	if (!TestTrue(TEXT("The Player takes a Bonus Lap turn"), Test.Active() == Player && Player->IsBonusLapTurn()))
	{
		return false;
	}
	TestEqual(TEXT("The Player acts with an Action Die"), Composer->GetTask(), EDoEComposerTask::ActionDie);
	TestTrue(TEXT("The new Action Die 1 is on"), Composer->GetDieOption(1).bEnabled);
	const FDoEComposerOption Die2 = Composer->GetDieOption(2);
	TestFalse(TEXT("Action Die 2 is off"), Die2.bEnabled);
	TestEqual(TEXT("Because it is used"), Die2.Rejection, EDoEActionRejection::ActionDieUsed);
	TestFalse(TEXT("Choosing Action Die 2 is refused"), Composer->ChooseDie(2));

	TestTrue(TEXT("Action Die 1 is chosen"), Composer->ChooseDie(1));
	const FDoEComposerOption Acquire = Composer->GetActionOption(EDoEComposedAction::Acquire);
	TestFalse(TEXT("Acquire is off"), Acquire.bEnabled);
	TestEqual(TEXT("Because it is a Bonus Lap turn"), Acquire.Rejection, EDoEActionRejection::NoAcquireInBonusLap);
	TestTrue(TEXT("The reason has its Korean text"), !UDoEActionComposer::GetOptionReasonText(Acquire).IsEmpty());
	TestFalse(TEXT("Choosing Acquire is refused"), Composer->ChooseAction(EDoEComposedAction::Acquire));
	TestTrue(TEXT("Grow is on"), Composer->GetActionOption(EDoEComposedAction::Grow).bEnabled);

	TestTrue(TEXT("Grow is chosen"), Composer->ChooseAction(EDoEComposedAction::Grow));
	TestTrue(TEXT("The request is sent"), Composer->Confirm());
	TestEqual(TEXT("The Bonus Lap turn ends the Round"), Test.GameState->GetProgress().Round, 2);
	TestEqual(TEXT("The selection is cleared"), Composer->GetChosenDie(), 0);
	return true;
}

#endif
