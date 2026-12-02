#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Engine/LocalPlayer.h"
#include "GAS/DoEActionEffects.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoEActionDiceWidget.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** Makes Controller the controller of a local player and returns its composer. */
	UDoEActionComposer* TradeComposerOf(ADoEPlayerController* Controller)
	{
		ULocalPlayer* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
		Controller->Player = LocalPlayer;
		LocalPlayer->PlayerController = Controller;
		return Controller->GetActionComposer();
	}

	/** Gives the Player exactly these goods, and Action Die 1 the value Die1. */
	void TradeComposerSetUp(ADoEPlayerState* Player, int32 Die1, int32 Food, int32 Materials, int32 Luxuries)
	{
		UAbilitySystemComponent& Asc = *Player->GetAbilitySystemComponent();
		DoE::GAS::SetActionDie(Asc, 1, Die1);
		const DoE::Rules::FPlayerStock Stock = DoE::GAS::GetStock(Asc);
		DoE::Rules::FPlayerStock Change;
		Change.Resources.Food = Food - Stock.Resources.Food;
		Change.Resources.Materials = Materials - Stock.Resources.Materials;
		Change.Resources.Luxuries = Luxuries - Stock.Resources.Luxuries;
		DoE::GAS::ApplyStockChange(Asc, Change);
	}

	DoE::Rules::FPlayerStock TradeComposerStockOf(const ADoEPlayerState* Player)
	{
		return DoE::GAS::GetStock(*Player->GetAbilitySystemComponent());
	}

	bool TradeComposerHasHangul(const FString& Text)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETradeComposerLimitsTest, "DynastyOfEras.Presentation.ActionComposer.LimitsTradeAmountsByDieAndHoldings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETradeComposerLimitsTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	UDoEActionComposer* Composer = TradeComposerOf(Test.ControllerOf(First));
	TradeComposerSetUp(First, 3, 2, 5, 0);

	TestFalse(TEXT("No amount can change before Trade is chosen"), Composer->IncreaseTradeGood(EDoETradeGood::Food));
	Composer->ChooseDie(1);
	TestTrue(TEXT("Trade is on with goods held"), Composer->GetActionOption(EDoEComposedAction::Trade).bEnabled);
	TestTrue(TEXT("Trade is chosen"), Composer->ChooseAction(EDoEComposedAction::Trade));

	const FDoEComposerOption NothingYet = Composer->GetConfirmOption();
	TestFalse(TEXT("Confirm is off with no goods chosen"), NothingYet.bEnabled);
	TestEqual(TEXT("Because nothing is traded"), NothingYet.Rejection, EDoEActionRejection::NothingToTrade);
	TestFalse(TEXT("Food cannot go below 0"), Composer->GetTradeDecreaseOption(EDoETradeGood::Food).bEnabled);

	TestTrue(TEXT("One Food"), Composer->IncreaseTradeGood(EDoETradeGood::Food));
	TestTrue(TEXT("Two Food"), Composer->IncreaseTradeGood(EDoETradeGood::Food));
	TestEqual(TEXT("Two Food are chosen"), Composer->GetTradeAmount(EDoETradeGood::Food), 2);
	const FDoEComposerOption MoreFood = Composer->GetTradeIncreaseOption(EDoETradeGood::Food);
	TestFalse(TEXT("No more Food than held"), MoreFood.bEnabled);
	TestEqual(TEXT("Because the Player holds no more"), MoreFood.Rejection, EDoEActionRejection::CannotAfford);
	TestFalse(TEXT("A third Food is refused"), Composer->IncreaseTradeGood(EDoETradeGood::Food));
	TestEqual(TEXT("Food stays at 2"), Composer->GetTradeAmount(EDoETradeGood::Food), 2);
	TestEqual(TEXT("No Luxuries held, so none can be traded"), Composer->GetTradeIncreaseOption(EDoETradeGood::Luxuries).Rejection,
		EDoEActionRejection::CannotAfford);

	TestTrue(TEXT("One Material"), Composer->IncreaseTradeGood(EDoETradeGood::Materials));
	const FDoEComposerOption MoreMaterials = Composer->GetTradeIncreaseOption(EDoETradeGood::Materials);
	TestFalse(TEXT("The total reached the die value"), MoreMaterials.bEnabled);
	TestEqual(TEXT("Because the total may not pass the die value"), MoreMaterials.Rejection, EDoEActionRejection::TradeExceedsActionDie);
	TestTrue(TEXT("The reason is written in Korean"),
		TradeComposerHasHangul(UDoEActionComposer::GetOptionReasonText(MoreMaterials).ToString()));
	TestTrue(TEXT("Confirm is on"), Composer->GetConfirmOption().bEnabled);

	TestTrue(TEXT("Food can go down"), Composer->GetTradeDecreaseOption(EDoETradeGood::Food).bEnabled);
	TestTrue(TEXT("One Food less"), Composer->DecreaseTradeGood(EDoETradeGood::Food));
	TestTrue(TEXT("Then Materials can go up again"), Composer->GetTradeIncreaseOption(EDoETradeGood::Materials).bEnabled);

	Composer->Back();
	TestEqual(TEXT("Dropping Trade drops its amounts"), Composer->GetTradeAmount(EDoETradeGood::Food), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETradeComposerConfirmTest, "DynastyOfEras.Presentation.ActionComposer.ConfirmsATradeAsPreviewed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETradeComposerConfirmTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	UDoEActionComposer* Composer = TradeComposerOf(Test.ControllerOf(First));
	TradeComposerSetUp(First, 4, 3, 0, 2);
	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Trade);
	Composer->IncreaseTradeGood(EDoETradeGood::Food);
	Composer->IncreaseTradeGood(EDoETradeGood::Luxuries);
	Composer->IncreaseTradeGood(EDoETradeGood::Luxuries);

	TestEqual(TEXT("Gold is taken unless chosen otherwise"), Composer->GetTradeFor(), EDoETradeFor::Gold);
	TestEqual(TEXT("3 goods preview 3 Gold"), Composer->GetTradePreview().Gold, 3);
	TestEqual(TEXT("And no Victory Points"), Composer->GetTradePreview().VictoryPoints, 0);
	TestTrue(TEXT("Victory Points are chosen"), Composer->ChooseTradeFor(EDoETradeFor::VictoryPoints));
	const FDoETradePreview Preview = Composer->GetTradePreview();
	TestEqual(TEXT("3 goods preview 3 Victory Points"), Preview.VictoryPoints, 3);
	TestEqual(TEXT("And no Gold"), Preview.Gold, 0);

	const DoE::Rules::FPlayerStock Before = TradeComposerStockOf(First);
	TestTrue(TEXT("The Trade is sent"), Composer->Confirm());
	const DoE::Rules::FPlayerStock After = TradeComposerStockOf(First);
	TestEqual(TEXT("The server pays the Food"), After.Resources.Food, Before.Resources.Food - 1);
	TestEqual(TEXT("And the Luxuries"), After.Resources.Luxuries, Before.Resources.Luxuries - 2);
	TestEqual(TEXT("It gains the previewed Victory Points"), After.VictoryPoints, Before.VictoryPoints + Preview.VictoryPoints);
	TestEqual(TEXT("And the previewed Gold"), After.Resources.Gold, Before.Resources.Gold + Preview.Gold);
	TestEqual(TEXT("The chosen die is cleared"), Composer->GetChosenDie(), 0);
	TestEqual(TEXT("The chosen action is cleared"), Composer->GetChosenAction(), EDoEComposedAction::None);
	TestEqual(TEXT("The chosen Luxuries are cleared"), Composer->GetTradeAmount(EDoETradeGood::Luxuries), 0);
	TestEqual(TEXT("Gold is taken again by default"), Composer->GetTradeFor(), EDoETradeFor::Gold);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETradeComposerNoGoodsTest, "DynastyOfEras.Presentation.ActionComposer.TurnsTradeOffWithoutGoods",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETradeComposerNoGoodsTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	UDoEActionComposer* Composer = TradeComposerOf(Test.ControllerOf(First));
	TradeComposerSetUp(First, 5, 0, 0, 0);
	Composer->ChooseDie(1);

	const FDoEComposerOption Trade = Composer->GetActionOption(EDoEComposedAction::Trade);
	TestFalse(TEXT("Trade is off without goods"), Trade.bEnabled);
	TestEqual(TEXT("Because there are no goods to trade"), Trade.Block, EDoEComposerBlock::NoGoodsToTrade);
	TestTrue(TEXT("The reason is written in Korean"), TradeComposerHasHangul(UDoEActionComposer::GetOptionReasonText(Trade).ToString()));
	TestFalse(TEXT("Choosing Trade is refused"), Composer->ChooseAction(EDoEComposedAction::Trade));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETradeComposerWidgetTest, "DynastyOfEras.Presentation.ActionDiceWidget.ShowsTheTradeChoices",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETradeComposerWidgetTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	ADoEPlayerController* Controller = Test.ControllerOf(First);
	UDoEActionComposer* Composer = TradeComposerOf(Controller);
	UDoEActionDiceWidget* Widget = CreateWidget<UDoEActionDiceWidget>(Controller, UDoEActionDiceWidget::StaticClass());
	Widget->SetActionComposer(Composer);
	TradeComposerSetUp(First, 6, 4, 0, 0);

	TestFalse(TEXT("The Trade choices are hidden until Trade is chosen"), Widget->AreTradeChoicesShown());
	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Trade);
	TestTrue(TEXT("Choosing Trade shows them"), Widget->AreTradeChoicesShown());
	Composer->IncreaseTradeGood(EDoETradeGood::Food);
	Composer->IncreaseTradeGood(EDoETradeGood::Food);
	TestTrue(TEXT("The Food amount is shown"), Widget->GetShownTradeAmountText(EDoETradeGood::Food).ToString().Contains(TEXT("2")));
	const FString Preview = Widget->GetShownTradePreview().ToString();
	TestTrue(TEXT("The preview shows what is gained"), Preview.Contains(TEXT("2")));
	TestTrue(TEXT("The preview is written in Korean"), TradeComposerHasHangul(Preview));
	Composer->Cancel();
	TestFalse(TEXT("Cancelling hides them again"), Widget->AreTradeChoicesShown());
	return true;
}

#endif
