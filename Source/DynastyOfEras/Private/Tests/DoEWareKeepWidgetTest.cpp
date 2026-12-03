#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Engine/LocalPlayer.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoEWareKeepWidget.h"
#include "Rules/DoEWares.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	bool WareKeepPanelHasHangul(const FString& Text)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEWareKeepWidgetTest, "DynastyOfEras.Presentation.WareKeepWidget.ShowsTheKeepStepWhileAShipOverflows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEWareKeepWidgetTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoETileDefinition* Ship = Test.AddTile(TEXT("Ship"), EDoETileCategory::Ship);
	Ship->AllowedTerrain = { EDoETerrain::River };
	const FIntPoint WareKeepRiverHex(1, 0);
	for (FDoEMapHex& Hex : Test.GameMode->TerritoryMap->Hexes)
	{
		if (Hex.Q == WareKeepRiverHex.X && Hex.R == WareKeepRiverHex.Y)
		{
			Hex.Terrain = EDoETerrain::River;
		}
	}
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
	ADoEPlayerController* Controller = Test.ControllerOf(Player);
	ULocalPlayer* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
	Controller->Player = LocalPlayer;
	LocalPlayer->PlayerController = Controller;
	UDoEWareKeepWidget* Widget = CreateWidget<UDoEWareKeepWidget>(Controller, UDoEWareKeepWidget::StaticClass());
	if (!TestNotNull(TEXT("The panel is made"), Widget))
	{
		return false;
	}
	UDoEActionComposer* Composer = Controller->GetActionComposer();
	Widget->SetActionComposer(Composer);

	const int32 Sector = Test.GameState->GetProgress().StorehousePlacedSector;
	const FDoEWare Ware = Test.GameState->GetStorehouseSector(Sector)[0];
	TArray<DoE::Rules::FWare> Others;
	for (int32 Number = 1; Number <= 6 && Others.Num() < 3; ++Number)
	{
		if (Number != Ware.Number)
		{
			Others.Add({ FName(*FString::Printf(TEXT("Ware%dA"), Number)), Number });
		}
	}
	Player->GetMutableStockpile().Take(Others);
	Player->GetMutableHoldingArea().Add(Ship->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
	Player->PublishPlayerMirrors();
	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Build);
	Composer->ChooseHoldingAreaSlot(1);
	Composer->ChooseHex(WareKeepRiverHex.X, WareKeepRiverHex.Y);
	TestFalse(TEXT("The panel is hidden before the Sector"), Widget->IsKeepShown());

	Composer->ChooseStorehouseSector(Sector);
	if (!TestTrue(TEXT("The panel shows once the Sector overflows the Stockpile"), Widget->IsKeepShown()))
	{
		return false;
	}
	TestTrue(TEXT("Its title is written in Korean"), WareKeepPanelHasHangul(Widget->GetShownTitle().ToString()));
	if (!TestEqual(TEXT("A button for each held and incoming type"), Widget->GetShownChoiceCount(), 4))
	{
		return false;
	}
	TestTrue(TEXT("The incoming type's button says it is incoming"), WareKeepPanelHasHangul(Widget->GetShownChoiceLabel(3).ToString()));
	TestFalse(TEXT("Confirm is off"), Widget->IsConfirmEnabled());
	TestEqual(TEXT("The reason line asks for three types"), Widget->GetShownReason().ToString(),
		UDoEActionComposer::GetBlockText(EDoEComposerBlock::KeptWareTypesNotChosen).ToString());
	TestTrue(TEXT("Nothing is shown dropped yet"), Widget->GetShownDropped().IsEmpty());

	Widget->ClickChoice(3);
	Widget->ClickChoice(0);
	Widget->ClickChoice(1);
	TestTrue(TEXT("The clicks keep those types"), Composer->GetKeptWareTypes() == TArray<FName>{ Ware.WareType, Others[0].Type, Others[1].Type });
	TestTrue(TEXT("A kept type's button stands out"), Widget->IsChoiceShownKept(3));
	TestFalse(TEXT("The other does not"), Widget->IsChoiceShownKept(2));
	TestTrue(TEXT("Confirm is on"), Widget->IsConfirmEnabled());
	TestTrue(TEXT("The dropped type is shown, in Korean"), WareKeepPanelHasHangul(Widget->GetShownDropped().ToString()));

	Composer->Back();
	TestTrue(TEXT("Back lets the kept types go"), Composer->GetKeptWareTypes().IsEmpty());
	Composer->Back();
	TestFalse(TEXT("Back past the Sector hides the panel"), Widget->IsKeepShown());
	return true;
}

#endif
