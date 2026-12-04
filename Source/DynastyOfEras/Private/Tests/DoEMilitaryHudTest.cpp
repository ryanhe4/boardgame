#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEAttributeSet.h"
#include "GAS/DoEGameplayTags.h"
#include "Presentation/DoEHudWidget.h"
#include "Presentation/DoEPlayerPortraitBar.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** Adds a Barracks type with Military 2 to the game. Call before StartDynastyGame. */
	UDoETileDefinition* MilitaryHudAddBarracks(const FDoEGameTestWorld& Test)
	{
		UDoETileDefinition* Barracks = Test.AddTile(TEXT("Barracks"), EDoETileCategory::Building);
		Barracks->Military = 2;
		return Barracks;
	}

	/** The active Player Builds Tile from Holding Area slot 1 on Hex with Action Die 1, set to 3. */
	FDoEActionResult MilitaryHudBuild(const FDoEGameTestWorld& Test, const UDoETileDefinition* Tile, const FHex& Hex)
	{
		ADoEPlayerState* Player = Test.Active();
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 3);
		Player->GetMutableHoldingArea().Add(Tile->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
		FDoEActionTargetData Data = FDoEGameTestWorld::Die(1);
		Data.HoldingAreaSlot = 1;
		Data.SetTargetHex(Hex);
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Data.MakeHandle());
	}

	bool MilitaryHudHasHangul(const FString& Text)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEMilitaryFollowsBuildTest, "DynastyOfEras.Game.Military.FollowsBuilds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEMilitaryFollowsBuildTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Barracks = MilitaryHudAddBarracks(Test);
	Test.StartGame();
	ADoEPlayerState* Builder = Test.Active();
	const ADoEPlayerState* Other = Test.Waiting();
	TestEqual(TEXT("A Player starts with no Military"), Builder->GetMilitary(), 0);

	if (!TestTrue(TEXT("The Barracks is Built"), MilitaryHudBuild(Test, Barracks, FHex(1, 0)).IsActivated()))
	{
		return false;
	}
	TestEqual(TEXT("The Builder's Military counts the Barracks"), Builder->GetMilitary(), 2);
	TestEqual(TEXT("The other Player's Military does not change"), Other->GetMilitary(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEHudShowsOwnMilitaryTest, "DynastyOfEras.Presentation.Hud.ShowsAndFollowsTheViewersOwnMilitary",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEHudShowsOwnMilitaryTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Barracks = MilitaryHudAddBarracks(Test);
	Test.StartGame();
	ADoEPlayerController* ViewerController = Test.ControllerOf(Test.Active());
	FDoEGameTestWorld::MakeLocal(ViewerController);
	const UDoEHudWidget* Hud = CreateWidget<UDoEHudWidget>(ViewerController, UDoEHudWidget::StaticClass());

	TestEqual(TEXT("The HUD shows no Military before any is Built"), Hud->GetShownMilitary(), 0);
	if (!TestTrue(TEXT("The Barracks is Built"), MilitaryHudBuild(Test, Barracks, FHex(1, 0)).IsActivated()))
	{
		return false;
	}
	TestEqual(TEXT("The HUD shows the viewer's new Military at once"), Hud->GetShownMilitary(), 2);
	const FString Shown = Hud->GetMilitaryText().ToString();
	TestTrue(TEXT("Its text has the value"), Shown.Contains(TEXT("2")));
	TestTrue(TEXT("in Korean"), MilitaryHudHasHangul(Shown));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPortraitBarShowsMilitaryTest, "DynastyOfEras.Presentation.PortraitBar.ShowsEachPlayersMilitary",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPortraitBarShowsMilitaryTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Barracks = MilitaryHudAddBarracks(Test);
	Test.StartGame();
	ADoEPlayerState* Builder = Test.Active();
	ADoEPlayerState* Viewer = Test.Waiting();
	Builder->SetPlayerName(TEXT("Builder"));
	Viewer->SetPlayerName(TEXT("Viewer"));
	FDoEGameTestWorld::MakeLocal(Test.ControllerOf(Viewer));
	const UDoEPlayerPortraitBar* Bar = CreateWidget<UDoEPlayerPortraitBar>(Test.ControllerOf(Viewer), UDoEPlayerPortraitBar::StaticClass());

	TestTrue(TEXT("Each portrait shows its Player's Military, 0 at first"), Bar->GetPortraitText(Builder).ToString().Contains(TEXT("0")));
	if (!TestTrue(TEXT("The Barracks is Built"), MilitaryHudBuild(Test, Barracks, FHex(1, 0)).IsActivated()))
	{
		return false;
	}
	const FString Shown = Bar->GetPortraitText(Builder).ToString();
	TestTrue(TEXT("Another Player's portrait shows their new Military"), Shown.Contains(TEXT("2")));
	TestTrue(TEXT("in Korean"), MilitaryHudHasHangul(Shown));
	TestFalse(TEXT("The viewer's own portrait does not show it"), Bar->GetPortraitText(Viewer).ToString().Contains(TEXT("2")));
	return true;
}

#endif
