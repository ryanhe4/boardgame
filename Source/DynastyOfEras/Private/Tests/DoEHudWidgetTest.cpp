#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Engine/LocalPlayer.h"
#include "Internationalization/StringTableRegistry.h"
#include "Data/DoETileDefinition.h"
#include "Presentation/DoEBoardLooks.h"
#include "Presentation/DoEHudWidget.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** Makes Controller the controller of a local player, as on the machine of the human it belongs to, and puts up the HUD for it. */
	UDoEHudWidget* MakeHudFor(ADoEPlayerController* Controller)
	{
		ULocalPlayer* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
		Controller->Player = LocalPlayer;
		LocalPlayer->PlayerController = Controller;
		return CreateWidget<UDoEHudWidget>(Controller, UDoEHudWidget::StaticClass());
	}

	void SetStat(ADoEPlayerState* Player, const FGameplayAttribute& Attribute, float Value)
	{
		Player->GetAbilitySystemComponent()->SetNumericAttributeBase(Attribute, Value);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEHudShowsOwnStatsTest, "DynastyOfEras.Presentation.Hud.ShowsOnlyTheViewersOwnResourcesAndScore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEHudShowsOwnStatsTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Viewer = FDoEGameTestWorld::PlayerOf(Test.Controllers[0]);
	ADoEPlayerState* Other = FDoEGameTestWorld::PlayerOf(Test.Controllers[1]);
	SetStat(Viewer, UDoEAttributeSet::GetFoodAttribute(), 1);
	SetStat(Viewer, UDoEAttributeSet::GetMaterialsAttribute(), 2);
	SetStat(Viewer, UDoEAttributeSet::GetLuxuriesAttribute(), 3);
	SetStat(Viewer, UDoEAttributeSet::GetGoldAttribute(), 4);
	SetStat(Viewer, UDoEAttributeSet::GetPopulationAttribute(), 5);
	SetStat(Viewer, UDoEAttributeSet::GetVictoryPointsAttribute(), 6);
	SetStat(Other, UDoEAttributeSet::GetGoldAttribute(), 40);

	const UDoEHudWidget* Hud = MakeHudFor(Test.Controllers[0]);
	if (!TestNotNull(TEXT("The HUD is made"), Hud))
	{
		return false;
	}
	TestEqual(TEXT("Food"), Hud->GetShownStat(EDoEHudStat::Food), 1);
	TestEqual(TEXT("Materials"), Hud->GetShownStat(EDoEHudStat::Materials), 2);
	TestEqual(TEXT("Luxuries"), Hud->GetShownStat(EDoEHudStat::Luxuries), 3);
	TestEqual(TEXT("Gold"), Hud->GetShownStat(EDoEHudStat::Gold), 4);
	TestEqual(TEXT("Population"), Hud->GetShownStat(EDoEHudStat::Population), 5);
	TestEqual(TEXT("Victory Points"), Hud->GetShownStat(EDoEHudStat::VictoryPoints), 6);

	SetStat(Other, UDoEAttributeSet::GetVictoryPointsAttribute(), 60);
	TestEqual(TEXT("Another Player's change does not show on the viewer's HUD"), Hud->GetShownStat(EDoEHudStat::VictoryPoints), 6);
	SetStat(Viewer, UDoEAttributeSet::GetVictoryPointsAttribute(), 9);
	TestEqual(TEXT("The viewer's own change shows at once"), Hud->GetShownStat(EDoEHudStat::VictoryPoints), 9);
	return true;
}

namespace
{
	/** Puts TileId into the Player's lowest empty Holding Area slot and publishes it, as an Acquire does. */
	void HoldTile(ADoEPlayerState* Player, FName TileId)
	{
		Player->GetMutableHoldingArea().Add(TileId, Player->GetRuleModifiers().HoldingAreaSlots);
		Player->PublishTerritoryAndHoldingArea();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEHudShowsOwnHoldingAreaTest, "DynastyOfEras.Presentation.Hud.ShowsAndFollowsTheViewersOwnHoldingArea",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEHudShowsOwnHoldingAreaTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Viewer = FDoEGameTestWorld::PlayerOf(Test.Controllers[0]);
	ADoEPlayerState* Other = FDoEGameTestWorld::PlayerOf(Test.Controllers[1]);
	HoldTile(Viewer, TEXT("Farm"));

	const UDoEHudWidget* Hud = MakeHudFor(Test.Controllers[0]);
	TestEqual(TEXT("The Holding Area shows its three slots"), Hud->GetShownHoldingAreaSlotCount(), 3);
	TestEqual(TEXT("Slot 1 shows the viewer's tile"), Hud->GetShownHoldingAreaTile(1), FName(TEXT("Farm")));
	TestEqual(TEXT("Slot 2 is empty"), Hud->GetShownHoldingAreaTile(2), FName());

	HoldTile(Other, TEXT("Shrine"));
	TestEqual(TEXT("Another Player's tile does not show"), Hud->GetShownHoldingAreaTile(2), FName());
	HoldTile(Viewer, TEXT("Shrine"));
	TestEqual(TEXT("The viewer's new tile shows at once"), Hud->GetShownHoldingAreaTile(2), FName(TEXT("Shrine")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEHudHoldingSlotClickTest, "DynastyOfEras.Presentation.Hud.ReportsHoldingAreaSlotClicks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEHudHoldingSlotClickTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	UDoEHudWidget* Hud = MakeHudFor(Test.Controllers[0]);
	TArray<int32> Clicked;
	Hud->OnHoldingAreaSlotPicked.AddLambda([&Clicked](int32 Slot) { Clicked.Add(Slot); });

	Hud->ClickHoldingAreaSlot(2);
	Hud->ClickHoldingAreaSlot(3);
	Hud->ClickHoldingAreaSlot(4);
	TestEqual(TEXT("Each click on a slot is reported with its number; a slot the Holding Area lacks is not"), Clicked, TArray<int32>{ 2, 3 });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEHudTurnTimerTest, "DynastyOfEras.Presentation.Hud.ShowsTheSecondsLeftInTheTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEHudTurnTimerTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->ActionTimeLimitSeconds = 30.f;
	const UDoEHudWidget* Hud = MakeHudFor(Test.Controllers[0]);
	TestEqual(TEXT("No turn runs before the game starts"), Hud->GetShownTurnSeconds(), 0);

	Test.StartGame();
	TestEqual(TEXT("A new turn shows its whole time"), Hud->GetShownTurnSeconds(), 30);
	Test.World->TimeSeconds += 12.5f;
	TestEqual(TEXT("Time passing counts down, rounding up"), Hud->GetShownTurnSeconds(), 18);
	const UDoEHudWidget* WaitingHud = MakeHudFor(Test.ControllerOf(Test.Waiting()));
	TestEqual(TEXT("The waiting Player sees the same time"), WaitingHud->GetShownTurnSeconds(), 18);
	Test.World->TimeSeconds += 100.f;
	TestEqual(TEXT("Past the deadline it shows 0"), Hud->GetShownTurnSeconds(), 0);

	Test.PlayToGameEnd();
	TestEqual(TEXT("No turn runs once the game is over"), Hud->GetShownTurnSeconds(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEHudLateJoinTest, "DynastyOfEras.Presentation.Hud.ShowsCurrentValuesWhenPutUpMidGame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEHudLateJoinTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	const float PopulationBefore = FDoEGameTestWorld::Attribute(First, UDoEAttributeSet::GetPopulationAttribute());
	Test.GrowActive();
	HoldTile(First, TEXT("Farm"));
	const float PopulationAfter = FDoEGameTestWorld::Attribute(First, UDoEAttributeSet::GetPopulationAttribute());
	TestTrue(TEXT("The Grow changed the Population"), PopulationAfter > PopulationBefore);

	// Put up only now, as for a player who joins or comes back mid-game.
	const UDoEHudWidget* Hud = MakeHudFor(Test.ControllerOf(First));
	TestEqual(TEXT("The Population after the Grow shows"), Hud->GetShownStat(EDoEHudStat::Population), FMath::RoundToInt32(PopulationAfter));
	TestEqual(TEXT("The held tile shows"), Hud->GetShownHoldingAreaTile(1), FName(TEXT("Farm")));
	TestTrue(TEXT("The running turn's time shows"), Hud->GetShownTurnSeconds() > 0);
	return true;
}

namespace
{
	bool HudTextHasHangul(const FString& Text)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEHudKoreanTextTest, "DynastyOfEras.Presentation.Hud.WritesItsValuesInKoreanFromStringTable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEHudKoreanTextTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->ActionTimeLimitSeconds = 30.f;
	Test.StartGame();
	ADoEPlayerState* Viewer = FDoEGameTestWorld::PlayerOf(Test.Controllers[0]);
	SetStat(Viewer, UDoEAttributeSet::GetVictoryPointsAttribute(), 17);
	HoldTile(Viewer, TEXT("Farm"));
	const UDoEHudWidget* Hud = MakeHudFor(Test.Controllers[0]);

	const FString Points = Hud->GetStatText(EDoEHudStat::VictoryPoints).ToString();
	TestTrue(TEXT("Victory Points are written in Korean"), HudTextHasHangul(Points));
	TestTrue(TEXT("with their value"), Points.Contains(TEXT("17")));
	TestNotEqual(TEXT("Each value has its own label"), Hud->GetStatText(EDoEHudStat::Food).ToString().Replace(TEXT("0"), TEXT("")),
		Hud->GetStatText(EDoEHudStat::Gold).ToString().Replace(TEXT("0"), TEXT("")));
	const FString Held = Hud->GetHoldingAreaSlotText(1).ToString();
	const FString Empty = Hud->GetHoldingAreaSlotText(2).ToString();
	TestTrue(TEXT("A held tile is written in Korean, with its tile"), HudTextHasHangul(Held) && Held.Contains(TEXT("Farm")));
	TestTrue(TEXT("An empty slot is written in Korean"), HudTextHasHangul(Empty));
	const FString Timer = Hud->GetTurnTimerText().ToString();
	TestTrue(TEXT("The timer is written in Korean, with its seconds"), HudTextHasHangul(Timer) && Timer.Contains(TEXT("30")));

	FName TableId;
	FTextKey Key;
	TestTrue(TEXT("The text comes from a String Table"), FTextInspector::GetTableIdAndKey(UDoEHudWidget::GetStatFormat(EDoEHudStat::Gold), TableId, Key));
	TestNotNull(TEXT("That String Table is registered"), FStringTableRegistry::Get().FindStringTable(TableId).Get());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEHudTileNameTest, "DynastyOfEras.Presentation.Hud.NamesHeldTilesByTheirDisplayName",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEHudTileNameTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	// The test world registers no authority GameMode, so the HUD finds tile definitions as a client does: the project's
	// own content through the Asset Manager.
	const UDoETileDefinition* Farm = DoE::Presentation::FindTileDefinition(Test.World, TEXT("DA_Tile_Farm"));
	if (!TestNotNull(TEXT("The project's Farm is found"), Farm) || !TestFalse(TEXT("and has a name"), Farm->DisplayName.IsEmpty()))
	{
		return false;
	}
	ADoEPlayerState* Viewer = FDoEGameTestWorld::PlayerOf(Test.Controllers[0]);
	HoldTile(Viewer, TEXT("DA_Tile_Farm"));
	HoldTile(Viewer, TEXT("NoSuchTile"));
	const UDoEHudWidget* Hud = MakeHudFor(Test.Controllers[0]);

	const FString Held = Hud->GetHoldingAreaSlotText(1).ToString();
	TestTrue(TEXT("A held tile shows its DisplayName"), Held.Contains(Farm->DisplayName.ToString()));
	TestFalse(TEXT("not its id"), Held.Contains(TEXT("DA_Tile_Farm")));
	TestTrue(TEXT("A tile with no definition shows its id"), Hud->GetHoldingAreaSlotText(2).ToString().Contains(TEXT("NoSuchTile")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEHudChosenSlotTest, "DynastyOfEras.Presentation.Hud.ColorsTheChosenHoldingAreaSlot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEHudChosenSlotTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Viewer = FDoEGameTestWorld::PlayerOf(Test.Controllers[0]);
	UDoEHudWidget* Hud = MakeHudFor(Test.Controllers[0]);
	const FLinearColor Plain = Hud->GetHoldingAreaSlotColor(1);
	TestEqual(TEXT("No slot is chosen at first"), Hud->GetChosenHoldingAreaSlot(), 0);
	TestEqual(TEXT("so every slot looks alike"), Hud->GetHoldingAreaSlotColor(2), Plain);

	Hud->SetChosenHoldingAreaSlot(2);
	TestEqual(TEXT("The chosen slot is kept"), Hud->GetChosenHoldingAreaSlot(), 2);
	TestNotEqual(TEXT("and drawn in another color"), Hud->GetHoldingAreaSlotColor(2), Plain);
	TestEqual(TEXT("Another slot is not"), Hud->GetHoldingAreaSlotColor(1), Plain);

	HoldTile(Viewer, TEXT("Farm"));
	TestNotEqual(TEXT("A Holding Area change keeps the chosen slot's color"), Hud->GetHoldingAreaSlotColor(2), Plain);
	Hud->SetChosenHoldingAreaSlot(0);
	TestEqual(TEXT("0 clears the choice"), Hud->GetHoldingAreaSlotColor(2), Plain);
	return true;
}

#endif
