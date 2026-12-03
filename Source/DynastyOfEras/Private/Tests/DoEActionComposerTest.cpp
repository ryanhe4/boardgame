#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Engine/LocalPlayer.h"
#include "GAS/DoEActionAbilities.h"
#include "Internationalization/StringTableRegistry.h"
#include "Presentation/DoEActionComposer.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	float ComposerPopulationOf(const ADoEPlayerState* Player)
	{
		return FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetPopulationAttribute());
	}

	bool ComposerHasHangul(const FString& Text)
	{
		for (const TCHAR Character : Text)
		{
			if (Character >= 0xAC00 && Character <= 0xD7A3)
			{
				return true;
			}
		}
		return false;
	}

	bool IsFromStringTable(const FText& Text)
	{
		FName TableId;
		FTextKey Key;
		return FTextInspector::GetTableIdAndKey(Text, TableId, Key) && FStringTableRegistry::Get().FindStringTable(TableId).IsValid();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerLocalOnlyTest, "DynastyOfEras.Presentation.ActionComposer.IsMadeOnlyForTheLocalPlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerLocalOnlyTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();

	TestNull(TEXT("A controller without a local player has no composer"), Test.Controllers[1]->GetActionComposer());
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.Controllers[0]);
	TestNotNull(TEXT("The local player's controller makes a composer"), Composer);
	TestTrue(TEXT("It keeps the same composer"), Test.Controllers[0]->GetActionComposer() == Composer);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerOffTurnTest, "DynastyOfEras.Presentation.ActionComposer.TakesNoInputOffTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerOffTurnTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Test.Waiting()));

	TestEqual(TEXT("Off turn there is nothing to do"), Composer->GetTask(), EDoEComposerTask::None);
	const FDoEComposerOption Die = Composer->GetDieOption(1);
	TestFalse(TEXT("No Action Die can be chosen off turn"), Die.bEnabled);
	TestEqual(TEXT("Because the composer takes no input"), Die.Block, EDoEComposerBlock::NoInput);
	TestFalse(TEXT("Choosing one is refused"), Composer->ChooseDie(1));
	TestFalse(TEXT("Grow is off"), Composer->GetActionOption(EDoEComposedAction::Grow).bEnabled);
	TestFalse(TEXT("Confirm is off"), Composer->GetConfirmOption().bEnabled);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerRollGatheringTest, "DynastyOfEras.Presentation.ActionComposer.TakesNoInputDuringRollGathering",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerRollGatheringTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.Controllers[0]);
	TestEqual(TEXT("Before the game there is nothing to do"), Composer->GetTask(), EDoEComposerTask::None);

	// Started, but the first Round's Roll Gathering still plays: nobody is active yet.
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* First = Test.GameState->GetPlayOrder()[0];
	Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(First));
	TestEqual(TEXT("During Roll Gathering there is nothing to do"), Composer->GetTask(), EDoEComposerTask::None);
	TestEqual(TEXT("The Action Dice wait for the turn"), Composer->GetDieOption(1).Block, EDoEComposerBlock::NoInput);

	Test.FinishRollGathering();
	TestEqual(TEXT("Once the turn starts the first Player acts with an Action Die"), Composer->GetTask(), EDoEComposerTask::ActionDie);
	TestTrue(TEXT("Action Die 1 can be chosen"), Composer->GetDieOption(1).bEnabled);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerUsedDieTest, "DynastyOfEras.Presentation.ActionComposer.RefusesAUsedActionDie",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerUsedDieTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(First));
	Test.GrowActive();
	Test.GrowActive();
	TestTrue(TEXT("The first Player's second turn"), Test.Active() == First);

	const FDoEComposerOption Used = Composer->GetDieOption(1);
	TestFalse(TEXT("The used Action Die is off"), Used.bEnabled);
	TestEqual(TEXT("Because it was used"), Used.Rejection, EDoEActionRejection::ActionDieUsed);
	TestFalse(TEXT("Choosing it is refused"), Composer->ChooseDie(1));
	TestTrue(TEXT("The other Action Die is on"), Composer->GetDieOption(2).bEnabled);
	TestTrue(TEXT("Choosing it is accepted"), Composer->ChooseDie(2));
	TestEqual(TEXT("It is the chosen die"), Composer->GetChosenDie(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerGrowTest, "DynastyOfEras.Presentation.ActionComposer.ConfirmsAGrowOnTheServer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerGrowTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(First));
	const float PopulationBefore = ComposerPopulationOf(First);

	TestEqual(TEXT("Confirm waits for an Action Die"), Composer->GetConfirmOption().Block, EDoEComposerBlock::NoDieChosen);
	TestEqual(TEXT("Grow waits for an Action Die"), Composer->GetActionOption(EDoEComposedAction::Grow).Block, EDoEComposerBlock::NoDieChosen);
	TestTrue(TEXT("Action Die 1 is chosen"), Composer->ChooseDie(1));
	TestTrue(TEXT("Grow is on"), Composer->GetActionOption(EDoEComposedAction::Grow).bEnabled);
	TestEqual(TEXT("Confirm waits for an action"), Composer->GetConfirmOption().Block, EDoEComposerBlock::NoActionChosen);
	TestTrue(TEXT("Grow is chosen"), Composer->ChooseAction(EDoEComposedAction::Grow));
	TestTrue(TEXT("Confirm is on"), Composer->GetConfirmOption().bEnabled);

	TestTrue(TEXT("The request is sent"), Composer->Confirm());
	TestEqual(TEXT("The server Grows the Player"), ComposerPopulationOf(First), PopulationBefore + DoE::Rules::GrowPopulation);
	TestTrue(TEXT("Action Die 1 is used"), FDoEGameTestWorld::HasTag(First, DoE::Tags::State_ActionDie_1_Used));
	TestEqual(TEXT("The chosen die is cleared"), Composer->GetChosenDie(), 0);
	TestEqual(TEXT("The chosen action is cleared"), Composer->GetChosenAction(), EDoEComposedAction::None);
	TestFalse(TEXT("No request is in flight"), Composer->IsAwaitingResult());
	TestEqual(TEXT("The turn passed, so there is nothing to do"), Composer->GetTask(), EDoEComposerTask::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerBackCancelTest, "DynastyOfEras.Presentation.ActionComposer.StepsBackAndCancels",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerBackCancelTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Test.Active()));
	Composer->ChooseDie(2);
	Composer->ChooseAction(EDoEComposedAction::Grow);

	Composer->Back();
	TestEqual(TEXT("Back drops the action"), Composer->GetChosenAction(), EDoEComposedAction::None);
	TestEqual(TEXT("Back keeps the die"), Composer->GetChosenDie(), 2);
	Composer->Back();
	TestEqual(TEXT("Back again drops the die"), Composer->GetChosenDie(), 0);

	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Grow);
	Composer->Cancel();
	TestEqual(TEXT("Cancel drops the die"), Composer->GetChosenDie(), 0);
	TestEqual(TEXT("Cancel drops the action"), Composer->GetChosenAction(), EDoEComposedAction::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerAwaitingTest, "DynastyOfEras.Presentation.ActionComposer.TurnsConfirmOffUntilTheResult",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerAwaitingTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	ADoEPlayerController* Controller = Test.ControllerOf(First);
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Controller);
	// Holds the request on its way to the server, as the network would.
	TArray<TPair<FGameplayTag, FGameplayAbilityTargetDataHandle>> InFlight;
	Composer->SetRequestSender([&InFlight](FGameplayTag EventTag, const FGameplayAbilityTargetDataHandle& TargetData)
	{
		InFlight.Emplace(EventTag, TargetData);
	});

	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Grow);
	TestTrue(TEXT("The request is sent"), Composer->Confirm());
	TestEqual(TEXT("One request is on its way"), InFlight.Num(), 1);
	TestTrue(TEXT("The composer waits for its result"), Composer->IsAwaitingResult());
	const FDoEComposerOption Confirm = Composer->GetConfirmOption();
	TestFalse(TEXT("Confirm is off meanwhile"), Confirm.bEnabled);
	TestEqual(TEXT("Because a result is awaited"), Confirm.Block, EDoEComposerBlock::AwaitingResult);
	TestFalse(TEXT("Confirming again is refused"), Composer->Confirm());
	TestEqual(TEXT("No second request is sent"), InFlight.Num(), 1);

	Controller->ServerRequestAction(InFlight[0].Key, InFlight[0].Value);
	TestFalse(TEXT("The result ends the wait"), Composer->IsAwaitingResult());
	TestEqual(TEXT("And the accepted action clears the selection"), Composer->GetChosenDie(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerCancelInFlightTest, "DynastyOfEras.Presentation.ActionComposer.CancelKeepsARequestInFlight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerCancelInFlightTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	ADoEPlayerController* Controller = Test.ControllerOf(First);
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Controller);
	TArray<TPair<FGameplayTag, FGameplayAbilityTargetDataHandle>> InFlight;
	Composer->SetRequestSender([&InFlight](FGameplayTag EventTag, const FGameplayAbilityTargetDataHandle& TargetData)
	{
		InFlight.Emplace(EventTag, TargetData);
	});
	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Grow);
	Composer->Confirm();

	Composer->Cancel();
	TestTrue(TEXT("Cancel does not end the wait for a request on its way"), Composer->IsAwaitingResult());
	TestEqual(TEXT("Confirm stays off"), Composer->GetConfirmOption().Block, EDoEComposerBlock::AwaitingResult);
	TestFalse(TEXT("Confirming again is refused"), Composer->Confirm());
	TestEqual(TEXT("No second request is sent"), InFlight.Num(), 1);
	TestEqual(TEXT("The request's die stays chosen"), Composer->GetChosenDie(), 1);
	if (InFlight.Num() == 0)
	{
		return false;
	}

	// The server refuses it: its reason belongs to the selection it was made from.
	First->GetAbilitySystemComponent()->ClearAllAbilities();
	Controller->ServerRequestAction(InFlight[0].Key, InFlight[0].Value);
	TestFalse(TEXT("The refusal ends the wait"), Composer->IsAwaitingResult());
	TestEqual(TEXT("Its reason is shown"), Composer->GetLastRejection(), EDoEActionRejection::NoAbilityActivated);
	TestEqual(TEXT("With the die the request was made with"), Composer->GetChosenDie(), 1);
	TestEqual(TEXT("And its action"), Composer->GetChosenAction(), EDoEComposedAction::Grow);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerFrozenInFlightTest, "DynastyOfEras.Presentation.ActionComposer.FreezesTheChoicesWhileARequestIsInFlight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerFrozenInFlightTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	ADoEPlayerController* Controller = Test.ControllerOf(First);
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Controller);
	TArray<TPair<FGameplayTag, FGameplayAbilityTargetDataHandle>> InFlight;
	Composer->SetRequestSender([&InFlight](FGameplayTag EventTag, const FGameplayAbilityTargetDataHandle& TargetData)
	{
		InFlight.Emplace(EventTag, TargetData);
	});
	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Grow);
	Composer->Confirm();
	if (!TestEqual(TEXT("One request is on its way"), InFlight.Num(), 1))
	{
		return false;
	}

	const FDoEComposerOption OtherDie = Composer->GetDieOption(2);
	TestFalse(TEXT("The other die is off meanwhile"), OtherDie.bEnabled);
	TestEqual(TEXT("Because a result is awaited"), OtherDie.Block, EDoEComposerBlock::AwaitingResult);
	TestFalse(TEXT("Choosing it is refused"), Composer->ChooseDie(2));
	TestEqual(TEXT("Every action says a result is awaited"), Composer->GetActionOption(EDoEComposedAction::Trade).Block,
		EDoEComposerBlock::AwaitingResult);
	TestFalse(TEXT("Choosing another action is refused"), Composer->ChooseAction(EDoEComposedAction::Trade));
	TestEqual(TEXT("The die adjustment says a result is awaited"), Composer->GetDieAdjustOption(1).Block, EDoEComposerBlock::AwaitingResult);
	Composer->Back();
	TestEqual(TEXT("Back drops nothing meanwhile"), Composer->GetChosenAction(), EDoEComposedAction::Grow);
	TestEqual(TEXT("The request's die stays chosen"), Composer->GetChosenDie(), 1);

	Controller->ServerRequestAction(InFlight[0].Key, InFlight[0].Value);
	TestFalse(TEXT("The result ends the wait"), Composer->IsAwaitingResult());
	TestEqual(TEXT("The accepted action clears the die"), Composer->GetChosenDie(), 0);
	TestEqual(TEXT("And the action"), Composer->GetChosenAction(), EDoEComposedAction::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerGrowPreviewTest, "DynastyOfEras.Presentation.ActionComposer.ShowsWhatAGrowGains",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerGrowPreviewTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Test.Active()));
	TestEqual(TEXT("Nothing to gain before Grow is chosen"), Composer->GetGrowPreview(), 0);
	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Grow);
	TestEqual(TEXT("A Grow gains 2 Population"), Composer->GetGrowPreview(), 2);
	TestTrue(TEXT("And can be confirmed at once"), Composer->GetConfirmOption().bEnabled);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerRejectedTest, "DynastyOfEras.Presentation.ActionComposer.KeepsTheSelectionWhenRejected",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerRejectedTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(First));
	UAbilitySystemComponent* Asc = First->GetAbilitySystemComponent();
	// The server no longer has the Grow Ability: a refusal the composer cannot foresee.
	Asc->ClearAllAbilities();
	const float PopulationBefore = ComposerPopulationOf(First);

	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Grow);
	TestTrue(TEXT("The request is sent"), Composer->Confirm());
	TestEqual(TEXT("The server's reason is kept"), Composer->GetLastRejection(), EDoEActionRejection::NoAbilityActivated);
	const FString Reason = Composer->GetLastRejectionText().ToString();
	TestTrue(TEXT("The reason is written in Korean"), ComposerHasHangul(Reason));
	TestTrue(TEXT("The reason comes from a String Table"), IsFromStringTable(Composer->GetLastRejectionText()));
	TestEqual(TEXT("The die stays chosen"), Composer->GetChosenDie(), 1);
	TestEqual(TEXT("The action stays chosen"), Composer->GetChosenAction(), EDoEComposedAction::Grow);
	TestFalse(TEXT("No request is in flight"), Composer->IsAwaitingResult());
	TestTrue(TEXT("Confirm is on again"), Composer->GetConfirmOption().bEnabled);
	TestEqual(TEXT("Nothing changed on the server"), ComposerPopulationOf(First), PopulationBefore);

	Asc->GiveAbility(FGameplayAbilitySpec(UDoEGrowAbility::StaticClass(), 1, INDEX_NONE, First));
	TestTrue(TEXT("The request is sent again"), Composer->Confirm());
	TestEqual(TEXT("This time the server Grows the Player"), ComposerPopulationOf(First), PopulationBefore + DoE::Rules::GrowPopulation);
	TestEqual(TEXT("The reason is gone"), Composer->GetLastRejection(), EDoEActionRejection::None);
	TestEqual(TEXT("The selection is cleared"), Composer->GetChosenDie(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerTurnChangeTest, "DynastyOfEras.Presentation.ActionComposer.ClearsTheSelectionWhenTheTurnPasses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerTurnChangeTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Test.Active()));
	Composer->ChooseDie(2);
	Composer->ChooseAction(EDoEComposedAction::Grow);

	// The turn timer runs out and the server acts for the Player.
	Test.TimeOutActive();
	TestEqual(TEXT("The chosen die is cleared"), Composer->GetChosenDie(), 0);
	TestEqual(TEXT("The chosen action is cleared"), Composer->GetChosenAction(), EDoEComposedAction::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerRejectionTextTest, "DynastyOfEras.Presentation.ActionComposer.WritesEveryReasonInKoreanFromStringTable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerRejectionTextTest::RunTest(const FString& Parameters)
{
	const UEnum* Rejections = StaticEnum<EDoEActionRejection>();
	TSet<FString> Texts;
	for (int32 Index = 0; Index < Rejections->NumEnums() - 1; ++Index)
	{
		const EDoEActionRejection Rejection = static_cast<EDoEActionRejection>(Rejections->GetValueByIndex(Index));
		if (Rejection == EDoEActionRejection::None)
		{
			continue;
		}
		const FText Text = UDoEActionComposer::GetRejectionText(Rejection);
		const FString Name = Rejections->GetNameStringByIndex(Index);
		TestTrue(FString::Printf(TEXT("%s is written in Korean"), *Name), ComposerHasHangul(Text.ToString()));
		TestTrue(FString::Printf(TEXT("%s comes from a String Table"), *Name), IsFromStringTable(Text));
		Texts.Add(Text.ToString());
	}
	TestEqual(TEXT("Every reason has its own text"), Texts.Num(), Rejections->NumEnums() - 2);

	const UEnum* Blocks = StaticEnum<EDoEComposerBlock>();
	for (int32 Index = 0; Index < Blocks->NumEnums() - 1; ++Index)
	{
		const EDoEComposerBlock Block = static_cast<EDoEComposerBlock>(Blocks->GetValueByIndex(Index));
		if (Block != EDoEComposerBlock::None)
		{
			TestTrue(FString::Printf(TEXT("%s is written in Korean"), *Blocks->GetNameStringByIndex(Index)),
				ComposerHasHangul(UDoEActionComposer::GetBlockText(Block).ToString()));
		}
	}
	return true;
}

#endif
