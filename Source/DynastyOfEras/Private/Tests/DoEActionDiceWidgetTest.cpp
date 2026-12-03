#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Engine/LocalPlayer.h"
#include "Internationalization/StringTableRegistry.h"
#include "GAS/DoEActionEffects.h"
#include "Presentation/DoEActionDiceWidget.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** Makes Controller the controller of a local player, as on the machine of the human it belongs to, and puts up the Action Dice panel for it. */
	UDoEActionDiceWidget* MakeDiceWidgetFor(ADoEPlayerController* Controller)
	{
		FDoEGameTestWorld::MakeLocal(Controller);
		return CreateWidget<UDoEActionDiceWidget>(Controller, UDoEActionDiceWidget::StaticClass());
	}

	void SetDice(ADoEPlayerState* Player, int32 Die1, int32 Die2)
	{
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, Die1);
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 2, Die2);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionDiceWidgetShowsOwnDiceTest, "DynastyOfEras.Presentation.ActionDiceWidget.ShowsOnlyTheViewersOwnDice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionDiceWidgetShowsOwnDiceTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Viewer = FDoEGameTestWorld::PlayerOf(Test.Controllers[0]);
	ADoEPlayerState* Other = FDoEGameTestWorld::PlayerOf(Test.Controllers[1]);
	SetDice(Viewer, 2, 5);
	SetDice(Other, 6, 1);

	const UDoEActionDiceWidget* Widget = MakeDiceWidgetFor(Test.Controllers[0]);
	if (!TestNotNull(TEXT("The panel is made"), Widget))
	{
		return false;
	}
	TestEqual(TEXT("Action Die 1 shows the viewer's value"), Widget->GetShownDieValue(1), 2);
	TestEqual(TEXT("Action Die 2 shows the viewer's value"), Widget->GetShownDieValue(2), 5);
	TestFalse(TEXT("Action Die 1 is not used"), Widget->IsShownDieUsed(1));
	TestFalse(TEXT("Action Die 2 is not used"), Widget->IsShownDieUsed(2));

	Other->MarkActionDieUsed(1);
	TestFalse(TEXT("Another Player spending a die does not show on the viewer's panel"), Widget->IsShownDieUsed(1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionDiceWidgetFollowsDiceTest, "DynastyOfEras.Presentation.ActionDiceWidget.FollowsRollsAndUsedDice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionDiceWidgetFollowsDiceTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	// First in play order, who takes the first turn of the Round (also while a Roll Gathering delays it).
	ADoEPlayerState* First = Test.GameState->GetPlayOrder()[0];
	const UDoEActionDiceWidget* Widget = MakeDiceWidgetFor(Test.ControllerOf(First));

	SetDice(First, 3, 4);
	TestEqual(TEXT("A new value for Action Die 1 shows at once"), Widget->GetShownDieValue(1), 3);
	TestEqual(TEXT("A new value for Action Die 2 shows at once"), Widget->GetShownDieValue(2), 4);

	Test.GrowActive();
	TestTrue(TEXT("Action Die 1 shows as used after the viewer acts with it"), Widget->IsShownDieUsed(1));
	TestFalse(TEXT("Action Die 2 is still free"), Widget->IsShownDieUsed(2));

	Test.GrowActive();
	Test.GrowActive();
	TestTrue(TEXT("Both dice show as used after the viewer's second turn"), Widget->IsShownDieUsed(1) && Widget->IsShownDieUsed(2));

	Test.GrowActive();
	TestEqual(TEXT("A new Round has begun"), Test.GameState->GetProgress().Round, 2);
	TestFalse(TEXT("The new Round frees Action Die 1"), Widget->IsShownDieUsed(1));
	TestFalse(TEXT("The new Round frees Action Die 2"), Widget->IsShownDieUsed(2));
	TestEqual(TEXT("Action Die 1 shows the new roll"), Widget->GetShownDieValue(1),
		FMath::RoundToInt32(FDoEGameTestWorld::Attribute(First, UDoEAttributeSet::GetActionDie1Attribute())));
	TestEqual(TEXT("Action Die 2 shows the new roll"), Widget->GetShownDieValue(2),
		FMath::RoundToInt32(FDoEGameTestWorld::Attribute(First, UDoEAttributeSet::GetActionDie2Attribute())));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionDiceWidgetLateJoinTest, "DynastyOfEras.Presentation.ActionDiceWidget.ShowsCurrentDiceWhenPutUpMidRound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionDiceWidgetLateJoinTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	// First in play order, who takes the first turn of the Round (also while a Roll Gathering delays it).
	ADoEPlayerState* First = Test.GameState->GetPlayOrder()[0];
	SetDice(First, 6, 6);
	Test.GrowActive();

	// Put up only now, as for a player who joins or comes back mid-Round.
	const UDoEActionDiceWidget* Widget = MakeDiceWidgetFor(Test.ControllerOf(First));
	TestEqual(TEXT("Action Die 1 shows its value"), Widget->GetShownDieValue(1), 6);
	TestEqual(TEXT("Action Die 2 shows its value"), Widget->GetShownDieValue(2), 6);
	TestTrue(TEXT("Action Die 1 shows as already used"), Widget->IsShownDieUsed(1));
	TestFalse(TEXT("Action Die 2 shows as free"), Widget->IsShownDieUsed(2));
	return true;
}

namespace
{
	bool HasHangul(const FString& Text)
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
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionDiceWidgetKoreanTextTest, "DynastyOfEras.Presentation.ActionDiceWidget.WritesDiceInKoreanFromStringTable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionDiceWidgetKoreanTextTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	// First in play order, who takes the first turn of the Round (also while a Roll Gathering delays it).
	ADoEPlayerState* First = Test.GameState->GetPlayOrder()[0];
	SetDice(First, 3, 5);
	Test.GrowActive();
	const UDoEActionDiceWidget* Widget = MakeDiceWidgetFor(Test.ControllerOf(First));

	const FString Free = Widget->GetDieText(2).ToString();
	const FString Used = Widget->GetDieText(1).ToString();
	TestTrue(TEXT("A free die is written in Korean"), HasHangul(Free));
	TestTrue(TEXT("A free die's text shows its value"), Free.Contains(TEXT("5")));
	TestTrue(TEXT("A used die is written in Korean"), HasHangul(Used));
	TestTrue(TEXT("A used die's text shows its value"), Used.Contains(TEXT("3")));
	TestTrue(TEXT("A used die reads differently from a free one"), Used.Len() > Free.Len());

	FName TableId;
	FTextKey Key;
	TestTrue(TEXT("The text comes from a String Table"), FTextInspector::GetTableIdAndKey(UDoEActionDiceWidget::GetUsedDieFormat(), TableId, Key));
	TestNotNull(TEXT("That String Table is registered"), FStringTableRegistry::Get().FindStringTable(TableId).Get());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionDiceWidgetReasonTest, "DynastyOfEras.Presentation.ActionDiceWidget.ShowsWhyTheComposerRefuses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionDiceWidgetReasonTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerController* Controller = Test.ControllerOf(Test.Active());
	UDoEActionDiceWidget* Widget = MakeDiceWidgetFor(Controller);
	UDoEActionComposer* Composer = Controller->GetActionComposer();
	Widget->SetActionComposer(Composer);

	TestEqual(TEXT("Before any choice the panel says a die comes first"), Widget->GetShownReason().ToString(),
		UDoEActionComposer::GetBlockText(EDoEComposerBlock::NoDieChosen).ToString());

	// The server no longer has the Grow Ability, so it refuses.
	Test.Active()->GetAbilitySystemComponent()->ClearAllAbilities();
	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Grow);
	Composer->Confirm();
	TestEqual(TEXT("The panel shows the server's reason"), Widget->GetShownReason().ToString(),
		UDoEActionComposer::GetRejectionText(EDoEActionRejection::NoAbilityActivated).ToString());

	ADoEPlayerController* WaitingController = Test.ControllerOf(Test.Waiting());
	UDoEActionDiceWidget* Waiting = MakeDiceWidgetFor(WaitingController);
	Waiting->SetActionComposer(WaitingController->GetActionComposer());
	TestNotNull(TEXT("The waiting Player has a composer"), Waiting->GetActionComposer());
	TestTrue(TEXT("Off turn the reason line stays empty"), Waiting->GetShownReason().IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionDiceWidgetShowHideTest, "DynastyOfEras.Presentation.ActionDiceWidget.ShowsAndHidesOnRequest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionDiceWidgetShowHideTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	UDoEActionDiceWidget* Widget = MakeDiceWidgetFor(Test.Controllers[0]);

	TestTrue(TEXT("The panel shows from the start"), Widget->AreActionDiceShown());
	Widget->HideActionDice();
	TestFalse(TEXT("HideActionDice hides it"), Widget->AreActionDiceShown());
	SetDice(FDoEGameTestWorld::PlayerOf(Test.Controllers[0]), 4, 2);
	TestEqual(TEXT("A hidden panel still follows the dice"), Widget->GetShownDieValue(1), 4);
	Widget->ShowActionDice();
	TestTrue(TEXT("ShowActionDice shows it again"), Widget->AreActionDiceShown());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionDiceWidgetActionReasonsTest, "DynastyOfEras.Presentation.ActionDiceWidget.ShowsWhyEachActionIsOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionDiceWidgetActionReasonsTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	ADoEPlayerController* Controller = Test.ControllerOf(Player);
	UDoEActionDiceWidget* Widget = MakeDiceWidgetFor(Controller);
	UDoEActionComposer* Composer = Controller->GetActionComposer();
	Widget->SetActionComposer(Composer);
	const FString HoldingAreaEmpty = UDoEActionComposer::GetBlockText(EDoEComposerBlock::HoldingAreaEmpty).ToString();

	Composer->ChooseDie(1);
	TestTrue(TEXT("The reason line says why Build is off"), Widget->GetShownActionsReason().ToString().Contains(HoldingAreaEmpty));
	// A tile arrives in the Holding Area with no choice made: the panel follows it.
	Player->GetMutableHoldingArea().Add(Test.GameMode->Eras[0]->MarketTiles[0].Tile->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
	Player->PublishTerritoryAndHoldingArea();
	TestFalse(TEXT("Once a tile is held, Build's reason is gone"), Widget->GetShownActionsReason().ToString().Contains(HoldingAreaEmpty));

	Composer->Cancel();
	FDoEGameTestWorld::RollGoldenAge(Player);
	TestTrue(TEXT("A Golden Age waiting is shown as the reason the dice are off"), Widget->GetShownActionsReason().ToString().Contains(
		UDoEActionComposer::GetRejectionText(EDoEActionRejection::GoldenAgeChoicePending).ToString()));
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
	Composer->ChooseDie(1);
	TestTrue(TEXT("The reason line says why Acquire is off in a Bonus Lap"), Widget->GetShownActionsReason().ToString().Contains(
		UDoEActionComposer::GetRejectionText(EDoEActionRejection::NoAcquireInBonusLap).ToString()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionDiceWidgetGrowPreviewTest, "DynastyOfEras.Presentation.ActionDiceWidget.ShowsWhatAGrowGains",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionDiceWidgetGrowPreviewTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerController* Controller = Test.ControllerOf(Test.Active());
	UDoEActionDiceWidget* Widget = MakeDiceWidgetFor(Controller);
	UDoEActionComposer* Composer = Controller->GetActionComposer();
	Widget->SetActionComposer(Composer);
	TestTrue(TEXT("No Grow line before Grow is chosen"), Widget->GetShownGrowPreview().IsEmpty());
	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Grow);
	const FString Line = Widget->GetShownGrowPreview().ToString();
	TestTrue(TEXT("The Grow line says how much Population"), Line.Contains(TEXT("2")));
	TestTrue(TEXT("Written in Korean"), Line.Contains(TEXT("\uC778\uAD6C")));
	return true;
}

#endif
