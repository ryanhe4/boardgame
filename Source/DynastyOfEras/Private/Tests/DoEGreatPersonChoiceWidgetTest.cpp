#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Data/DoEGameRulesDefinition.h"
#include "DoEGameTestWorld.h"
#include "Engine/LocalPlayer.h"
#include "GAS/DoEActionEffects.h"
#include "Internationalization/StringTableRegistry.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoEGreatPersonChoiceWidget.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	bool GreatPersonPanelHasHangul(const FString& Text)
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

	bool GreatPersonPanelIsFromStringTable(const FText& Text)
	{
		FName TableId;
		FTextKey Key;
		return FTextInspector::GetTableIdAndKey(Text, TableId, Key) && FStringTableRegistry::Get().FindStringTable(TableId).IsValid();
	}

	/** The active Player completes a city at a corner of the Territory with a Build. */
	bool GreatPersonPanelCompleteCity(const FDoEGameTestWorld& Test, const UDoETileDefinition* Village)
	{
		ADoEPlayerState* Player = Test.Active();
		const UDoETileDefinition* Farm = Test.GameMode->Eras[0]->MarketTiles[0].Tile;
		FDoEGameTestWorld::Place(Player, Village, FHex(3, 0));
		FDoEGameTestWorld::Place(Player, Farm, FHex(2, 0));
		FDoEGameTestWorld::Place(Player, Farm, FHex(2, 1));
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 1);
		Player->GetMutableHoldingArea().Add(Farm->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
		FDoEActionTargetData Build = FDoEGameTestWorld::Die(1);
		Build.HoldingAreaSlot = 1;
		Build.SetTargetHex(FHex(3, -1));
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle()).IsActivated();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonChoiceWidgetTest, "DynastyOfEras.Presentation.GreatPersonChoiceWidget.ShowsTheChoiceWhileOneWaits",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonChoiceWidgetTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Village = Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
	UDoETileDefinition* Scholar = Test.AddGreatPerson(TEXT("Scholar"));
	Scholar->DisplayName = FText::FromString(TEXT("Hypatia"));
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	ADoEPlayerController* Controller = Test.ControllerOf(Player);
	ULocalPlayer* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
	Controller->Player = LocalPlayer;
	LocalPlayer->PlayerController = Controller;
	UDoEGreatPersonChoiceWidget* Widget = CreateWidget<UDoEGreatPersonChoiceWidget>(Controller, UDoEGreatPersonChoiceWidget::StaticClass());
	if (!TestNotNull(TEXT("The panel is made"), Widget))
	{
		return false;
	}
	UDoEActionComposer* Composer = Controller->GetActionComposer();
	Widget->SetActionComposer(Composer);
	TestFalse(TEXT("The panel is hidden while no Great Person waits"), Widget->IsChoiceShown());

	if (!TestTrue(TEXT("The Build completes a city"), GreatPersonPanelCompleteCity(Test, Village)))
	{
		return false;
	}
	TestTrue(TEXT("The panel shows once a Great Person waits"), Widget->IsChoiceShown());
	const FString Title = Widget->GetShownTitle().ToString();
	TestTrue(TEXT("The title names the Great Person"), Title.Contains(TEXT("Hypatia")));
	TestTrue(TEXT("The title is written in Korean"), GreatPersonPanelHasHangul(Title));
	TestTrue(TEXT("The timeout notice is written in Korean"), GreatPersonPanelHasHangul(Widget->GetShownTimeoutNotice().ToString()));
	TestTrue(TEXT("The timeout notice comes from a String Table"), GreatPersonPanelIsFromStringTable(Widget->GetShownTimeoutNotice()));
	TestTrue(TEXT("Gold is on"), Widget->IsChoiceEnabled(EDoEGreatPersonChoice::Gold));
	TestTrue(TEXT("Population is on"), Widget->IsChoiceEnabled(EDoEGreatPersonChoice::Population));
	TestFalse(TEXT("Pantheon is off for a Great Person without a Passive"), Widget->IsChoiceEnabled(EDoEGreatPersonChoice::Pantheon));
	TestEqual(TEXT("And says why"), Widget->GetShownChoiceReason(EDoEGreatPersonChoice::Pantheon).ToString(),
		UDoEActionComposer::GetRejectionText(EDoEActionRejection::GreatPersonChoiceNotAllowed).ToString());
	TestEqual(TEXT("The reason line asks for a choice"), Widget->GetShownReason().ToString(),
		UDoEActionComposer::GetBlockText(EDoEComposerBlock::NoChoiceMade).ToString());

	const EDoEGreatPersonChoice Choices[] = { EDoEGreatPersonChoice::Gold, EDoEGreatPersonChoice::Population,
		EDoEGreatPersonChoice::Pantheon, EDoEGreatPersonChoice::UseNow };
	for (const EDoEGreatPersonChoice Choice : Choices)
	{
		const FText Label = UDoEGreatPersonChoiceWidget::GetChoiceLabel(Choice);
		TestTrue(TEXT("Each choice's label is written in Korean"), GreatPersonPanelHasHangul(Label.ToString()));
		TestTrue(TEXT("Each choice's label comes from a String Table"), GreatPersonPanelIsFromStringTable(Label));
	}

	Composer->ChooseGreatPerson(EDoEGreatPersonChoice::Gold);
	Composer->Confirm();
	TestFalse(TEXT("Once chosen and the turn passes, the panel hides"), Widget->IsChoiceShown());
	return true;
}

#endif
