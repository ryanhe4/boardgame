#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Engine/LocalPlayer.h"
#include "GAS/DoEActionEffects.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoESellKindWidget.h"
#include "Rules/DoEWares.h"

using DoE::Rules::FWare;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	bool SellKindPanelHasHangul(const FString& Text)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoESellKindWidgetTest, "DynastyOfEras.Presentation.SellKindWidget.ShowsTheKindStepWhileTwoKindsMatch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoESellKindWidgetTest::RunTest(const FString& Parameters)
{
	const FWare Ware3A{ TEXT("Ware3A"), 3 };
	const FWare Ware3B{ TEXT("Ware3B"), 3 };
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
	ADoEPlayerController* Controller = Test.ControllerOf(Player);
	ULocalPlayer* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
	Controller->Player = LocalPlayer;
	LocalPlayer->PlayerController = Controller;
	UDoESellKindWidget* Widget = CreateWidget<UDoESellKindWidget>(Controller, UDoESellKindWidget::StaticClass());
	if (!TestNotNull(TEXT("The panel is made"), Widget))
	{
		return false;
	}
	UDoEActionComposer* Composer = Controller->GetActionComposer();
	Widget->SetActionComposer(Composer);

	Player->GetMutableStockpile() = DoE::Rules::FStockpile();
	Player->GetMutableStockpile().Take({ Ware3A, Ware3A, Ware3B });
	Player->PublishPlayerMirrors();
	DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 3);
	Composer->ChooseDie(1);
	TestFalse(TEXT("The panel is hidden before Sell"), Widget->IsKindShown());

	Composer->ChooseAction(EDoEComposedAction::Sell);
	if (!TestTrue(TEXT("The panel shows while two kinds match the die"), Widget->IsKindShown()))
	{
		return false;
	}
	TestTrue(TEXT("Its title is written in Korean"), SellKindPanelHasHangul(Widget->GetShownTitle().ToString()));
	if (!TestEqual(TEXT("A button for each matching kind"), Widget->GetShownChoiceCount(), 2))
	{
		return false;
	}
	TestTrue(TEXT("A button says what the kind gains, in Korean"), SellKindPanelHasHangul(Widget->GetShownChoiceLabel(0).ToString()));
	TestFalse(TEXT("Confirm is off"), Widget->IsConfirmEnabled());
	TestEqual(TEXT("The reason line asks for a kind"), Widget->GetShownReason().ToString(),
		UDoEActionComposer::GetBlockText(EDoEComposerBlock::SoldWareKindNotChosen).ToString());

	Widget->ClickChoice(1);
	TestEqual(TEXT("The click chooses that kind"), Composer->GetChosenSoldWareKind(), Ware3B.Type);
	TestTrue(TEXT("Its button stands out"), Widget->IsChoiceShownChosen(1));
	TestFalse(TEXT("The other does not"), Widget->IsChoiceShownChosen(0));
	TestTrue(TEXT("Confirm is on"), Widget->IsConfirmEnabled());

	Composer->Back();
	TestTrue(TEXT("Back drops the kind"), Composer->GetChosenSoldWareKind().IsNone());
	Composer->Back();
	TestFalse(TEXT("Back past Sell hides the panel"), Widget->IsKindShown());
	return true;
}

#endif
