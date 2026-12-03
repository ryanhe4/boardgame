#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Engine/LocalPlayer.h"
#include "GAS/DoEActionEffects.h"
#include "Presentation/DoEActionDiceWidget.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** Makes Controller a local player's, puts up its Action Dice panel and ties the panel to its action composer. */
	UDoEActionDiceWidget* PurchaseWidgetFor(ADoEPlayerController* Controller)
	{
		FDoEGameTestWorld::MakeLocal(Controller);
		UDoEActionDiceWidget* Widget = CreateWidget<UDoEActionDiceWidget>(Controller, UDoEActionDiceWidget::StaticClass());
		Widget->SetActionComposer(Controller->GetActionComposer());
		return Widget;
	}

	void PurchaseWidgetGiveGold(ADoEPlayerState* Player, int32 Gold)
	{
		DoE::Rules::FPlayerStock Change;
		Change.Resources.Gold = Gold;
		DoE::GAS::ApplyStockChange(*Player->GetAbilitySystemComponent(), Change);
	}

	float PurchaseWidgetGoldOf(const ADoEPlayerState* Player)
	{
		return FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetGoldAttribute());
	}

	/** Fills every Holding Area slot of the Player with a Farm and publishes it. */
	void PurchaseWidgetFillHoldingArea(ADoEPlayerState* Player)
	{
		const int32 Slots = Player->GetRuleModifiers().HoldingAreaSlots;
		for (int32 Slot = 1; Slot <= Slots; ++Slot)
		{
			Player->GetMutableHoldingArea().Add(TEXT("Farm"), Slots);
		}
		Player->PublishPlayerMirrors();
	}

	FString PurchaseWidgetRejectionText(EDoEActionRejection Rejection)
	{
		return UDoEActionComposer::GetRejectionText(Rejection).ToString();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPurchaseWidgetOnOffTest, "DynastyOfEras.Presentation.ActionDiceWidget.Purchase.OnlyWhileAPurchaseIsOpen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPurchaseWidgetOnOffTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	ADoEPlayerState* Other = Test.Waiting();
	const UDoEActionDiceWidget* Widget = PurchaseWidgetFor(Test.ControllerOf(Player));
	const UDoEActionDiceWidget* OtherWidget = PurchaseWidgetFor(Test.ControllerOf(Other));

	TestEqual(TEXT("Every Player starts with 1 Gold"), PurchaseWidgetGoldOf(Player), 1.f);
	TestFalse(TEXT("With too little Gold, Purchase is off"), Widget->IsPurchaseShownEnabled());
	TestEqual(TEXT("And the panel says why"), Widget->GetShownPurchaseReason().ToString(),
		PurchaseWidgetRejectionText(EDoEActionRejection::CannotAfford));
	TestTrue(TEXT("The actions reason lines name it too"), Widget->GetShownActionsReason().ToString().Contains(
		PurchaseWidgetRejectionText(EDoEActionRejection::CannotAfford)));

	PurchaseWidgetGiveGold(Player, 1);
	PurchaseWidgetGiveGold(Other, 5);
	TestTrue(TEXT("With 2 Gold, on the Player's turn, Purchase turns on with no die chosen"), Widget->IsPurchaseShownEnabled());
	TestTrue(TEXT("An on button gives no reason"), Widget->GetShownPurchaseReason().IsEmpty());
	TestFalse(TEXT("Off turn, Purchase is off however much Gold"), OtherWidget->IsPurchaseShownEnabled());

	UDoEActionComposer* Composer = Widget->GetActionComposer();
	TestTrue(TEXT("Purchase is chosen"), Composer->ChooseAction(EDoEComposedAction::Purchase));
	TestTrue(TEXT("It is a choice on the Market board"), Composer->IsChoosingOnMarketBoard());
	const FDoEComposerOption NoTile = Composer->GetConfirmOption();
	TestEqual(TEXT("Confirm waits for a Black Market tile"), NoTile.Block, EDoEComposerBlock::NoBlackMarketTileChosen);
	const FDoEComposerOption Missing = Composer->GetBlackMarketTileOption(TEXT("Farm"));
	TestEqual(TEXT("A tile the Black Market does not hold is off"), Missing.Rejection, EDoEActionRejection::TileNotInBlackMarket);
	TestFalse(TEXT("Choosing it is refused"), Composer->ChooseBlackMarketTile(TEXT("Farm")));
	TestTrue(TEXT("A Black Market tile is chosen"), Composer->ChooseBlackMarketTile(TEXT("Shrine")));
	TestEqual(TEXT("It is the chosen tile"), Composer->GetChosenMarketTile(), FName(TEXT("Shrine")));
	TestTrue(TEXT("Confirm is on"), Composer->GetConfirmOption().bEnabled);
	TestTrue(TEXT("The Purchase is sent"), Composer->Confirm());

	TestEqual(TEXT("The Purchase went through: 2 Gold paid"), PurchaseWidgetGoldOf(Player), 0.f);
	TestTrue(TEXT("The tile is held"), Player->GetHoldingAreaSlots().Contains(FName(TEXT("Shrine"))));
	TestFalse(TEXT("The composer no longer waits"), Composer->IsAwaitingResult());
	TestEqual(TEXT("The Purchase is done with"), Composer->GetChosenAction(), EDoEComposedAction::None);
	PurchaseWidgetGiveGold(Player, 5);
	TestFalse(TEXT("A second Purchase this Round is off"), Widget->IsPurchaseShownEnabled());
	TestEqual(TEXT("Because the Player already Purchased"), Widget->GetShownPurchaseReason().ToString(),
		PurchaseWidgetRejectionText(EDoEActionRejection::AlreadyPurchasedThisRound));

	TestTrue(TEXT("The turn goes on with an Action Die"), Composer->ChooseDie(1));
	TestTrue(TEXT("Grow is chosen"), Composer->ChooseAction(EDoEComposedAction::Grow));
	TestTrue(TEXT("Grow is sent"), Composer->Confirm());
	TestTrue(TEXT("The action ends the turn"), Test.Active() == Other);
	TestTrue(TEXT("Now the other Player can Purchase"), OtherWidget->IsPurchaseShownEnabled());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPurchaseWidgetDiscardTest, "DynastyOfEras.Presentation.ActionDiceWidget.Purchase.AsksForADiscardSlotWhenTheHoldingAreaIsFull",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPurchaseWidgetDiscardTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const UDoEActionDiceWidget* Widget = PurchaseWidgetFor(Test.ControllerOf(Player));
	UDoEActionComposer* Composer = Widget->GetActionComposer();
	PurchaseWidgetGiveGold(Player, 1);
	PurchaseWidgetFillHoldingArea(Player);
	const int32 Slots = Player->GetRuleModifiers().HoldingAreaSlots;

	TestTrue(TEXT("A full Holding Area leaves Purchase on"), Widget->IsPurchaseShownEnabled());
	Composer->ChooseAction(EDoEComposedAction::Purchase);
	TestEqual(TEXT("A slot is not chosen before the tile"), Composer->GetHoldingAreaSlotOption(1).Block, EDoEComposerBlock::NoBlackMarketTileChosen);
	TestTrue(TEXT("The tile is chosen"), Composer->ChooseBlackMarketTile(TEXT("Shrine")));
	TestEqual(TEXT("Confirm waits for a slot to discard"), Composer->GetConfirmOption().Block, EDoEComposerBlock::NoDiscardSlotChosen);
	TestEqual(TEXT("The panel says so"), Widget->GetShownReason().ToString(),
		UDoEActionComposer::GetBlockText(EDoEComposerBlock::NoDiscardSlotChosen).ToString());
	TestFalse(TEXT("A slot the Holding Area does not have is refused"), Composer->ChooseHoldingAreaSlot(Slots + 1));
	TestEqual(TEXT("And its reason is shown"), Widget->GetShownReason().ToString(), PurchaseWidgetRejectionText(EDoEActionRejection::InvalidDiscardSlot));
	TestTrue(TEXT("Slot 1 is chosen to discard"), Composer->ChooseHoldingAreaSlot(1));
	TestTrue(TEXT("Confirm is on"), Composer->GetConfirmOption().bEnabled);

	Composer->Back();
	TestEqual(TEXT("Back drops the slot first"), Composer->GetChosenHoldingAreaSlot(), 0);
	TestEqual(TEXT("And keeps the tile"), Composer->GetChosenMarketTile(), FName(TEXT("Shrine")));
	Composer->ChooseHoldingAreaSlot(1);
	TestTrue(TEXT("The Purchase is sent"), Composer->Confirm());

	const TArray<FName> Held = Player->GetHoldingAreaSlots();
	TestTrue(TEXT("The Shrine came in"), Held.Contains(FName(TEXT("Shrine"))));
	TestEqual(TEXT("One Farm was discarded"), Held.FilterByPredicate([](FName Id) { return Id == TEXT("Farm"); }).Num(), Slots - 1);
	TestTrue(TEXT("The turn is still the Player's"), Test.Active() == Player);
	TestTrue(TEXT("The Action Dice are on again"), Composer->GetDieOption(1).bEnabled);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPurchaseWidgetRefusedTest, "DynastyOfEras.Presentation.ActionDiceWidget.Purchase.ShowsTheServersReason",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPurchaseWidgetRefusedTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	ADoEPlayerController* Controller = Test.ControllerOf(Player);
	const UDoEActionDiceWidget* Widget = PurchaseWidgetFor(Controller);
	UDoEActionComposer* Composer = Widget->GetActionComposer();
	PurchaseWidgetGiveGold(Player, 1);
	// The Gold is spent between the click and the server's judgement, as a late replication would have it.
	Composer->SetRequestSender([Controller, Player](FGameplayTag EventTag, const FGameplayAbilityTargetDataHandle& TargetData)
	{
		PurchaseWidgetGiveGold(Player, -2);
		Controller->ServerRequestAction(EventTag, TargetData);
	});
	Composer->ChooseAction(EDoEComposedAction::Purchase);
	Composer->ChooseBlackMarketTile(TEXT("Shrine"));
	TestTrue(TEXT("The Purchase is sent"), Composer->Confirm());

	TestFalse(TEXT("The refusal came back"), Composer->IsAwaitingResult());
	TestEqual(TEXT("The panel shows the server's reason"), Widget->GetShownReason().ToString(),
		PurchaseWidgetRejectionText(EDoEActionRejection::CannotAfford));
	TestEqual(TEXT("The selection stays for another try"), Composer->GetChosenMarketTile(), FName(TEXT("Shrine")));
	TestEqual(TEXT("The Black Market still holds the tile"), Test.GameState->GetBlackMarket().Num(), 8);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPurchaseWidgetFreeActionTest, "DynastyOfEras.Presentation.ActionDiceWidget.Purchase.OpenDuringAFreeAction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPurchaseWidgetFreeActionTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoETileDefinition* Village = Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
	Village->FreeActions = 1;
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const UDoEActionDiceWidget* Widget = PurchaseWidgetFor(Test.ControllerOf(Player));
	UDoEActionComposer* Composer = Widget->GetActionComposer();

	// Build the Village with Action Die 1 (set to 1) three hexes from the Capital, next to a Farm: one Free Action.
	FDoEGameTestWorld::Place(Player, Test.GameMode->Eras[0]->MarketTiles[0].Tile, FHex(2, 0));
	DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 1);
	Player->GetMutableHoldingArea().Add(Village->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
	Player->PublishPlayerMirrors();
	FDoEActionTargetData Build = FDoEGameTestWorld::Die(1);
	Build.HoldingAreaSlot = 1;
	Build.SetTargetHex(FHex(3, 0));
	Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle());
	if (!TestEqual(TEXT("A Free Action is the task"), Composer->GetTask(), EDoEComposerTask::FreeAction))
	{
		return false;
	}
	PurchaseWidgetGiveGold(Player, 1);

	TestTrue(TEXT("Purchase is on with no Free Action value chosen"), Widget->IsPurchaseShownEnabled());
	Composer->ChooseAction(EDoEComposedAction::Purchase);
	Composer->ChooseBlackMarketTile(TEXT("Shrine"));
	TestTrue(TEXT("The Purchase is sent"), Composer->Confirm());
	TestTrue(TEXT("The Purchase went through"), Player->HasPurchasedThisRound());
	TestEqual(TEXT("It spent no Free Action"), Test.GameState->GetProgress().FreeActions, 1);
	TestEqual(TEXT("The Free Action is still the task"), Composer->GetTask(), EDoEComposerTask::FreeAction);
	TestEqual(TEXT("The Purchase is done with"), Composer->GetChosenAction(), EDoEComposedAction::None);
	return true;
}

#endif
