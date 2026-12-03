#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Engine/LocalPlayer.h"
#include "GAS/DoEActionEffects.h"
#include "Presentation/DoEActionComposer.h"
#include "Rules/DoEWares.h"

using DoE::Rules::FHex;
using DoE::Rules::FWare;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	const FWare SellComposerWare3A{ TEXT("Ware3A"), 3 };
	const FWare SellComposerWare3B{ TEXT("Ware3B"), 3 };
	const FWare SellComposerWare5A{ TEXT("Ware5A"), 5 };

	/** Gives the Player exactly these Wares and Action Die 1 the value Die1, published as the server does. */
	void SellComposerSetUp(ADoEPlayerState* Player, TConstArrayView<FWare> Wares, int32 Die1)
	{
		FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
		Player->GetMutableStockpile() = DoE::Rules::FStockpile();
		Player->GetMutableStockpile().Take(Wares);
		Player->PublishTerritoryAndHoldingArea();
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, Die1);
	}

	DoE::Rules::FPlayerStock SellComposerStockOf(const ADoEPlayerState* Player)
	{
		return DoE::GAS::GetStock(*Player->GetAbilitySystemComponent());
	}

	bool SellComposerHasHangul(const FString& Text)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoESellComposerConfirmTest, "DynastyOfEras.Presentation.ActionComposer.Sell.ConfirmsASellAsPreviewed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoESellComposerConfirmTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->GameRules->SellVictoryPointsTwoPlayers = 4;
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(First));
	SellComposerSetUp(First, { SellComposerWare3A, SellComposerWare3A, SellComposerWare3B, SellComposerWare5A }, 3);

	TestEqual(TEXT("Sell waits for a die"), Composer->GetActionOption(EDoEComposedAction::Sell).Block, EDoEComposerBlock::NoDieChosen);
	Composer->ChooseDie(1);
	TestTrue(TEXT("Sell is on with Wares of the die's number"), Composer->GetActionOption(EDoEComposedAction::Sell).bEnabled);
	TestTrue(TEXT("Sell is chosen"), Composer->ChooseAction(EDoEComposedAction::Sell));
	const FDoESellPreview Preview = Composer->GetSellPreview();
	TestEqual(TEXT("Three Wares of number 3 are sold"), Preview.Wares, 3);
	TestEqual(TEXT("at 4 Victory Points each"), Preview.VictoryPoints, 12);
	TestEqual(TEXT("and 1 Gold"), Preview.Gold, 1);
	TestTrue(TEXT("Confirm is on"), Composer->GetConfirmOption().bEnabled);

	const DoE::Rules::FPlayerStock Before = SellComposerStockOf(First);
	TestTrue(TEXT("The Sell is sent"), Composer->Confirm());
	const DoE::Rules::FPlayerStock After = SellComposerStockOf(First);
	TestEqual(TEXT("The server gives the previewed Victory Points"), After.VictoryPoints, Before.VictoryPoints + Preview.VictoryPoints);
	TestEqual(TEXT("and the previewed Gold"), After.Resources.Gold, Before.Resources.Gold + Preview.Gold);
	TestEqual(TEXT("Only the number 5 Ware is left"), First->GetStockpile().CountNumbered(3) + First->GetStockpile().CountNumbered(5), 1);
	TestEqual(TEXT("The chosen action is cleared"), Composer->GetChosenAction(), EDoEComposedAction::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoESellComposerNoWaresTest, "DynastyOfEras.Presentation.ActionComposer.Sell.OffWithoutWaresOfTheNumber",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoESellComposerNoWaresTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(First));
	SellComposerSetUp(First, { SellComposerWare3A }, 2);
	DoE::Rules::FPlayerStock OnePopulation;
	OnePopulation.Population = 1;
	DoE::GAS::ApplyStockChange(*First->GetAbilitySystemComponent(), OnePopulation);

	Composer->ChooseDie(1);
	const FDoEComposerOption Off = Composer->GetActionOption(EDoEComposedAction::Sell);
	TestFalse(TEXT("Sell is off with no Ware of number 2"), Off.bEnabled);
	TestEqual(TEXT("because of the Sell rule"), Off.Rejection, EDoEActionRejection::NoWaresOfNumber);
	TestTrue(TEXT("The reason is written in Korean"), SellComposerHasHangul(UDoEActionComposer::GetOptionReasonText(Off).ToString()));
	TestFalse(TEXT("Sell cannot be chosen"), Composer->ChooseAction(EDoEComposedAction::Sell));
	TestTrue(TEXT("Its reason is listed with the actions"),
		Composer->GetActionsReasonText().ToString().Contains(UDoEActionComposer::GetOptionReasonText(Off).ToString()));

	TestTrue(TEXT("The die is raised to 3 with Population"), Composer->AdjustDie(1));
	TestTrue(TEXT("Then Sell is on"), Composer->GetActionOption(EDoEComposedAction::Sell).bEnabled);
	TestTrue(TEXT("and chosen"), Composer->ChooseAction(EDoEComposedAction::Sell));
	TestEqual(TEXT("The preview sells the number 3 Ware"), Composer->GetSellPreview().Wares, 1);
	TestTrue(TEXT("The adjusted Sell is sent"), Composer->Confirm());
	TestTrue(TEXT("The server sold it"), First->GetStockpile().GetSlot(1).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoESellComposerFreeActionTest, "DynastyOfEras.Presentation.ActionComposer.Sell.OffForAFreeAction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoESellComposerFreeActionTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoETileDefinition* Village = Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
	Village->FreeActions = 1;
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(First));
	SellComposerSetUp(First, { SellComposerWare3A }, 1);

	// A Settlement three hexes from the Capital, next to a Farm with Tile Value 1, earns one Free Action.
	FDoEGameTestWorld::Place(First, Test.GameMode->Eras[0]->MarketTiles[0].Tile, FHex(2, 0));
	First->GetMutableHoldingArea().Add(Village->GetTileId(), First->GetRuleModifiers().HoldingAreaSlots);
	First->PublishTerritoryAndHoldingArea();
	FDoEActionTargetData Build = FDoEGameTestWorld::Die(1);
	Build.HoldingAreaSlot = 1;
	Build.SetTargetHex(FHex(3, 0));
	if (!TestTrue(TEXT("The Village earns a Free Action"), First->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle()).IsActivated()
		&& Composer->GetTask() == EDoEComposerTask::FreeAction))
	{
		return false;
	}
	Composer->ChooseFreeActionValue(3);
	const FDoEComposerOption Off = Composer->GetActionOption(EDoEComposedAction::Sell);
	TestFalse(TEXT("Sell is off for a Free Action, even with a Ware of the value"), Off.bEnabled);
	TestEqual(TEXT("because a Free Action cannot Sell"), Off.Rejection, EDoEActionRejection::NoSellAsFreeAction);
	TestTrue(TEXT("The reason is written in Korean"), SellComposerHasHangul(UDoEActionComposer::GetOptionReasonText(Off).ToString()));
	TestFalse(TEXT("Sell cannot be chosen"), Composer->ChooseAction(EDoEComposedAction::Sell));
	TestEqual(TEXT("No preview"), Composer->GetSellPreview().Wares, 0);
	return true;
}

#endif
