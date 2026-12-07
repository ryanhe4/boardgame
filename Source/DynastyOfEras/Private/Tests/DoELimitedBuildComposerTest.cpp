#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoELimitedActionWidget.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** Where the Builder goes: east of the Capital, with Tile Value 1. */
	const FHex LimitedComposerBuilderHex(1, 0);
	/** Touches only the Builder: an Action Die would need 6, 1 or 2 there. */
	const FHex LimitedComposerFarHex(2, 0);

	void LimitedComposerHold(ADoEPlayerState* Player, const UDoETileDefinition* Tile)
	{
		Player->GetMutableHoldingArea().Add(Tile->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
		Player->PublishPlayerMirrors();
	}

	/**
	 * The active Player, holding Builder and a Farm, Builds the Builder east of the Capital with Action Die 1 set to 1. The
	 * Farm is then in Holding Area slot 2. Returns whether the Build went through.
	 */
	bool LimitedComposerBuildBuilder(const FDoEGameTestWorld& Test, const UDoETileDefinition* Builder)
	{
		ADoEPlayerState* Player = Test.Active();
		FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
		LimitedComposerHold(Player, Builder);
		LimitedComposerHold(Player, Test.GameMode->Eras[0]->MarketTiles[0].Tile);
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 1);
		FDoEActionTargetData Build = FDoEGameTestWorld::Die(1);
		Build.HoldingAreaSlot = 1;
		Build.SetTargetHex(LimitedComposerBuilderHex);
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle()).IsActivated();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedBuildComposerTest, "DynastyOfEras.Presentation.ActionComposer.LimitedBuild.BuildsWithAChosenTileValue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedBuildComposerTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoETileDefinition* Builder = Test.AddTile(TEXT("Builder"), EDoETileCategory::Building);
	Builder->LimitedBuilds = 1;
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
	TestFalse(TEXT("Before a limited Build no Tile Value can be chosen"), Composer->ChooseTileValue(4));

	if (!TestTrue(TEXT("The Builder is Built"), LimitedComposerBuildBuilder(Test, Builder)))
	{
		return false;
	}
	TestEqual(TEXT("The limited Build waits beside the Action Dice"), Composer->GetLimitedActionPlaces(), TArray<int32>{ 1 });
	TestTrue(TEXT("The limited Build is taken up"), Composer->ChooseLimitedAction(1));
	TestEqual(TEXT("as a Build"), Composer->GetChosenAction(), EDoEComposedAction::Build);
	TestEqual(TEXT("Grow is off: a limited Build only Builds"), Composer->GetActionOption(EDoEComposedAction::Grow).Rejection,
		EDoEActionRejection::NotALimitedAction);
	TestTrue(TEXT("Build is on without a die"), Composer->GetActionOption(EDoEComposedAction::Build).bEnabled);

	TestTrue(TEXT("The Farm's slot is chosen"), Composer->ChooseHoldingAreaSlot(2));
	TestTrue(TEXT("A hex the Tile Value condition would refuse is highlighted"),
		Composer->GetHighlightedHexes().Contains(FIntPoint(LimitedComposerFarHex.Q, LimitedComposerFarHex.R)));
	TestFalse(TEXT("A hex touching none of the Player's tiles is not"), Composer->GetHighlightedHexes().Contains(FIntPoint(3, 0)));
	TestTrue(TEXT("The far hex is chosen"), Composer->ChooseHex(LimitedComposerFarHex.Q, LimitedComposerFarHex.R));
	TestEqual(TEXT("Confirm waits for a Tile Value"), Composer->GetConfirmOption().Block, EDoEComposerBlock::NoValueChosen);
	TestEqual(TEXT("Tile Value 7 is off as the server would refuse it"), Composer->GetTileValueOption(7).Rejection,
		EDoEActionRejection::InvalidTileValue);
	TestTrue(TEXT("Tile Value 5 is chosen"), Composer->ChooseTileValue(5));
	TestEqual(TEXT("It is the chosen Tile Value"), Composer->GetChosenTileValue(), 5);
	TestTrue(TEXT("Confirm is on"), Composer->GetConfirmOption().bEnabled);

	TestTrue(TEXT("The request is sent"), Composer->Confirm());
	const DoE::Rules::FPlacedTile* Built = Player->GetTerritory()->GetTile(LimitedComposerFarHex);
	if (TestNotNull(TEXT("The server Builds the Farm"), Built))
	{
		TestEqual(TEXT("With the chosen Tile Value"), Built->TileValue.Get(0), 5);
	}
	TestFalse(TEXT("Action Die 2 is still unused"), FDoEGameTestWorld::HasTag(Player, DoE::Tags::State_ActionDie_2_Used));
	TestEqual(TEXT("The Tile Value is cleared"), Composer->GetChosenTileValue(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedBuildPanelTest, "DynastyOfEras.Presentation.LimitedActionWidget.TakesALimitedBuildWithATileValue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedBuildPanelTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoETileDefinition* Builder = Test.AddTile(TEXT("Builder"), EDoETileCategory::Building);
	Builder->LimitedBuilds = 1;
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	ADoEPlayerController* Controller = Test.ControllerOf(Player);
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Controller);
	UDoELimitedActionWidget* Panel = CreateWidget<UDoELimitedActionWidget>(Controller, UDoELimitedActionWidget::StaticClass());
	if (!TestNotNull(TEXT("The panel is made"), Panel))
	{
		return false;
	}
	Panel->SetActionComposer(Composer);
	if (!TestTrue(TEXT("The Builder is Built"), LimitedComposerBuildBuilder(Test, Builder)))
	{
		return false;
	}

	TestTrue(TEXT("The panel shows the limited Build"), Panel->IsPanelShown());
	TestFalse(TEXT("No Tile Value is offered before it is taken up"), Panel->IsTileValueEnabled(3));
	Panel->ClickTake();
	TestEqual(TEXT("Take chooses the limited Build"), Composer->GetChosenLimitedAction(), 1);
	TestTrue(TEXT("Its Tile Value buttons are on"), Panel->IsTileValueEnabled(3));
	Panel->ClickTileValue(3);
	TestEqual(TEXT("Clicking 3 chooses Tile Value 3"), Composer->GetChosenTileValue(), 3);
	TestTrue(TEXT("Decline is on"), Panel->IsDeclineEnabled());
	Panel->ClickDecline();
	TestTrue(TEXT("The server discards it"), Test.GameState->GetProgress().PendingActions.IsEmpty());
	TestTrue(TEXT("The Farm stays held"), !Player->GetHoldingArea().GetSlot(2).IsNone());
	TestFalse(TEXT("The turn passed"), Test.Active() == Player);
	return true;
}

#endif
