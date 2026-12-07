#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoEActionDiceWidget.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** Gives the Player exactly Food Food, after taking any Golden Age rolled by chance as Gold. */
	void GrowComposerSetUp(ADoEPlayerState* Player, int32 Food)
	{
		FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
		UAbilitySystemComponent& Asc = *Player->GetAbilitySystemComponent();
		DoE::Rules::FPlayerStock Change;
		Change.Resources.Food = Food - DoE::GAS::GetStock(Asc).Resources.Food;
		DoE::GAS::ApplyStockChange(Asc, Change);
	}

	DoE::Rules::FPlayerStock GrowComposerStockOf(const ADoEPlayerState* Player)
	{
		return DoE::GAS::GetStock(*Player->GetAbilitySystemComponent());
	}

	bool GrowComposerHasHangul(const FString& Text)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGrowComposerFoodChoiceTest, "DynastyOfEras.Presentation.ActionComposer.LimitsGrowFoodByCapAndHoldings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGrowComposerFoodChoiceTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(First));
	GrowComposerSetUp(First, 1);

	const FDoEComposerOption BeforeGrow = Composer->GetGrowFoodOption(1);
	TestFalse(TEXT("No Food can be chosen before Grow is chosen"), BeforeGrow.bEnabled);
	TestEqual(TEXT("Because no action is chosen"), BeforeGrow.Block, EDoEComposerBlock::NoActionChosen);
	TestFalse(TEXT("Choosing Food is refused"), Composer->ChooseGrowFood(1));

	Composer->ChooseDie(1);
	TestTrue(TEXT("Grow is chosen"), Composer->ChooseAction(EDoEComposedAction::Grow));
	TestEqual(TEXT("No Food is spent unless chosen"), Composer->GetGrowFood(), 0);
	TestTrue(TEXT("Spending no Food is on"), Composer->GetGrowFoodOption(0).bEnabled);
	TestTrue(TEXT("Spending the 1 Food held is on"), Composer->GetGrowFoodOption(1).bEnabled);
	const FDoEComposerOption TwoFood = Composer->GetGrowFoodOption(2);
	TestFalse(TEXT("Spending 2 Food is off with 1 held"), TwoFood.bEnabled);
	TestEqual(TEXT("Because the Player holds too little"), TwoFood.Rejection, EDoEActionRejection::CannotAfford);
	TestTrue(TEXT("The reason is written in Korean"), GrowComposerHasHangul(UDoEActionComposer::GetOptionReasonText(TwoFood).ToString()));
	TestFalse(TEXT("Choosing 2 Food is refused"), Composer->ChooseGrowFood(2));

	GrowComposerSetUp(First, 5);
	const FDoEComposerOption ThreeFood = Composer->GetGrowFoodOption(3);
	TestFalse(TEXT("Spending 3 Food is off even when held"), ThreeFood.bEnabled);
	TestEqual(TEXT("Because a Grow spends at most 2"), ThreeFood.Rejection, EDoEActionRejection::InvalidGrowFood);
	TestTrue(TEXT("Its reason is written in Korean"), GrowComposerHasHangul(UDoEActionComposer::GetOptionReasonText(ThreeFood).ToString()));

	TestTrue(TEXT("2 Food are chosen"), Composer->ChooseGrowFood(2));
	TestEqual(TEXT("The choice is kept"), Composer->GetGrowFood(), 2);
	TestEqual(TEXT("The preview counts 1 more Population for each Food"), Composer->GetGrowPreview(), 4);
	TestTrue(TEXT("Confirm is on"), Composer->GetConfirmOption().bEnabled);

	GrowComposerSetUp(First, 1);
	const FDoEComposerOption Confirm = Composer->GetConfirmOption();
	TestFalse(TEXT("Confirm is off once the chosen Food is no longer held"), Confirm.bEnabled);
	TestEqual(TEXT("Because the Player holds too little"), Confirm.Rejection, EDoEActionRejection::CannotAfford);

	Composer->Back();
	TestEqual(TEXT("Dropping Grow drops its Food"), Composer->GetGrowFood(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGrowComposerConfirmTest, "DynastyOfEras.Presentation.ActionComposer.ConfirmsAGrowSpendingFoodAsPreviewed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGrowComposerConfirmTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(First));
	GrowComposerSetUp(First, 3);
	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Grow);
	Composer->ChooseGrowFood(1);
	const int32 Preview = Composer->GetGrowPreview();
	TestEqual(TEXT("1 Food previews 3 Population"), Preview, 3);

	const DoE::Rules::FPlayerStock Before = GrowComposerStockOf(First);
	TestTrue(TEXT("The Grow is sent"), Composer->Confirm());
	const DoE::Rules::FPlayerStock After = GrowComposerStockOf(First);
	TestEqual(TEXT("The server pays the Food"), After.Resources.Food, Before.Resources.Food - 1);
	TestEqual(TEXT("It gains the previewed Population"), After.Population, Before.Population + Preview);
	TestEqual(TEXT("The chosen Food is cleared"), Composer->GetGrowFood(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGrowComposerWidgetTest, "DynastyOfEras.Presentation.ActionDiceWidget.ShowsTheGrowFoodChoices",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGrowComposerWidgetTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	ADoEPlayerController* Controller = Test.ControllerOf(First);
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Controller);
	UDoEActionDiceWidget* Widget = CreateWidget<UDoEActionDiceWidget>(Controller, UDoEActionDiceWidget::StaticClass());
	Widget->SetActionComposer(Composer);
	GrowComposerSetUp(First, 1);

	TestFalse(TEXT("The Food choices are hidden until Grow is chosen"), Widget->AreGrowFoodChoicesShown());
	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Grow);
	TestTrue(TEXT("Choosing Grow shows them"), Widget->AreGrowFoodChoicesShown());
	TestTrue(TEXT("1 Food can be clicked"), Widget->IsGrowFoodChoiceEnabled(1));
	TestFalse(TEXT("2 Food cannot, with 1 held"), Widget->IsGrowFoodChoiceEnabled(2));
	Composer->ChooseGrowFood(1);
	TestTrue(TEXT("The preview shows the Population with the Food"), Widget->GetShownGrowPreview().ToString().Contains(TEXT("3")));
	Composer->Cancel();
	TestFalse(TEXT("Cancelling hides them again"), Widget->AreGrowFoodChoicesShown());
	return true;
}

#endif
