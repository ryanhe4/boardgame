#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Engine/LocalPlayer.h"
#include "GAS/DoEActionEffects.h"
#include "Presentation/DoEActionComposer.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** Where the first Settlement goes: three hexes from the Capital, next to a Farm with Tile Value 1. */
	const FHex FreeActionComposerSettlementHex(3, 0);
	const FHex FreeActionComposerFarmHex(2, 0);

	/** Makes Controller the controller of a local player, as on the machine of the human it belongs to, and returns its composer. */
	UDoEActionComposer* FreeActionComposerOf(ADoEPlayerController* Controller)
	{
		ULocalPlayer* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
		Controller->Player = LocalPlayer;
		LocalPlayer->PlayerController = Controller;
		return Controller->GetActionComposer();
	}

	/** A Settlement type whose Build Effect is one Free Action. Call before StartGame. */
	UDoETileDefinition* FreeActionComposerAddVillage(const FDoEGameTestWorld& Test)
	{
		UDoETileDefinition* Village = Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
		Village->FreeActions = 1;
		return Village;
	}

	UDoETileDefinition* FreeActionComposerFarmOf(const FDoEGameTestWorld& Test)
	{
		return Test.GameMode->Eras[0]->MarketTiles[0].Tile;
	}

	/** Puts TileId into the Player's lowest empty Holding Area slot and publishes it, as an Acquire does. */
	void FreeActionComposerHold(ADoEPlayerState* Player, FName TileId)
	{
		Player->GetMutableHoldingArea().Add(TileId, Player->GetRuleModifiers().HoldingAreaSlots);
		Player->PublishTerritoryAndHoldingArea();
	}

	/** The active Player Builds the Village with Action Die 1 (set to 1) next to a Farm, which earns one Free Action. */
	bool FreeActionComposerEarnOne(const FDoEGameTestWorld& Test, const UDoETileDefinition* Village)
	{
		ADoEPlayerState* Player = Test.Active();
		FDoEGameTestWorld::Place(Player, FreeActionComposerFarmOf(Test), FreeActionComposerFarmHex);
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 1);
		FreeActionComposerHold(Player, Village->GetTileId());
		FDoEActionTargetData Build = FDoEGameTestWorld::Die(1);
		Build.HoldingAreaSlot = 1;
		Build.SetTargetHex(FreeActionComposerSettlementHex);
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle()).IsActivated()
			&& Test.GameState->GetProgress().FreeActions == 1;
	}

	/** Gives the Player exactly Food Food. */
	void FreeActionComposerSetFood(ADoEPlayerState* Player, int32 Food)
	{
		UAbilitySystemComponent& Asc = *Player->GetAbilitySystemComponent();
		DoE::Rules::FPlayerStock Change;
		Change.Resources.Food = Food - DoE::GAS::GetStock(Asc).Resources.Food;
		DoE::GAS::ApplyStockChange(Asc, Change);
	}

	float FreeActionComposerPopulationOf(const ADoEPlayerState* Player)
	{
		return FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetPopulationAttribute());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionComposerValueTest, "DynastyOfEras.Presentation.ActionComposer.FreeAction.ChoosesAValueInsteadOfADie",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionComposerValueTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Village = FreeActionComposerAddVillage(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = FreeActionComposerOf(Test.ControllerOf(Player));
	TestEqual(TEXT("Before a Free Action the Player acts with an Action Die"), Composer->GetTask(), EDoEComposerTask::ActionDie);
	TestEqual(TEXT("No Free Action is left"), Composer->GetFreeActionsLeft(), 0);
	TestFalse(TEXT("No value can be chosen"), Composer->ChooseFreeActionValue(4));

	if (!TestTrue(TEXT("Building the Village earns a Free Action"), FreeActionComposerEarnOne(Test, Village)))
	{
		return false;
	}
	TestEqual(TEXT("The Free Action is the task now"), Composer->GetTask(), EDoEComposerTask::FreeAction);
	TestEqual(TEXT("One Free Action is left"), Composer->GetFreeActionsLeft(), 1);
	TestFalse(TEXT("The unused Action Die is off"), Composer->GetDieOption(2).bEnabled);
	TestFalse(TEXT("Choosing it is refused"), Composer->ChooseDie(2));
	const FDoEComposerOption GrowBefore = Composer->GetActionOption(EDoEComposedAction::Grow);
	TestFalse(TEXT("Grow is off before a value is chosen"), GrowBefore.bEnabled);
	TestEqual(TEXT("Because no value is chosen"), GrowBefore.Block, EDoEComposerBlock::NoValueChosen);
	TestEqual(TEXT("Confirm waits for a value"), Composer->GetConfirmOption().Block, EDoEComposerBlock::NoValueChosen);

	for (int32 Value = 1; Value <= 6; ++Value)
	{
		TestTrue(FString::Printf(TEXT("Value %d is on"), Value), Composer->GetFreeActionValueOption(Value).bEnabled);
	}
	const FDoEComposerOption Seven = Composer->GetFreeActionValueOption(7);
	TestFalse(TEXT("Value 7 is off"), Seven.bEnabled);
	TestEqual(TEXT("Because it is not a die value"), Seven.Rejection, EDoEActionRejection::InvalidFreeActionValue);
	TestFalse(TEXT("Choosing 0 is refused"), Composer->ChooseFreeActionValue(0));
	TestFalse(TEXT("Choosing 7 is refused"), Composer->ChooseFreeActionValue(7));
	TestTrue(TEXT("Choosing 4 is taken"), Composer->ChooseFreeActionValue(4));
	TestEqual(TEXT("It is the chosen value"), Composer->GetFreeActionValue(), 4);
	TestEqual(TEXT("The action is judged with it"), Composer->GetChosenDieValue(), 4);
	TestFalse(TEXT("Purchase is no Free Action"), Composer->GetActionOption(EDoEComposedAction::Purchase).bEnabled);
	FreeActionComposerSetFood(Player, 5);
	TestTrue(TEXT("Trade, which uses the value, is chosen"), Composer->ChooseAction(EDoEComposedAction::Trade));
	const FDoEComposerOption Adjust = Composer->GetDieAdjustOption(1);
	TestFalse(TEXT("Die adjustment is off during a Free Action"), Adjust.bEnabled);
	TestEqual(TEXT("Because a Free Action's value is chosen"), Adjust.Rejection, EDoEActionRejection::FreeActionAdjusted);
	TestFalse(TEXT("Adjusting up is refused"), Composer->AdjustDie(1));
	TestFalse(TEXT("Adjusting down is refused"), Composer->AdjustDie(-1));
	TestEqual(TEXT("The value stays as chosen"), Composer->GetChosenDieValue(), 4);

	const float PopulationBefore = FreeActionComposerPopulationOf(Player);
	TestTrue(TEXT("Grow is chosen"), Composer->ChooseAction(EDoEComposedAction::Grow));
	TestTrue(TEXT("Confirm is on"), Composer->GetConfirmOption().bEnabled);
	TestTrue(TEXT("The request is sent"), Composer->Confirm());
	TestEqual(TEXT("The server Grows with value 4"), FreeActionComposerPopulationOf(Player), PopulationBefore + 2.f);
	TestFalse(TEXT("Action Die 2 stays unused"), Test.HasTag(Player, DoE::Tags::State_ActionDie_2_Used));
	TestFalse(TEXT("The last Free Action used, the turn passes"), Test.Active() == Player);
	TestEqual(TEXT("So there is nothing to do"), Composer->GetTask(), EDoEComposerTask::None);
	TestEqual(TEXT("The value is cleared"), Composer->GetFreeActionValue(), 0);
	TestFalse(TEXT("No request is in flight"), Composer->IsAwaitingResult());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionComposerFollowsValueTest, "DynastyOfEras.Presentation.ActionComposer.FreeAction.HighlightsAndLimitsFollowTheValue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionComposerFollowsValueTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Village = FreeActionComposerAddVillage(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = FreeActionComposerOf(Test.ControllerOf(Player));
	if (!TestTrue(TEXT("Building the Village earns a Free Action"), FreeActionComposerEarnOne(Test, Village)))
	{
		return false;
	}

	Composer->ChooseFreeActionValue(5);
	TestTrue(TEXT("Acquire is chosen"), Composer->ChooseAction(EDoEComposedAction::Acquire));
	TestEqual(TEXT("The Sector of value 5 is highlighted"), Composer->GetHighlightedMarketSectors(), TArray<int32>{ 5 });
	TestTrue(TEXT("Another value is chosen"), Composer->ChooseFreeActionValue(2));
	TestEqual(TEXT("A new value drops the action chosen for the last one"), Composer->GetChosenAction(), EDoEComposedAction::None);
	Composer->ChooseAction(EDoEComposedAction::Acquire);
	TestEqual(TEXT("The Sector of value 2 is highlighted"), Composer->GetHighlightedMarketSectors(), TArray<int32>{ 2 });

	// Trade is capped by the chosen value, not by an Action Die.
	DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 2, 6);
	FreeActionComposerSetFood(Player, 5);
	TestTrue(TEXT("Trade is chosen"), Composer->ChooseAction(EDoEComposedAction::Trade));
	TestTrue(TEXT("One Food"), Composer->IncreaseTradeGood(EDoETradeGood::Food));
	TestTrue(TEXT("Two Food"), Composer->IncreaseTradeGood(EDoETradeGood::Food));
	const FDoEComposerOption Third = Composer->GetTradeIncreaseOption(EDoETradeGood::Food);
	TestFalse(TEXT("A third Food passes the value 2"), Third.bEnabled);
	TestEqual(TEXT("Because the Trade exceeds the die"), Third.Rejection, EDoEActionRejection::TradeExceedsActionDie);

	// Build highlights the hexes buildable with the chosen value.
	const FHex SecondSettlement(-3, 0);
	FDoEGameTestWorld::Place(Player, FreeActionComposerFarmOf(Test), FHex(-2, 0));
	FreeActionComposerHold(Player, Village->GetTileId());
	Composer->ChooseFreeActionValue(1);
	TestTrue(TEXT("Build is chosen"), Composer->ChooseAction(EDoEComposedAction::Build));
	TestTrue(TEXT("The Village is chosen to Build"), Composer->ChooseHoldingAreaSlot(1));
	TestTrue(TEXT("With value 1 the hex next to the new Farm is highlighted"),
		Composer->GetHighlightedHexes().Contains(FIntPoint(SecondSettlement.Q, SecondSettlement.R)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionComposerDeclineTest, "DynastyOfEras.Presentation.ActionComposer.FreeAction.DeclineSpendsOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionComposerDeclineTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Village = FreeActionComposerAddVillage(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = FreeActionComposerOf(Test.ControllerOf(Player));
	const FDoEComposerOption Before = Composer->GetDeclineFreeActionOption();
	TestFalse(TEXT("Declining is off without a Free Action"), Before.bEnabled);
	TestFalse(TEXT("And refused"), Composer->DeclineFreeAction());
	if (!TestTrue(TEXT("Building the Village earns a Free Action"), FreeActionComposerEarnOne(Test, Village)))
	{
		return false;
	}

	TestTrue(TEXT("Declining is on during a Free Action"), Composer->GetDeclineFreeActionOption().bEnabled);
	Composer->ChooseFreeActionValue(3);
	const float PopulationBefore = FreeActionComposerPopulationOf(Player);
	TestTrue(TEXT("The Free Action is declined"), Composer->DeclineFreeAction());
	TestEqual(TEXT("No Free Action is left"), Test.GameState->GetProgress().FreeActions, 0);
	TestEqual(TEXT("Nothing is gained"), FreeActionComposerPopulationOf(Player), PopulationBefore);
	TestFalse(TEXT("The turn passes"), Test.Active() == Player);
	TestEqual(TEXT("The value is cleared"), Composer->GetFreeActionValue(), 0);
	TestFalse(TEXT("No request is in flight"), Composer->IsAwaitingResult());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionComposerChainTest, "DynastyOfEras.Presentation.ActionComposer.FreeAction.ASettlementBuiltChainsTheNext",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionComposerChainTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Village = FreeActionComposerAddVillage(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = FreeActionComposerOf(Test.ControllerOf(Player));
	if (!TestTrue(TEXT("Building the Village earns a Free Action"), FreeActionComposerEarnOne(Test, Village)))
	{
		return false;
	}

	// Opposite the first Settlement, three hexes from it and from the Capital, next to another Farm.
	const FHex SecondSettlement(-3, 0);
	FDoEGameTestWorld::Place(Player, FreeActionComposerFarmOf(Test), FHex(-2, 0));
	FreeActionComposerHold(Player, Village->GetTileId());
	TestTrue(TEXT("Value 1 is chosen"), Composer->ChooseFreeActionValue(1));
	TestTrue(TEXT("Build is chosen"), Composer->ChooseAction(EDoEComposedAction::Build));
	TestTrue(TEXT("The Village is chosen"), Composer->ChooseHoldingAreaSlot(1));
	TestTrue(TEXT("Its hex is chosen"), Composer->ChooseHex(SecondSettlement.Q, SecondSettlement.R));
	TestTrue(TEXT("The Build is sent"), Composer->Confirm());

	TestTrue(TEXT("The second Settlement is Built"), Player->GetTerritory()->GetLeaderHex() == SecondSettlement);
	TestTrue(TEXT("The turn goes on"), Test.Active() == Player);
	TestEqual(TEXT("Its Build Effect gives the next Free Action"), Composer->GetTask(), EDoEComposerTask::FreeAction);
	TestEqual(TEXT("One is left"), Composer->GetFreeActionsLeft(), 1);
	TestEqual(TEXT("The last value is cleared"), Composer->GetFreeActionValue(), 0);
	TestEqual(TEXT("And the action"), Composer->GetChosenAction(), EDoEComposedAction::None);
	TestFalse(TEXT("No request is in flight"), Composer->IsAwaitingResult());

	TestTrue(TEXT("Value 6 is chosen"), Composer->ChooseFreeActionValue(6));
	TestTrue(TEXT("Grow is chosen"), Composer->ChooseAction(EDoEComposedAction::Grow));
	TestTrue(TEXT("The chained Free Action is sent"), Composer->Confirm());
	TestFalse(TEXT("Then the turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionComposerRejectedTest, "DynastyOfEras.Presentation.ActionComposer.FreeAction.KeepsTheChoiceWhenRejected",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionComposerRejectedTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Village = FreeActionComposerAddVillage(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	ADoEPlayerController* Controller = Test.ControllerOf(Player);
	UDoEActionComposer* Composer = FreeActionComposerOf(Controller);
	if (!TestTrue(TEXT("Building the Village earns a Free Action"), FreeActionComposerEarnOne(Test, Village)))
	{
		return false;
	}
	// Holds the request on its way to the server, as the network would.
	TArray<TPair<FGameplayTag, FGameplayAbilityTargetDataHandle>> InFlight;
	Composer->SetRequestSender([&InFlight](FGameplayTag EventTag, const FGameplayAbilityTargetDataHandle& TargetData)
	{
		InFlight.Emplace(EventTag, TargetData);
	});
	FreeActionComposerSetFood(Player, 2);
	Composer->ChooseFreeActionValue(2);
	Composer->ChooseAction(EDoEComposedAction::Trade);
	Composer->IncreaseTradeGood(EDoETradeGood::Food);
	Composer->IncreaseTradeGood(EDoETradeGood::Food);
	TestTrue(TEXT("The Trade is sent"), Composer->Confirm());
	if (!TestEqual(TEXT("One request is on its way"), InFlight.Num(), 1))
	{
		return false;
	}
	TestFalse(TEXT("No other value is taken meanwhile"), Composer->ChooseFreeActionValue(3));
	TestFalse(TEXT("Nor a decline"), Composer->DeclineFreeAction());
	// The Food is gone before the request arrives: a refusal the composer could not foresee.
	FreeActionComposerSetFood(Player, 0);
	Controller->ServerRequestAction(InFlight[0].Key, InFlight[0].Value);
	Composer->SetRequestSender(nullptr);

	TestEqual(TEXT("The server's reason is kept"), Composer->GetLastRejection(), EDoEActionRejection::CannotAfford);
	TestEqual(TEXT("The value stays"), Composer->GetFreeActionValue(), 2);
	TestEqual(TEXT("The action stays"), Composer->GetChosenAction(), EDoEComposedAction::Trade);
	TestEqual(TEXT("The Free Action is still left"), Composer->GetFreeActionsLeft(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFreeActionComposerTimeoutTest, "DynastyOfEras.Presentation.ActionComposer.FreeAction.ClearsTheChoiceOnTimeout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFreeActionComposerTimeoutTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Village = FreeActionComposerAddVillage(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = FreeActionComposerOf(Test.ControllerOf(Player));
	if (!TestTrue(TEXT("Building the Village earns a Free Action"), FreeActionComposerEarnOne(Test, Village)))
	{
		return false;
	}
	Composer->ChooseFreeActionValue(4);
	Composer->ChooseAction(EDoEComposedAction::Grow);

	Test.TimeOutActive();
	TestEqual(TEXT("The Free Action is lost"), Test.GameState->GetProgress().FreeActions, 0);
	TestEqual(TEXT("The value is cleared"), Composer->GetFreeActionValue(), 0);
	TestEqual(TEXT("And the action"), Composer->GetChosenAction(), EDoEComposedAction::None);
	return true;
}

#endif
