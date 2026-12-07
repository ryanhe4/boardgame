#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoELimitedActionWidget.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	bool LimitedActionPanelHasHangul(const FString& Text)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedActionWidgetTest, "DynastyOfEras.Presentation.LimitedActionWidget.TakesOrDeclinesAPendingLimitedAction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedActionWidgetTest::RunTest(const FString& Parameters)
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
	UDoELimitedActionWidget* Widget = CreateWidget<UDoELimitedActionWidget>(Controller, UDoELimitedActionWidget::StaticClass());
	if (!TestNotNull(TEXT("The panel is made"), Widget))
	{
		return false;
	}
	Widget->SetActionComposer(Composer);
	TestFalse(TEXT("The panel is hidden without a limited action"), Widget->IsPanelShown());

	if (!TestTrue(TEXT("The Player Builds the Library"), Test.BuildNextToCapital(Library).IsActivated()))
	{
		return false;
	}
	TestTrue(TEXT("The panel shows while a limited action waits"), Widget->IsPanelShown());
	TestTrue(TEXT("It says so in Korean"), LimitedActionPanelHasHangul(Widget->GetShownPendingText().ToString()));
	TestTrue(TEXT("Take is on"), Widget->IsTakeEnabled());
	TestFalse(TEXT("Decline is off until one is taken up"), Widget->IsDeclineEnabled());

	Widget->ClickTake();
	TestEqual(TEXT("Take chooses the limited Acquire"), Composer->GetChosenLimitedAction(), 1);
	TestTrue(TEXT("Decline is on"), Widget->IsDeclineEnabled());
	Widget->ClickDecline();
	TestFalse(TEXT("Once declined and the turn passes, the panel hides"), Widget->IsPanelShown());
	TestFalse(TEXT("The turn passed"), Test.Active() == Player);
	return true;
}

#endif
