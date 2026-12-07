#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/Button.h"
#include "DoEGameTestWorld.h"
#include "Engine/LocalPlayer.h"
#include "GAS/DoEActionEffects.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoEActionDiceWidget.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** Forests next to the Capital. */
	const FHex ChopComposerNearForests[] = { FHex(0, 1), FHex(1, -1) };
	/** A Forest next to no tile. */
	const FHex ChopComposerFarForest(0, -3);

	/** Makes the near and far Forests Forest in the test Territory map, which is otherwise all Plains. Call before StartGame. */
	void ChopComposerPlantForests(const FDoEGameTestWorld& Test)
	{
		for (FDoEMapHex& Hex : Test.GameMode->TerritoryMap->Hexes)
		{
			const FHex At(Hex.Q, Hex.R);
			if (At == ChopComposerFarForest || At == ChopComposerNearForests[0] || At == ChopComposerNearForests[1])
			{
				Hex.Terrain = EDoETerrain::Forest;
			}
		}
	}

	int32 ChopComposerNumberOf(const ADoEPlayerState* Player, const FHex& Hex)
	{
		return Player->GetTerritory()->GetChopNumber(Hex).Get(0);
	}

	/** Takes any Golden Age as Gold and gives Action Die 1 the value Die1. */
	void ChopComposerSetUp(ADoEPlayerState* Player, int32 Die1)
	{
		FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, Die1);
	}

	/** A die value that is the Chop number of neither near Forest. */
	int32 ChopComposerNoNumber(const ADoEPlayerState* Player)
	{
		for (int32 Value = 1; Value <= 6; ++Value)
		{
			if (Value != ChopComposerNumberOf(Player, ChopComposerNearForests[0]) && Value != ChopComposerNumberOf(Player, ChopComposerNearForests[1]))
			{
				return Value;
			}
		}
		return 0;
	}

	TSet<FIntPoint> ChopComposerHexSet(TConstArrayView<FIntPoint> Hexes)
	{
		return TSet<FIntPoint>(Hexes);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEChopComposerHighlightTest, "DynastyOfEras.Presentation.ActionComposer.Chop.HighlightsTheChoppableForests",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEChopComposerHighlightTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ChopComposerPlantForests(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
	const int32 Number = ChopComposerNumberOf(Player, ChopComposerNearForests[0]);
	ChopComposerSetUp(Player, Number);

	// Every near Forest with this number, and no other hex: the far Forest touches no tile.
	TSet<FIntPoint> Expected;
	for (const FHex& Forest : ChopComposerNearForests)
	{
		if (ChopComposerNumberOf(Player, Forest) == Number)
		{
			Expected.Add(FIntPoint(Forest.Q, Forest.R));
		}
	}

	TestTrue(TEXT("Action Die 1 is chosen"), Composer->ChooseDie(1));
	TestTrue(TEXT("Chop is on with a near Forest of the die's number"), Composer->GetActionOption(EDoEComposedAction::Chop).bEnabled);
	TestTrue(TEXT("No hex is highlighted before Chop is chosen"), Composer->GetHighlightedHexes().IsEmpty());
	TestTrue(TEXT("Chop is chosen"), Composer->ChooseAction(EDoEComposedAction::Chop));
	const TSet<FIntPoint> Highlighted = ChopComposerHexSet(Composer->GetHighlightedHexes());
	TestTrue(TEXT("The near Forests of the die's number are highlighted, and only they"), Highlighted.Num() == Expected.Num() && Highlighted.Includes(Expected));

	TestEqual(TEXT("Confirm waits for a hex"), Composer->GetConfirmOption().Block, EDoEComposerBlock::NoHexChosen);
	TestFalse(TEXT("The far Forest cannot be chosen"), Composer->ChooseHex(ChopComposerFarForest.Q, ChopComposerFarForest.R));
	TestEqual(TEXT("because it touches no tile"), Composer->GetHexOption(ChopComposerFarForest.Q, ChopComposerFarForest.R).Rejection,
		EDoEActionRejection::ForestNotNextToTile);
	TestEqual(TEXT("A Plains hex is off as no Forest"), Composer->GetHexOption(-1, 0).Rejection, EDoEActionRejection::NotForest);

	const FHex Target = ChopComposerNearForests[0];
	TestTrue(TEXT("A highlighted Forest is chosen"), Composer->ChooseHex(Target.Q, Target.R));
	TestTrue(TEXT("Confirm is on"), Composer->GetConfirmOption().bEnabled);
	const int32 MaterialsBefore = FMath::RoundToInt32(FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetMaterialsAttribute()));
	TestTrue(TEXT("The Chop is sent"), Composer->Confirm());
	TestEqual(TEXT("The server gives 2 Materials"),
		FMath::RoundToInt32(FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetMaterialsAttribute())), MaterialsBefore + 2);
	TestEqual(TEXT("and clears the Forest"), Player->GetTerritory()->GetTerrain(Target), TOptional<DoE::Rules::ETerrain>(DoE::Rules::ETerrain::Plains));
	TestTrue(TEXT("The highlight is gone with the choice"), Composer->GetHighlightedHexes().IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEChopComposerOffTest, "DynastyOfEras.Presentation.ActionComposer.Chop.IsOffWithNoChoppableForest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEChopComposerOffTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ChopComposerPlantForests(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
	ChopComposerSetUp(Player, ChopComposerNoNumber(Player));

	Composer->ChooseDie(1);
	const FDoEComposerOption Off = Composer->GetActionOption(EDoEComposedAction::Chop);
	TestFalse(TEXT("Chop is off with no near Forest of the die's number"), Off.bEnabled);
	TestEqual(TEXT("because no Forest can be Chopped"), Off.Block, EDoEComposerBlock::NoChoppableHex);
	TestFalse(TEXT("The reason has text"), UDoEActionComposer::GetOptionReasonText(Off).IsEmpty());
	TestFalse(TEXT("Chop cannot be chosen"), Composer->ChooseAction(EDoEComposedAction::Chop));
	TestTrue(TEXT("Its reason is listed with the actions"),
		Composer->GetActionsReasonText().ToString().Contains(UDoEActionComposer::GetOptionReasonText(Off).ToString()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEChopComposerFreeActionTest, "DynastyOfEras.Presentation.ActionComposer.Chop.OffForAFreeAction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEChopComposerFreeActionTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ChopComposerPlantForests(Test);
	UDoETileDefinition* Village = Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
	Village->FreeActions = 1;
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
	ChopComposerSetUp(Player, 1);

	// A Settlement three hexes from the Capital, next to a Farm with Tile Value 1, earns one Free Action.
	FDoEGameTestWorld::Place(Player, Test.GameMode->Eras[0]->MarketTiles[0].Tile, FHex(2, 0));
	Player->GetMutableHoldingArea().Add(Village->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
	Player->PublishPlayerMirrors();
	FDoEActionTargetData Build = FDoEGameTestWorld::Die(1);
	Build.HoldingAreaSlot = 1;
	Build.SetTargetHex(FHex(3, 0));
	if (!TestTrue(TEXT("The Village earns a Free Action"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle()).IsActivated()
		&& Composer->GetTask() == EDoEComposerTask::PendingAction))
	{
		return false;
	}
	Composer->ChooseFreeActionValue(ChopComposerNumberOf(Player, ChopComposerNearForests[0]));
	const FDoEComposerOption Off = Composer->GetActionOption(EDoEComposedAction::Chop);
	TestFalse(TEXT("Chop is off for a Free Action, even with a Forest of the value"), Off.bEnabled);
	TestEqual(TEXT("because a Free Action cannot Chop"), Off.Rejection, EDoEActionRejection::NoChopAsFreeAction);
	TestFalse(TEXT("Chop cannot be chosen"), Composer->ChooseAction(EDoEComposedAction::Chop));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEChopDiceWidgetButtonTest, "DynastyOfEras.Presentation.ActionDiceWidget.HasAChopButtonThatFollowsTheComposer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEChopDiceWidgetButtonTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ChopComposerPlantForests(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	ADoEPlayerController* Controller = Test.ControllerOf(Player);
	FDoEGameTestWorld::MakeLocal(Controller);
	UDoEActionDiceWidget* Widget = CreateWidget<UDoEActionDiceWidget>(Controller, UDoEActionDiceWidget::StaticClass());
	UDoEActionComposer* Composer = Controller->GetActionComposer();
	Widget->SetActionComposer(Composer);

	const FObjectProperty* Property = FindFProperty<FObjectProperty>(UDoEActionDiceWidget::StaticClass(), TEXT("ChopButton"));
	const UButton* ChopButton = Property ? Cast<UButton>(Property->GetObjectPropertyValue_InContainer(Widget)) : nullptr;
	if (!TestNotNull(TEXT("The panel has a Chop button"), ChopButton))
	{
		return false;
	}
	ChopComposerSetUp(Player, ChopComposerNoNumber(Player));
	Composer->ChooseDie(1);
	TestFalse(TEXT("It is off with no Forest to Chop"), ChopButton->GetIsEnabled());
	TestFalse(TEXT("and says why"), ChopButton->GetToolTipText().IsEmpty());

	Composer->Cancel();
	ChopComposerSetUp(Player, ChopComposerNumberOf(Player, ChopComposerNearForests[0]));
	Composer->ChooseDie(1);
	TestTrue(TEXT("It is on with a Forest of the die's number"), ChopButton->GetIsEnabled());
	return true;
}

#endif
