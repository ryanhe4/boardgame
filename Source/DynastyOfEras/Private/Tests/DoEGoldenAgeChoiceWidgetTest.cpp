#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Engine/LocalPlayer.h"
#include "Internationalization/StringTableRegistry.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoEGoldenAgeChoiceWidget.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	bool GoldenAgePanelHasHangul(const FString& Text)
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

	bool GoldenAgePanelIsFromStringTable(const FText& Text)
	{
		FName TableId;
		FTextKey Key;
		return FTextInspector::GetTableIdAndKey(Text, TableId, Key) && FStringTableRegistry::Get().FindStringTable(TableId).IsValid();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGoldenAgeChoiceWidgetTest, "DynastyOfEras.Presentation.GoldenAgeChoiceWidget.ShowsTheChoiceWhileOneWaits",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGoldenAgeChoiceWidgetTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	ADoEPlayerController* Controller = Test.ControllerOf(Player);
	ULocalPlayer* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
	Controller->Player = LocalPlayer;
	LocalPlayer->PlayerController = Controller;
	UDoEGoldenAgeChoiceWidget* Widget = CreateWidget<UDoEGoldenAgeChoiceWidget>(Controller, UDoEGoldenAgeChoiceWidget::StaticClass());
	if (!TestNotNull(TEXT("The panel is made"), Widget))
	{
		return false;
	}
	UDoEActionComposer* Composer = Controller->GetActionComposer();
	Widget->SetActionComposer(Composer);
	TestFalse(TEXT("The panel is hidden while no Golden Age waits"), Widget->IsChoiceShown());

	FDoEGameTestWorld::RollGoldenAge(Player);
	TestTrue(TEXT("The panel shows once a Golden Age waits"), Widget->IsChoiceShown());
	TestTrue(TEXT("The title is written in Korean"), GoldenAgePanelHasHangul(Widget->GetShownTitle().ToString()));
	TestTrue(TEXT("The title comes from a String Table"), GoldenAgePanelIsFromStringTable(Widget->GetShownTitle()));
	TestTrue(TEXT("The timeout notice is written in Korean"), GoldenAgePanelHasHangul(Widget->GetShownTimeoutNotice().ToString()));
	TestTrue(TEXT("The timeout notice comes from a String Table"), GoldenAgePanelIsFromStringTable(Widget->GetShownTimeoutNotice()));
	TestTrue(TEXT("Gold is on"), Widget->IsChoiceEnabled(EDoEGoldenAgeChoice::Gold));
	TestTrue(TEXT("A Bonus Lap is on"), Widget->IsChoiceEnabled(EDoEGoldenAgeChoice::BonusLap));
	TestEqual(TEXT("The reason line asks for a choice"), Widget->GetShownReason().ToString(),
		UDoEActionComposer::GetBlockText(EDoEComposerBlock::NoChoiceMade).ToString());

	TestTrue(TEXT("The Gold label is written in Korean"),
		GoldenAgePanelHasHangul(UDoEGoldenAgeChoiceWidget::GetChoiceLabel(EDoEGoldenAgeChoice::Gold).ToString()));
	TestTrue(TEXT("The Gold label's pattern comes from a String Table"),
		GoldenAgePanelIsFromStringTable(UDoEGoldenAgeChoiceWidget::GetGoldenAgeText(TEXT("Choice.Gold"))));
	const FText BonusLapLabel = UDoEGoldenAgeChoiceWidget::GetChoiceLabel(EDoEGoldenAgeChoice::BonusLap);
	TestTrue(TEXT("The Bonus Lap label is written in Korean"), GoldenAgePanelHasHangul(BonusLapLabel.ToString()));
	TestTrue(TEXT("The Bonus Lap label comes from a String Table"), GoldenAgePanelIsFromStringTable(BonusLapLabel));
	TestTrue(TEXT("The Gold label says how much Gold"), UDoEGoldenAgeChoiceWidget::GetChoiceLabel(EDoEGoldenAgeChoice::Gold).ToString().Contains(TEXT("2")));

	Composer->ChooseGoldenAge(EDoEGoldenAgeChoice::Gold);
	TestEqual(TEXT("With a choice made the reason line is empty"), Widget->GetShownReason().ToString(), FString());
	Composer->Confirm();
	TestFalse(TEXT("Once claimed, the panel hides"), Widget->IsChoiceShown());
	return true;
}

#endif
