#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoEPendingActionWidget.h"
#include "Rules/DoEWares.h"

using DoE::Rules::FWare;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	const FWare LimitedSellComposerWare3A{ TEXT("Ware3A"), 3 };
	const FWare LimitedSellComposerWare5A{ TEXT("Ware5A"), 5 };

	/**
	 * Starts a two-Player game whose active Player holds these Wares and Builds a Building with a limited Sell, and returns
	 * that Player's composer; null if the Build left no limited Sell.
	 */
	UDoEActionComposer* StartWithLimitedSell(FDoEGameTestWorld& Test, TConstArrayView<FWare> Wares, int32 FreeActions = 0)
	{
		UDoETileDefinition* Granary = Test.AddTile(TEXT("Granary"), EDoETileCategory::Building);
		Granary->LimitedSells = 1;
		Granary->FreeActions = FreeActions;
		Test.StartGame();
		ADoEPlayerState* Player = Test.Active();
		UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
		Player->GetMutableStockpile() = DoE::Rules::FStockpile();
		Player->GetMutableStockpile().Take(Wares);
		Player->PublishPlayerMirrors();
		return Test.BuildNextToCapital(Granary).IsActivated() && Test.Active() == Player ? Composer : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedSellComposerConfirmTest, "DynastyOfEras.Presentation.ActionComposer.LimitedSell.ChoosesAnyHeldKindAndConfirms",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedSellComposerConfirmTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->GameRules->SellVictoryPointsTwoPlayers = 4;
	UDoEActionComposer* Composer = StartWithLimitedSell(Test, { LimitedSellComposerWare3A, LimitedSellComposerWare3A, LimitedSellComposerWare5A });
	if (!TestNotNull(TEXT("The Build leaves a limited Sell"), Composer))
	{
		return false;
	}
	ADoEPlayerState* Player = Test.Active();
	TestEqual(TEXT("The task is the limited Sell"), Composer->GetTask(), EDoEComposerTask::PendingAction);
	TestFalse(TEXT("No Action Die can be chosen"), Composer->GetDieOption(2).bEnabled);
	TestEqual(TEXT("Grow is off: the limited Sell pays only for a Sell"), Composer->GetActionOption(EDoEComposedAction::Grow).Rejection,
		EDoEActionRejection::NotALimitedAction);
	TestTrue(TEXT("Sell is on without a die"), Composer->GetActionOption(EDoEComposedAction::Sell).bEnabled);
	if (!TestTrue(TEXT("Sell is chosen"), Composer->ChooseAction(EDoEComposedAction::Sell)))
	{
		return false;
	}

	const TArray<FDoESellKindChoice> Choices = Composer->GetSoldWareKindChoices();
	if (!TestEqual(TEXT("Every held kind is listed, whatever its number"), Choices.Num(), 2))
	{
		return false;
	}
	TestEqual(TEXT("Ware3A first, as in the Stockpile"), Choices[0].WareType, LimitedSellComposerWare3A.Type);
	TestEqual(TEXT("worth 4 Victory Points for each of its two Wares"), Choices[0].VictoryPoints, 8);
	TestEqual(TEXT("Then Ware5A"), Choices[1].WareType, LimitedSellComposerWare5A.Type);
	TestTrue(TEXT("A kind to sell is asked"), Composer->NeedsSoldWareKind());
	TestEqual(TEXT("Confirm waits for it"), Composer->GetConfirmOption().Block, EDoEComposerBlock::SoldWareKindNotChosen);

	TestTrue(TEXT("Ware5A is chosen"), Composer->ChooseSoldWareKind(LimitedSellComposerWare5A.Type));
	const FDoESellPreview Preview = Composer->GetSellPreview();
	TestEqual(TEXT("Its one Ware is previewed"), Preview.Wares, 1);
	TestEqual(TEXT("for 4 Victory Points"), Preview.VictoryPoints, 4);
	TestEqual(TEXT("and 1 Gold"), Preview.Gold, 1);
	TestTrue(TEXT("Confirm is on"), Composer->GetConfirmOption().bEnabled);

	const DoE::Rules::FPlayerStock Before = DoE::GAS::GetStock(*Player->GetAbilitySystemComponent());
	TestTrue(TEXT("The limited Sell is sent"), Composer->Confirm());
	const DoE::Rules::FPlayerStock After = DoE::GAS::GetStock(*Player->GetAbilitySystemComponent());
	TestEqual(TEXT("The server gives the previewed Victory Points"), After.VictoryPoints, Before.VictoryPoints + Preview.VictoryPoints);
	TestEqual(TEXT("Ware5A is sold"), Player->GetStockpile().CountOfKind(LimitedSellComposerWare5A.Type), 0);
	TestEqual(TEXT("Ware3A stays"), Player->GetStockpile().CountOfKind(LimitedSellComposerWare3A.Type), 2);
	TestFalse(TEXT("Action Die 2 is still unused"), FDoEGameTestWorld::HasTag(Player, DoE::Tags::State_ActionDie_2_Used));
	TestFalse(TEXT("The turn passed"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedSellComposerDeclineTest, "DynastyOfEras.Presentation.ActionComposer.LimitedSell.DeclineDropsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedSellComposerDeclineTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoEActionComposer* Composer = StartWithLimitedSell(Test, { LimitedSellComposerWare3A });
	if (!TestNotNull(TEXT("The Build leaves a limited Sell"), Composer))
	{
		return false;
	}
	ADoEPlayerState* Player = Test.Active();
	TestTrue(TEXT("The one held kind is chosen for the Player once Sell is"), Composer->ChooseAction(EDoEComposedAction::Sell)
		&& Composer->GetChosenSoldWareKind() == LimitedSellComposerWare3A.Type);
	TestTrue(TEXT("Declining is on"), Composer->GetDeclinePendingActionOption().bEnabled);
	TestTrue(TEXT("The decline is sent"), Composer->DeclinePendingAction());
	TestEqual(TEXT("The Ware stays"), Player->GetStockpile().CountOfKind(LimitedSellComposerWare3A.Type), 1);
	TestFalse(TEXT("and the turn passed"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedSellPanelDeclineTest, "DynastyOfEras.Presentation.PendingActionWidget.DeclinesALimitedSell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedSellPanelDeclineTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoEActionComposer* Composer = StartWithLimitedSell(Test, { LimitedSellComposerWare3A });
	if (!TestNotNull(TEXT("The Build leaves a limited Sell"), Composer))
	{
		return false;
	}
	ADoEPlayerState* Player = Test.Active();
	UDoEPendingActionWidget* Panel = CreateWidget<UDoEPendingActionWidget>(Test.ControllerOf(Player), UDoEPendingActionWidget::StaticClass());
	if (!TestNotNull(TEXT("The pending action panel is made"), Panel))
	{
		return false;
	}
	Panel->SetActionComposer(Composer);
	TestTrue(TEXT("The panel shows while the limited Sell waits"), Panel->IsPanelShown());
	TestTrue(TEXT("Its Decline is on"), Panel->IsDeclineEnabled());
	Panel->ClickDecline();
	TestEqual(TEXT("The Ware stays"), Player->GetStockpile().CountOfKind(LimitedSellComposerWare3A.Type), 1);
	TestFalse(TEXT("The limited Sell is declined and the turn passed"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedSellBeforeFreeActionTest, "DynastyOfEras.Presentation.ActionComposer.LimitedSell.TakenBeforeAFreeActionGrantedFirst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedSellBeforeFreeActionTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoEActionComposer* Composer = StartWithLimitedSell(Test, { LimitedSellComposerWare3A }, 1);
	if (!TestNotNull(TEXT("The Build leaves a Free Action and a limited Sell"), Composer))
	{
		return false;
	}
	ADoEPlayerState* Player = Test.Active();
	const TArray<FDoEPendingAction>& Pending = Test.GameState->GetProgress().PendingActions;
	if (!TestEqual(TEXT("Two actions wait"), Pending.Num(), 2)
		|| !TestEqual(TEXT("The Free Action was granted first"), Pending[0].Kind, EDoEPendingActionKind::FreeAction))
	{
		return false;
	}
	TestEqual(TEXT("Both are offered, in the order granted"), Composer->GetPendingActionPlaces(), TArray<int32>{ 1, 2 });
	TestEqual(TEXT("The first one is current until the Player chooses"), Composer->GetCurrentPendingAction(), 1);
	if (!TestTrue(TEXT("The Player chooses the limited Sell first"), Composer->ChoosePendingAction(2)))
	{
		return false;
	}
	TestEqual(TEXT("Its action, Sell, is chosen with it"), Composer->GetChosenAction(), EDoEComposedAction::Sell);
	TestTrue(TEXT("Confirm is on with the one held kind"), Composer->GetConfirmOption().bEnabled);
	TestTrue(TEXT("The limited Sell is sent"), Composer->Confirm());
	TestEqual(TEXT("The Ware is sold"), Player->GetStockpile().CountOfKind(LimitedSellComposerWare3A.Type), 0);
	TestTrue(TEXT("The turn stays for the Free Action"), Test.Active() == Player);
	if (TestEqual(TEXT("Only the Free Action is left"), Pending.Num(), 1))
	{
		TestEqual(TEXT("which is a Free Action"), Pending[0].Kind, EDoEPendingActionKind::FreeAction);
	}
	TestTrue(TEXT("Its value can be chosen now"), Composer->GetFreeActionValueOption(3).bEnabled);
	return true;
}

#endif
