#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Engine/LocalPlayer.h"
#include "GAS/DoEActionEffects.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoEActionDiceWidget.h"
#include "Rules/DoEActions.h"
#include "DoERulesTestUtils.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	DoE::Rules::FPlayerStock DieAdjustStockOf(const ADoEPlayerState* Player)
	{
		return DoE::GAS::GetStock(*Player->GetAbilitySystemComponent());
	}

	/** Gives the Player exactly Population, and Action Die DieIndex the value Value. */
	void DieAdjustSetUp(ADoEPlayerState* Player, int32 DieIndex, int32 Value, int32 Population)
	{
		UAbilitySystemComponent& Asc = *Player->GetAbilitySystemComponent();
		DoE::GAS::SetActionDie(Asc, DieIndex, Value);
		DoE::Rules::FPlayerStock Change;
		Change.Population = Population - DieAdjustStockOf(Player).Population;
		DoE::GAS::ApplyStockChange(Asc, Change);
	}

	bool DieAdjustHasHangul(const FString& Text)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEDieAdjustComposerLimitsTest, "DynastyOfEras.Presentation.ActionComposer.DieAdjust.WrapsUpToThreeStepsPaidInPopulation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEDieAdjustComposerLimitsTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	ADoEPlayerState* Second = Test.Waiting();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(First));
	UDoEActionComposer* OtherComposer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Second));
	DieAdjustSetUp(First, 1, 6, 2);
	DieAdjustSetUp(First, 2, 1, 2);

	TestEqual(TEXT("Off turn, adjusting is off"), OtherComposer->GetDieAdjustOption(1).Block, EDoEComposerBlock::NoInput);
	TestEqual(TEXT("Before a die is chosen, adjusting is off"), Composer->GetDieAdjustOption(1).Block, EDoEComposerBlock::NoDieChosen);
	TestFalse(TEXT("And refused"), Composer->AdjustDie(1));

	Composer->ChooseDie(1);
	TestEqual(TEXT("The chosen die shows its rolled value"), Composer->GetActionValue(), 6);
	TestEqual(TEXT("Nothing is paid yet"), Composer->GetDieAdjustmentCost(), 0);
	TestTrue(TEXT("+1 is on"), Composer->GetDieAdjustOption(1).bEnabled);
	TestTrue(TEXT("+1 is taken"), Composer->AdjustDie(1));
	TestEqual(TEXT("6 + 1 wraps to 1"), Composer->GetActionValue(), 1);
	TestEqual(TEXT("The rolled value stays 6"), Composer->GetChosenDieRolledValue(), 6);
	TestEqual(TEXT("One step"), Composer->GetDieSteps(), 1);
	TestEqual(TEXT("It costs 1 Population"), Composer->GetDieAdjustmentCost(), 1);
	TestTrue(TEXT("+1 again"), Composer->AdjustDie(1));
	TestEqual(TEXT("Now 2"), Composer->GetActionValue(), 2);
	TestEqual(TEXT("For 2 Population"), Composer->GetDieAdjustmentCost(), 2);

	const FDoEComposerOption Poor = Composer->GetDieAdjustOption(1);
	TestFalse(TEXT("A third step needs more Population than the 2 held"), Poor.bEnabled);
	TestEqual(TEXT("Because it cannot be paid"), Poor.Rejection, EDoEActionRejection::CannotAfford);
	TestFalse(TEXT("UI shows why"), UDoEActionComposer::GetOptionReasonText(Poor).IsEmpty());
	TestFalse(TEXT("It is refused"), Composer->AdjustDie(1));
	TestTrue(TEXT("Going back down costs less, so -1 is on"), Composer->GetDieAdjustOption(-1).bEnabled);

	DieAdjustSetUp(First, 1, 6, 5);
	TestTrue(TEXT("With more Population a third step is taken"), Composer->AdjustDie(1));
	TestEqual(TEXT("Now 3"), Composer->GetActionValue(), 3);
	const FDoEComposerOption Fourth = Composer->GetDieAdjustOption(1);
	TestFalse(TEXT("A fourth step is off"), Fourth.bEnabled);
	TestEqual(TEXT("Because 3 steps is the most"), Fourth.Rejection, EDoEActionRejection::InvalidDieAdjustment);
	TestFalse(TEXT("It is refused"), Composer->AdjustDie(1));

	for (int32 Step = 0; Step < 4; ++Step)
	{
		TestTrue(TEXT("-1 is taken"), Composer->AdjustDie(-1));
	}
	TestEqual(TEXT("Down one step from 6"), Composer->GetActionValue(), 5);
	TestEqual(TEXT("A step down costs Population too"), Composer->GetDieAdjustmentCost(), 1);
	TestFalse(TEXT("A step of 2 is no step"), Composer->AdjustDie(2));

	Composer->ChooseDie(2);
	TestEqual(TEXT("Choosing another die drops the adjustment"), Composer->GetDieSteps(), 0);
	TestTrue(TEXT("-1 on a 1"), Composer->AdjustDie(-1));
	TestEqual(TEXT("1 - 1 wraps to 6"), Composer->GetActionValue(), 6);
	Composer->Back();
	TestEqual(TEXT("Dropping the die drops the adjustment"), Composer->GetDieSteps(), 0);
	TestEqual(TEXT("And there is no value"), Composer->GetActionValue(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEDieAdjustComposerAcquireTest, "DynastyOfEras.Presentation.ActionComposer.DieAdjust.AcquiresFromTheAdjustedSector",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEDieAdjustComposerAcquireTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(First));
	DieAdjustSetUp(First, 1, 3, 5);
	const int32 TilesBefore = Test.GameState->GetMarketSector(4).Num();

	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Acquire);
	TestEqual(TEXT("Sector 3 is highlighted for a 3"), Composer->GetHighlightedMarketSectors(), TArray<int32>{ 3 });
	TestTrue(TEXT("A tile of Sector 3 is chosen"), Composer->ChooseMarketTile(3, TEXT("Farm")));
	TestTrue(TEXT("The die is adjusted up"), Composer->AdjustDie(1));
	TestEqual(TEXT("Sector 4 is highlighted instead"), Composer->GetHighlightedMarketSectors(), TArray<int32>{ 4 });
	TestEqual(TEXT("The tile of Sector 3, out of reach now, is dropped"), Composer->GetChosenMarketSector(), 0);
	TestFalse(TEXT("A tile of Sector 3 is off"), Composer->GetMarketTileOption(3, TEXT("Farm")).bEnabled);
	TestTrue(TEXT("A tile of Sector 4 is chosen"), Composer->ChooseMarketTile(4, TEXT("Farm")));
	TestTrue(TEXT("Confirm is on"), Composer->GetConfirmOption().bEnabled);

	TestTrue(TEXT("The request is sent"), Composer->Confirm());
	TestEqual(TEXT("The server takes the tile from Sector 4"), Test.GameState->GetMarketSector(4).Num(), TilesBefore - 1);
	TestEqual(TEXT("Into the Holding Area"), First->GetHoldingArea().GetSlot(1), FName(TEXT("Farm")));
	TestEqual(TEXT("The step costs 1 Population"), DieAdjustStockOf(First).Population, 4);
	TestEqual(TEXT("The adjustment is cleared with the selection"), Composer->GetDieSteps(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEDieAdjustComposerBuildTest, "DynastyOfEras.Presentation.ActionComposer.DieAdjust.BuildsOnAHexOfTheAdjustedValue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEDieAdjustComposerBuildTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
	const UDoETileDefinition* Farm = Test.GameMode->Eras[0]->MarketTiles[0].Tile;
	Player->GetMutableHoldingArea().Add(Farm->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
	// A Farm of Tile Value 1 at (2, 0): with a 4 only the Capital's neighbors connect, with a 1 the Farm's do too.
	FDoEGameTestWorld::Place(Player, Farm, DoE::Rules::FHex(2, 0));
	Player->PublishPlayerMirrors();
	DieAdjustSetUp(Player, 1, 4, 5);
	auto BuildableWith = [&](int32 DieValue)
	{
		TSet<FIntPoint> Hexes;
		for (const DoE::Rules::FHex& Hex : DoE::Rules::FindBuildableHexes(*Player->GetTerritory(), Farm->ToTileSpec().GetValue(), DieValue,
			Player->GetRuleModifiers(), DoE::Test::NoTileSpec))
		{
			Hexes.Add(FIntPoint(Hex.Q, Hex.R));
		}
		return Hexes;
	};

	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Build);
	Composer->ChooseHoldingAreaSlot(1);
	TestFalse(TEXT("(3, 0) by the Farm is not highlighted for a 4"), Composer->GetHighlightedHexes().Contains(FIntPoint(3, 0)));
	TestTrue(TEXT("A hex by the Capital is chosen"), Composer->ChooseHex(-1, 0));
	for (int32 Step = 0; Step < 3; ++Step)
	{
		TestTrue(TEXT("The die is adjusted down"), Composer->AdjustDie(-1));
	}
	TestEqual(TEXT("4 - 3 is 1"), Composer->GetActionValue(), 1);
	const TSet<FIntPoint> Highlighted(Composer->GetHighlightedHexes());
	const TSet<FIntPoint> Buildable = BuildableWith(1);
	TestTrue(TEXT("The highlight is what FindBuildableHexes allows with a 1"), Highlighted.Num() == Buildable.Num() && Highlighted.Includes(Buildable));
	TestTrue(TEXT("(3, 0) by the Farm is highlighted for a 1"), Highlighted.Contains(FIntPoint(3, 0)));
	if (!Highlighted.Contains(FIntPoint(-1, 0)))
	{
		TestFalse(TEXT("A chosen hex the new value no longer reaches is dropped"), Composer->HasChosenHex());
	}

	TestTrue(TEXT("(3, 0) is chosen"), Composer->ChooseHex(3, 0));
	TestTrue(TEXT("The request is sent"), Composer->Confirm());
	const DoE::Rules::FPlacedTile* Built = Player->GetTerritory()->GetTile(DoE::Rules::FHex(3, 0));
	TestNotNull(TEXT("The server Builds the Farm on (3, 0)"), Built);
	TestEqual(TEXT("The 3 steps cost 3 Population"), DieAdjustStockOf(Player).Population, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEDieAdjustComposerTradeTest, "DynastyOfEras.Presentation.ActionComposer.DieAdjust.RaisesTheTradeLimit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEDieAdjustComposerTradeTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(First));
	DieAdjustSetUp(First, 1, 2, 5);
	DoE::Rules::FPlayerStock Food;
	Food.Resources.Food = 5;
	DoE::GAS::ApplyStockChange(*First->GetAbilitySystemComponent(), Food);
	const int32 FoodBefore = DieAdjustStockOf(First).Resources.Food;

	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Trade);
	Composer->IncreaseTradeGood(EDoETradeGood::Food);
	Composer->IncreaseTradeGood(EDoETradeGood::Food);
	TestEqual(TEXT("No third Food on a 2"), Composer->GetTradeIncreaseOption(EDoETradeGood::Food).Rejection, EDoEActionRejection::TradeExceedsActionDie);
	TestTrue(TEXT("The die is adjusted up"), Composer->AdjustDie(1));
	TestTrue(TEXT("A third Food fits a 3"), Composer->IncreaseTradeGood(EDoETradeGood::Food));
	TestTrue(TEXT("The request is sent"), Composer->Confirm());
	TestEqual(TEXT("The server takes 3 Food"), DieAdjustStockOf(First).Resources.Food, FoodBefore - 3);
	TestEqual(TEXT("And 1 Population"), DieAdjustStockOf(First).Population, 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEDieAdjustComposerGrowTest, "DynastyOfEras.Presentation.ActionComposer.DieAdjust.IsOffForGrow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEDieAdjustComposerGrowTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(First));
	DieAdjustSetUp(First, 1, 3, 5);

	Composer->ChooseDie(1);
	TestTrue(TEXT("The die is adjusted before an action"), Composer->AdjustDie(1));
	Composer->ChooseAction(EDoEComposedAction::Grow);
	TestEqual(TEXT("Grow ignores the value, so the adjustment is dropped"), Composer->GetDieSteps(), 0);
	TestEqual(TEXT("Adjusting is off for Grow"), Composer->GetDieAdjustOption(1).Rejection, EDoEActionRejection::InvalidDieAdjustment);
	TestTrue(TEXT("The Grow is sent"), Composer->Confirm());
	TestEqual(TEXT("No Population is paid; Grow gains its own"), DieAdjustStockOf(First).Population, 5 + DoE::Rules::GrowPopulation);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEDieAdjustWidgetTest, "DynastyOfEras.Presentation.ActionDiceWidget.ShowsTheDieAdjustment",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEDieAdjustWidgetTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	ADoEPlayerController* Controller = Test.ControllerOf(First);
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Controller);
	UDoEActionDiceWidget* Widget = CreateWidget<UDoEActionDiceWidget>(Controller, UDoEActionDiceWidget::StaticClass());
	Widget->SetActionComposer(Composer);
	DieAdjustSetUp(First, 1, 5, 5);

	TestTrue(TEXT("Nothing is shown before a die is chosen"), Widget->GetShownDieAdjustment().IsEmpty());
	Composer->ChooseDie(1);
	Composer->AdjustDie(1);
	Composer->AdjustDie(1);
	const FString Shown = Widget->GetShownDieAdjustment().ToString();
	TestTrue(TEXT("The adjusted value 1 (5 + 2, wrapped) is shown"), Shown.Contains(TEXT("1")));
	TestTrue(TEXT("The cost of 2 Population is shown"), Shown.Contains(TEXT("2")));
	TestTrue(TEXT("In Korean"), DieAdjustHasHangul(Shown));
	Composer->Cancel();
	TestTrue(TEXT("Cancelling clears it"), Widget->GetShownDieAdjustment().IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEDieAdjustComposerPassiveTest, "DynastyOfEras.Presentation.ActionComposer.DieAdjust.PassiveStepsAreFree",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEDieAdjustComposerPassiveTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	// Like a Quarry: Building a Development moves the die one step for free.
	UDoETileDefinition* Quarry = Test.AddTile(TEXT("ComposerQuarry"), EDoETileCategory::Building);
	Quarry->Passive.Kind = EDoEPassiveKind::DieAdjust;
	Quarry->Passive.BonusAction = EDoEBonusAction::Build;
	Quarry->Passive.Condition = EDoEPassiveCondition::TileCategory;
	Quarry->Passive.ConditionCategory = EDoETileCategory::Development;
	UDoETileDefinition* Farm = Test.AddTile(TEXT("ComposerFarm"), EDoETileCategory::Development);
	UDoETileDefinition* Temple = Test.AddTile(TEXT("ComposerTemple"), EDoETileCategory::Building);
	if (!TestTrue(TEXT("The game starts with a die-adjust Passive"), Test.StartGame()))
	{
		return false;
	}
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
	FDoEGameTestWorld::Place(Player, Quarry, DoE::Rules::FHex(-1, 0));
	const int32 Slots = Player->GetRuleModifiers().HoldingAreaSlots;
	Player->GetMutableHoldingArea().Add(Farm->GetTileId(), Slots);
	Player->GetMutableHoldingArea().Add(Temple->GetTileId(), Slots);
	Player->PublishPlayerMirrors();
	DieAdjustSetUp(Player, 1, 3, 0);
	DieAdjustSetUp(Player, 2, 5, 0);

	Composer->ChooseDie(1);
	TestTrue(TEXT("Build is chosen"), Composer->ChooseAction(EDoEComposedAction::Build));
	TestTrue(TEXT("Before the tile is chosen, a step the Quarry could make free is on without Population"), Composer->AdjustDie(1));
	TestEqual(TEXT("Counted as free for now"), Composer->GetDieAdjustmentCost(), 0);
	TestTrue(TEXT("The Farm is chosen"), Composer->ChooseHoldingAreaSlot(1));
	TestEqual(TEXT("Building a Development, the step is free"), Composer->GetDieAdjustmentCost(), 0);
	TestFalse(TEXT("A second step needs Population the Player lacks"), Composer->GetDieAdjustOption(1).bEnabled);
	TestTrue(TEXT("The Temple is chosen instead"), Composer->ChooseHoldingAreaSlot(2));
	TestEqual(TEXT("Building a Building, the step costs 1 Population"), Composer->GetDieAdjustmentCost(), 1);
	return true;
}

#endif
