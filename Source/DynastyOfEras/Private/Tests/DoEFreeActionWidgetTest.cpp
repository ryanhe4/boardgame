#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Engine/LocalPlayer.h"
#include "GAS/DoEActionEffects.h"
#include "Internationalization/StringTableRegistry.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoEFreeActionWidget.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	bool FreeActionPanelHasHangul(const FString& Text)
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

	bool FreeActionPanelIsFromStringTable(const FText& Text)
	{
		FName TableId;
		FTextKey Key;
		return FTextInspector::GetTableIdAndKey(Text, TableId, Key) && FStringTableRegistry::Get().FindStringTable(TableId).IsValid();
	}

	/** The active Player Builds a Village giving one Free Action, with Action Die 1 set to 1, next to a Farm. */
	bool FreeActionPanelEarnOne(const FDoEGameTestWorld& Test, const UDoETileDefinition* Village)
	{
		ADoEPlayerState* Player = Test.Active();
		FDoEGameTestWorld::Place(Player, Test.GameMode->Eras[0]->MarketTiles[0].Tile, FHex(2, 0));
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 1);
		Player->GetMutableHoldingArea().Add(Village->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
		FDoEActionTargetData Build = FDoEGameTestWorld::Die(1);
		Build.HoldingAreaSlot = 1;
		Build.SetTargetHex(FHex(3, 0));
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle()).IsActivated();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionWidgetTest, "DynastyOfEras.Presentation.FreeActionWidget.ShowsValuesAndDeclineDuringAFreeAction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionWidgetTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoETileDefinition* Village = Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
	Village->FreeActions = 1;
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	ADoEPlayerController* Controller = Test.ControllerOf(Player);
	ULocalPlayer* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
	Controller->Player = LocalPlayer;
	LocalPlayer->PlayerController = Controller;
	UDoEFreeActionWidget* Widget = CreateWidget<UDoEFreeActionWidget>(Controller, UDoEFreeActionWidget::StaticClass());
	if (!TestNotNull(TEXT("The panel is made"), Widget))
	{
		return false;
	}
	UDoEActionComposer* Composer = Controller->GetActionComposer();
	Widget->SetActionComposer(Composer);
	TestFalse(TEXT("The panel is hidden without a Free Action"), Widget->IsPanelShown());

	if (!TestTrue(TEXT("Building the Village earns a Free Action"), FreeActionPanelEarnOne(Test, Village)))
	{
		return false;
	}
	TestTrue(TEXT("The panel shows during a Free Action"), Widget->IsPanelShown());
	const FText Left = Widget->GetShownLeftText();
	TestTrue(TEXT("It shows how many are left"), Left.ToString().Contains(TEXT("1")));
	TestTrue(TEXT("Written in Korean"), FreeActionPanelHasHangul(Left.ToString()));
	TestTrue(TEXT("The timeout notice is written in Korean"), FreeActionPanelHasHangul(Widget->GetShownTimeoutNotice().ToString()));
	TestTrue(TEXT("The timeout notice comes from a String Table"), FreeActionPanelIsFromStringTable(Widget->GetShownTimeoutNotice()));
	for (int32 Value = 1; Value <= 6; ++Value)
	{
		TestTrue(FString::Printf(TEXT("Value %d's button is on"), Value), Widget->IsValueEnabled(Value));
	}
	TestTrue(TEXT("Decline is on"), Widget->IsDeclineEnabled());
	const FText DeclineLabel = UDoEFreeActionWidget::GetFreeActionText(TEXT("Button.Decline"));
	TestTrue(TEXT("Decline's label is written in Korean"), FreeActionPanelHasHangul(DeclineLabel.ToString()));

	Composer->ChooseFreeActionValue(3);
	TestEqual(TEXT("The chosen value is shown"), Widget->GetShownValue(), 3);
	Composer->DeclineFreeAction();
	TestFalse(TEXT("Once declined and the turn passes, the panel hides"), Widget->IsPanelShown());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionWidgetTimerTest, "DynastyOfEras.Presentation.FreeActionWidget.ShowsEachFreeActionsOwnTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionWidgetTimerTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->ActionTimeLimitSeconds = 30.f;
	UDoETileDefinition* Village = Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
	Village->FreeActions = 2;
	Test.StartGame();
	ADoEPlayerController* Controller = Test.ControllerOf(Test.Active());
	FDoEGameTestWorld::MakeLocal(Controller);
	UDoEFreeActionWidget* Widget = CreateWidget<UDoEFreeActionWidget>(Controller, UDoEFreeActionWidget::StaticClass());
	UDoEActionComposer* Composer = Controller->GetActionComposer();
	Widget->SetActionComposer(Composer);
	TestEqual(TEXT("No Free Action time is shown without one"), Widget->GetShownSecondsLeft(), 0);

	Test.World->TimeSeconds += 20.f;
	if (!TestTrue(TEXT("Building the Village earns two Free Actions"), FreeActionPanelEarnOne(Test, Village)))
	{
		return false;
	}
	TestEqual(TEXT("The first Free Action gets the whole time"), Widget->GetShownSecondsLeft(), 30);
	TestTrue(TEXT("Its seconds are drawn"), Widget->GetShownTimerText().ToString().Contains(TEXT("30")));
	TestTrue(TEXT("In Korean"), FreeActionPanelHasHangul(Widget->GetShownTimerText().ToString()));
	Test.World->TimeSeconds += 12.5f;
	TestEqual(TEXT("Time passing counts down, rounding up"), Widget->GetShownSecondsLeft(), 18);

	TestTrue(TEXT("One Free Action is declined"), Composer->DeclineFreeAction());
	TestEqual(TEXT("One is left"), Test.GameState->GetProgress().CountFreeActions(), 1);
	TestEqual(TEXT("The next Free Action gets the whole time again"), Widget->GetShownSecondsLeft(), 30);
	return true;
}

#endif
