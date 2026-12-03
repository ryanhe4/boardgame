#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Engine/LocalPlayer.h"
#include "Presentation/DoEHudWidget.h"
#include "Presentation/DoEPlayerPortraitBar.h"
#include "Rules/DoEWares.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	void StockpileHudMakeLocal(ADoEPlayerController* Controller)
	{
		ULocalPlayer* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
		Controller->Player = LocalPlayer;
		LocalPlayer->PlayerController = Controller;
	}

	/** Gives the Player Count Wares of WareType (number Number) and publishes the Stockpile, as a Ship's Build does. */
	void StockpileHudGive(ADoEPlayerState* Player, const TCHAR* WareType, int32 Number, int32 Count)
	{
		TArray<DoE::Rules::FWare> Wares;
		Wares.Init({ FName(WareType), Number }, Count);
		Player->GetMutableStockpile().Take(Wares);
		Player->PublishTerritoryAndHoldingArea();
	}

	bool StockpileHudHasHangul(const FString& Text)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEHudShowsOwnStockpileTest, "DynastyOfEras.Presentation.Hud.ShowsAndFollowsTheViewersOwnStockpile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEHudShowsOwnStockpileTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Viewer = FDoEGameTestWorld::PlayerOf(Test.Controllers[0]);
	ADoEPlayerState* Other = FDoEGameTestWorld::PlayerOf(Test.Controllers[1]);
	StockpileHudGive(Viewer, TEXT("Ware3A"), 3, 2);
	StockpileHudMakeLocal(Test.Controllers[0]);
	const UDoEHudWidget* Hud = CreateWidget<UDoEHudWidget>(Test.Controllers[0], UDoEHudWidget::StaticClass());

	TestEqual(TEXT("The Stockpile shows its three slots"), Hud->GetShownStockpileSlotCount(), 3);
	const FString Held = Hud->GetStockpileSlotText(1).ToString();
	TestTrue(TEXT("Slot 1 names its Ware kind"), Held.Contains(TEXT("Ware3A")));
	TestTrue(TEXT("its number"), Held.Contains(TEXT("3")));
	TestTrue(TEXT("and how many, in Korean"), Held.Contains(TEXT("2")) && StockpileHudHasHangul(Held));
	TestTrue(TEXT("An empty slot says so in Korean"), StockpileHudHasHangul(Hud->GetStockpileSlotText(2).ToString()));
	TestFalse(TEXT("and names no Ware"), Hud->GetStockpileSlotText(2).ToString().Contains(TEXT("Ware")));

	StockpileHudGive(Other, TEXT("Ware5B"), 5, 1);
	TestFalse(TEXT("Another Player's Wares do not show"), Hud->GetStockpileSlotText(2).ToString().Contains(TEXT("Ware5B")));
	StockpileHudGive(Viewer, TEXT("Ware5B"), 5, 1);
	TestTrue(TEXT("The viewer's new Ware shows at once"), Hud->GetStockpileSlotText(2).ToString().Contains(TEXT("Ware5B")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPortraitBarShowsStockpileTest, "DynastyOfEras.Presentation.PortraitBar.ShowsEachPlayersStockpile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPortraitBarShowsStockpileTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Viewer = FDoEGameTestWorld::PlayerOf(Test.Controllers[0]);
	ADoEPlayerState* Other = FDoEGameTestWorld::PlayerOf(Test.Controllers[1]);
	StockpileHudMakeLocal(Test.Controllers[0]);
	const UDoEPlayerPortraitBar* Bar = CreateWidget<UDoEPlayerPortraitBar>(Test.Controllers[0], UDoEPlayerPortraitBar::StaticClass());

	StockpileHudGive(Other, TEXT("Ware4B"), 4, 3);
	const FString Shown = Bar->GetPortraitStockpileText(Other).ToString();
	TestTrue(TEXT("Another Player's portrait shows their Ware kind"), Shown.Contains(TEXT("Ware4B")));
	TestTrue(TEXT("and how many"), Shown.Contains(TEXT("3")));
	TestTrue(TEXT("in Korean"), StockpileHudHasHangul(Shown));
	TestFalse(TEXT("The viewer's own portrait does not show it"), Bar->GetPortraitStockpileText(Viewer).ToString().Contains(TEXT("Ware4B")));
	TestTrue(TEXT("A Player without a portrait shows nothing"), Bar->GetPortraitStockpileText(nullptr).IsEmpty());
	return true;
}

#endif
