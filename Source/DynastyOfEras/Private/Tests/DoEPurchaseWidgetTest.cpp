#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Engine/LocalPlayer.h"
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

	TestEqual(TEXT("Every Player starts with 1 Gold"), FDoEGameTestWorld::GoldOf(Player), 1.f);
	TestFalse(TEXT("With too little Gold, Purchase is off"), Widget->IsPurchaseShownEnabled());
	TestEqual(TEXT("And the panel says why"), Widget->GetShownPurchaseReason().ToString(),
		PurchaseWidgetRejectionText(EDoEActionRejection::CannotAfford));
	TestTrue(TEXT("The actions reason lines name it too"), Widget->GetShownActionsReason().ToString().Contains(
		PurchaseWidgetRejectionText(EDoEActionRejection::CannotAfford)));

	FDoEGameTestWorld::GiveGold(Player, 1);
	FDoEGameTestWorld::GiveGold(Other, 5);
	TestTrue(TEXT("With 2 Gold, on the Player's turn, Purchase turns on with no die chosen"), Widget->IsPurchaseShownEnabled());
	TestTrue(TEXT("An on button gives no reason"), Widget->GetShownPurchaseReason().IsEmpty());
	TestFalse(TEXT("Off turn, Purchase is off however much Gold"), OtherWidget->IsPurchaseShownEnabled());
	TestEqual(TEXT("And the other panel says it is not their turn"), OtherWidget->GetShownPurchaseReason().ToString(),
		PurchaseWidgetRejectionText(EDoEActionRejection::TurnNotActive));

	UDoEActionComposer* Composer = Widget->GetActionComposer();
	TestTrue(TEXT("An Action Die is chosen first"), Composer->ChooseDie(1));
	TestTrue(TEXT("Purchase is chosen"), Composer->ChooseAction(EDoEComposedAction::Purchase));
	TestTrue(TEXT("It is a choice on the Market board"), Composer->IsChoosingOnMarketBoard());
	const FDoEComposerOption NoTile = Composer->GetConfirmOption();
	TestEqual(TEXT("Confirm waits for a Black Market tile"), NoTile.Block, EDoEComposerBlock::NoBlackMarketTileChosen);
	const FDoEComposerOption Missing = Composer->GetBlackMarketTileOption(TEXT("Farm"));
	TestEqual(TEXT("A tile the Black Market does not hold is off"), Missing.Rejection, EDoEActionRejection::TileNotInBlackMarket);
	TestFalse(TEXT("Choosing it is refused"), Composer->ChooseBlackMarketTile(TEXT("Farm")));
	TestTrue(TEXT("A Black Market tile is chosen"), Composer->ChooseBlackMarketTile(TEXT("Shrine")));
	TestEqual(TEXT("It is the chosen Black Market tile"), Composer->GetChosenBlackMarketTile(), FName(TEXT("Shrine")));
	TestTrue(TEXT("No Market tile is chosen"), Composer->GetChosenMarketTile().IsNone());
	TestTrue(TEXT("Confirm is on"), Composer->GetConfirmOption().bEnabled);
	TestTrue(TEXT("The Purchase is sent"), Composer->Confirm());

	TestEqual(TEXT("The Purchase went through: 2 Gold paid"), FDoEGameTestWorld::GoldOf(Player), 0.f);
	TestTrue(TEXT("The tile is held"), Player->GetHoldingAreaSlots().Contains(FName(TEXT("Shrine"))));
	TestFalse(TEXT("The composer no longer waits"), Composer->IsAwaitingResult());
	TestEqual(TEXT("The Purchase is done with"), Composer->GetChosenAction(), EDoEComposedAction::None);
	TestEqual(TEXT("The Action Die chosen before it stays chosen"), Composer->GetChosenDie(), 1);
	FDoEGameTestWorld::GiveGold(Player, 5);
	TestFalse(TEXT("A second Purchase this Round is off"), Widget->IsPurchaseShownEnabled());
	TestEqual(TEXT("Because the Player already Purchased"), Widget->GetShownPurchaseReason().ToString(),
		PurchaseWidgetRejectionText(EDoEActionRejection::AlreadyPurchasedThisRound));

	TestTrue(TEXT("The turn goes on with the chosen Action Die"), Composer->ChooseAction(EDoEComposedAction::Grow));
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
	FDoEGameTestWorld::GiveGold(Player, 1);
	FDoEGameTestWorld::FillHoldingArea(Player);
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
	TestEqual(TEXT("And keeps the tile"), Composer->GetChosenBlackMarketTile(), FName(TEXT("Shrine")));
	Composer->ChooseHoldingAreaSlot(1);
	TestTrue(TEXT("The Purchase is sent"), Composer->Confirm());

	const TArray<FName> Held = Player->GetHoldingAreaSlots();
	TestTrue(TEXT("The Shrine came in"), Held.Contains(FName(TEXT("Shrine"))));
	TestEqual(TEXT("One Farm was discarded"), Held.FilterByPredicate([](FName Id) { return Id == TEXT("Farm"); }).Num(), Slots - 1);
	TestTrue(TEXT("The turn is still the Player's"), Test.Active() == Player);
	TestTrue(TEXT("The Action Dice are on again"), Composer->GetDieOption(1).bEnabled);
	TestTrue(TEXT("An Action Die is chosen"), Composer->ChooseDie(1));
	TestTrue(TEXT("Grow is chosen"), Composer->ChooseAction(EDoEComposedAction::Grow));
	TestTrue(TEXT("Grow is sent"), Composer->Confirm());
	TestTrue(TEXT("The die action went through in the same turn"), FDoEGameTestWorld::HasTag(Player, DoE::Tags::State_ActionDie_1_Used));
	TestFalse(TEXT("And ended the turn"), Test.Active() == Player);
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
	FDoEGameTestWorld::GiveGold(Player, 1);
	// The Gold is spent between the click and the server's judgement, as a late replication would have it.
	Composer->SetRequestSender([Controller, Player](FGameplayTag EventTag, const FGameplayAbilityTargetDataHandle& TargetData)
	{
		FDoEGameTestWorld::GiveGold(Player, -2);
		Controller->ServerRequestAction(EventTag, TargetData);
	});
	Composer->ChooseAction(EDoEComposedAction::Purchase);
	Composer->ChooseBlackMarketTile(TEXT("Shrine"));
	TestTrue(TEXT("The Purchase is sent"), Composer->Confirm());

	TestFalse(TEXT("The refusal came back"), Composer->IsAwaitingResult());
	TestEqual(TEXT("The panel shows the server's reason"), Widget->GetShownReason().ToString(),
		PurchaseWidgetRejectionText(EDoEActionRejection::CannotAfford));
	TestEqual(TEXT("The selection stays for another try"), Composer->GetChosenBlackMarketTile(), FName(TEXT("Shrine")));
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
	if (!TestEqual(TEXT("A Free Action is the task"), Composer->GetTask(), EDoEComposerTask::PendingAction))
	{
		return false;
	}
	FDoEGameTestWorld::GiveGold(Player, 1);

	TestTrue(TEXT("Purchase is on with no Free Action value chosen"), Widget->IsPurchaseShownEnabled());
	Composer->ChooseAction(EDoEComposedAction::Purchase);
	Composer->ChooseBlackMarketTile(TEXT("Shrine"));
	TestTrue(TEXT("The Purchase is sent"), Composer->Confirm());
	TestTrue(TEXT("The Purchase went through"), Player->HasPurchasedThisRound());
	TestEqual(TEXT("It spent no Free Action"), Test.GameState->GetProgress().CountPendingActions(EDoEPendingActionKind::FreeAction), 1);
	TestEqual(TEXT("The Free Action is still the task"), Composer->GetTask(), EDoEComposerTask::PendingAction);
	TestEqual(TEXT("The Purchase is done with"), Composer->GetChosenAction(), EDoEComposedAction::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPurchaseWidgetEmptyTest, "DynastyOfEras.Presentation.ActionDiceWidget.Purchase.OffWhileTheBlackMarketIsEmpty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPurchaseWidgetEmptyTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const UDoEActionDiceWidget* Widget = PurchaseWidgetFor(Test.ControllerOf(Player));
	FDoEGameTestWorld::GiveGold(Player, 1);
	Test.GameState->SetBlackMarket({});

	TestFalse(TEXT("With nothing to buy, Purchase is off"), Widget->IsPurchaseShownEnabled());
	TestEqual(TEXT("And the panel says the Black Market is empty, naming no tile"), Widget->GetShownPurchaseReason().ToString(),
		UDoEActionComposer::GetBlockText(EDoEComposerBlock::BlackMarketEmpty).ToString());
	TestTrue(TEXT("The actions reason lines name it too"), Widget->GetShownActionsReason().ToString().Contains(
		UDoEActionComposer::GetBlockText(EDoEComposerBlock::BlackMarketEmpty).ToString()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPurchaseWidgetPendingTest, "DynastyOfEras.Presentation.ActionDiceWidget.Purchase.WaitsForAPendingChoiceAsTheServerDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPurchaseWidgetPendingTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const UDoEActionDiceWidget* Widget = PurchaseWidgetFor(Test.ControllerOf(Player));
	FDoEGameTestWorld::GiveGold(Player, 1);
	FDoEGameTestWorld::RollGoldenAge(Player);

	// The server refuses a Purchase while a Golden Age waits to be claimed (UDoEActionAbility::CheckRequest).
	FDoEActionTargetData Purchase;
	Purchase.MarketTile = TEXT("Shrine");
	TestEqual(TEXT("The server refuses a Purchase while the Golden Age waits"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Purchase, Purchase.MakeHandle()).Rejection, EDoEActionRejection::GoldenAgeChoicePending);
	TestFalse(TEXT("So Purchase is off"), Widget->IsPurchaseShownEnabled());
	TestEqual(TEXT("And the panel says why"), Widget->GetShownPurchaseReason().ToString(),
		PurchaseWidgetRejectionText(EDoEActionRejection::GoldenAgeChoicePending));

	FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::BonusLap);
	TestTrue(TEXT("Once the Golden Age is claimed, Purchase turns on"), Widget->IsPurchaseShownEnabled());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPurchaseWidgetBonusLapTest, "DynastyOfEras.Presentation.ActionDiceWidget.Purchase.OpenOnABonusLapTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPurchaseWidgetBonusLapTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ADoEPlayerState* Chooser = Test.PlayToBonusLap();
	if (!TestNotNull(TEXT("The Player who chose the Bonus Lap takes the Bonus Lap turn"), Chooser))
	{
		return false;
	}
	const UDoEActionDiceWidget* Widget = PurchaseWidgetFor(Test.ControllerOf(Chooser));
	UDoEActionComposer* Composer = Widget->GetActionComposer();
	FDoEGameTestWorld::GiveGold(Chooser, 2);

	TestTrue(TEXT("Purchase is on during the Bonus Lap turn"), Widget->IsPurchaseShownEnabled());
	TestTrue(TEXT("The Bonus Lap's Action Die is chosen"), Composer->ChooseDie(1));
	TestEqual(TEXT("Acquire stays off in the Bonus Lap"), Composer->GetActionOption(EDoEComposedAction::Acquire).Rejection,
		EDoEActionRejection::NoAcquireInBonusLap);
	TestTrue(TEXT("Purchase is chosen"), Composer->ChooseAction(EDoEComposedAction::Purchase));
	TestTrue(TEXT("A Black Market tile is chosen"), Composer->ChooseBlackMarketTile(TEXT("Shrine")));
	TestTrue(TEXT("The Purchase is sent"), Composer->Confirm());
	TestTrue(TEXT("The Purchase went through"), Chooser->HasPurchasedThisRound());
	TestTrue(TEXT("The Bonus Lap turn goes on"), Test.Active() == Chooser && Chooser->IsBonusLapTurn());
	TestFalse(TEXT("A second Purchase is off"), Widget->IsPurchaseShownEnabled());

	TestTrue(TEXT("Grow is chosen with the Bonus Lap's Action Die"), Composer->ChooseAction(EDoEComposedAction::Grow));
	TestTrue(TEXT("Grow is sent"), Composer->Confirm());
	TestEqual(TEXT("The Bonus Lap's action ends the Round"), Test.GameState->GetProgress().Round, 2);
	return true;
}

#endif
