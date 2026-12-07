#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoEPendingActionWidget.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	bool PendingActionPanelHasHangul(const FString& Text)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPendingActionWidgetTest, "DynastyOfEras.Presentation.PendingActionWidget.DeclinesTheCurrentPendingAction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPendingActionWidgetTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.AddTile(TEXT("Temple"), EDoETileCategory::Building);
	Test.GameMode->Eras[0]->MarketTiles.Last().Count = 12;
	UDoETileDefinition* Library = Test.AddTile(TEXT("Library"), EDoETileCategory::Building);
	Test.GameMode->Eras.Last()->MarketTiles.Add(Test.GameMode->Eras[0]->MarketTiles.Pop());
	Library->LimitedAcquireCategories = { EDoETileCategory::Building };
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	ADoEPlayerController* Controller = Test.ControllerOf(Player);
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Controller);
	UDoEPendingActionWidget* Widget = CreateWidget<UDoEPendingActionWidget>(Controller, UDoEPendingActionWidget::StaticClass());
	if (!TestNotNull(TEXT("The panel is made"), Widget))
	{
		return false;
	}
	Widget->SetActionComposer(Composer);
	TestFalse(TEXT("The panel is hidden without a pending action"), Widget->IsPanelShown());

	if (!TestTrue(TEXT("The Player Builds the Library"), Test.BuildNextToCapital(Library).IsActivated()))
	{
		return false;
	}
	TestTrue(TEXT("The panel shows while a limited action waits"), Widget->IsPanelShown());
	TestTrue(TEXT("It says so in Korean"), PendingActionPanelHasHangul(Widget->GetShownPendingText().ToString()));
	TestFalse(TEXT("Next is off: no other pending action waits"), Widget->IsNextEnabled());
	TestEqual(TEXT("The limited Acquire is current"), Composer->GetCurrentPendingAction(), 1);
	TestTrue(TEXT("Decline is on for it"), Widget->IsDeclineEnabled());
	Widget->ClickDecline();
	TestFalse(TEXT("Once declined and the turn passes, the panel hides"), Widget->IsPanelShown());
	TestFalse(TEXT("The turn passed"), Test.Active() == Player);
	return true;
}

#endif
