#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"
#include "Presentation/DoEActionComposer.h"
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
	UDoEActionComposer* StartWithLimitedSell(FDoEGameTestWorld& Test, TConstArrayView<FWare> Wares)
	{
		UDoETileDefinition* Granary = Test.AddTile(TEXT("Granary"), EDoETileCategory::Building);
		Granary->LimitedSells = 1;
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
	TestEqual(TEXT("The task is the limited Sell"), Composer->GetTask(), EDoEComposerTask::LimitedSell);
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
	TestTrue(TEXT("Declining is on"), Composer->GetDeclineFreeActionOption().bEnabled);
	TestTrue(TEXT("The decline is sent"), Composer->DeclineFreeAction());
	TestEqual(TEXT("The Ware stays"), Player->GetStockpile().CountOfKind(LimitedSellComposerWare3A.Type), 1);
	TestFalse(TEXT("and the turn passed"), Test.Active() == Player);
	return true;
}

#endif
