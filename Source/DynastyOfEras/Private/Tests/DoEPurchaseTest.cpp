#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "DoETestGameEventRecorder.h"
#include "GAS/DoEActionEffects.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** A Purchase request for TileId from the Black Market, discarding DiscardSlot (0 for none) first. */
	FDoEActionTargetData PurchaseOf(FName TileId, int32 DiscardSlot = 0)
	{
		FDoEActionTargetData Data;
		Data.MarketTile = TileId;
		Data.HoldingAreaSlot = DiscardSlot;
		return Data;
	}

	FDoEActionResult Purchase(ADoEPlayerState* Player, FName TileId = TEXT("Shrine"), int32 DiscardSlot = 0)
	{
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Purchase, PurchaseOf(TileId, DiscardSlot).MakeHandle());
	}

	float GoldOf(const ADoEPlayerState* Player)
	{
		return FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetGoldAttribute());
	}

	/** Gives Player Gold more Gold. */
	void GiveGold(ADoEPlayerState* Player, int32 Gold)
	{
		DoE::Rules::FPlayerStock Change;
		Change.Resources.Gold = Gold;
		DoE::GAS::ApplyStockChange(*Player->GetAbilitySystemComponent(), Change);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPurchaseTakesTileTest, "DynastyOfEras.Game.GameMode.Purchase.TakesBlackMarketTileForGold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPurchaseTakesTileTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	UDoETestGameEventRecorder* Recorder = NewObject<UDoETestGameEventRecorder>();
	Recorder->AddToRoot();
	Recorder->Listen(Test.GameState);
	ADoEPlayerState* Player = Test.Active();
	GiveGold(Player, 2);
	const float GoldBefore = GoldOf(Player);
	TestFalse(TEXT("Nobody has Purchased yet this Round"), Player->HasPurchasedThisRound());

	TestTrue(TEXT("The active Player Purchases a Black Market tile"), Purchase(Player).IsActivated());

	TestEqual(TEXT("The Purchase costs 2 Gold"), GoldOf(Player), GoldBefore - 2.f);
	TestEqual(TEXT("The tile goes into the Holding Area"), Player->GetHoldingAreaSlots()[0], FName(TEXT("Shrine")));
	TestEqual(TEXT("The published Black Market lost the tile"), Test.GameState->GetBlackMarket().Num(), 7);
	if (TestEqual(TEXT("The Purchase fires OnBlackMarketChanged once"), Recorder->BlackMarketChanges.Num(), 1))
	{
		TestEqual(TEXT("A listener sees the smaller Black Market"), Recorder->BlackMarketChanges[0].Num(), 7);
	}
	TestTrue(TEXT("The Player has Purchased this Round"), Player->HasPurchasedThisRound());
	TestTrue(TEXT("A Purchase does not end the turn"), Test.Active() == Player);
	TestFalse(TEXT("A Purchase spends no Action Die"), Test.HasTag(Player, DoE::Tags::State_ActionDie_1_Used));

	TestTrue(TEXT("The Player still takes an action with their Action Die"), Test.GrowActive().IsActivated());
	TestFalse(TEXT("The action ends the turn as usual"), Test.Active() == Player);
	Recorder->RemoveFromRoot();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPurchaseKeepsTimerTest, "DynastyOfEras.Game.GameMode.Purchase.KeepsTurnTimer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPurchaseKeepsTimerTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	GiveGold(Player, 2);
	const double DeadlineBefore = Test.GameState->GetProgress().TurnDeadline;

	// A timer set this frame starts counting on the timer manager's next tick.
	Test.AdvanceTimers(0.f);
	Test.AdvanceTimers(Test.GameMode->ActionTimeLimitSeconds - 1.f);
	TestTrue(TEXT("Late in the turn the Player Purchases"), Purchase(Player).IsActivated());
	TestEqual(TEXT("The published turn deadline stays"), Test.GameState->GetProgress().TurnDeadline, DeadlineBefore);

	Test.AdvanceTimers(2.f);
	TestFalse(TEXT("The turn still times out at the original time limit"), Test.Active() == Player);
	TestTrue(TEXT("The timed-out turn spent an Action Die"), Test.HasTag(Player, DoE::Tags::State_ActionDie_1_Used));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPurchaseOncePerRoundTest, "DynastyOfEras.Game.GameMode.Purchase.OncePerRound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPurchaseOncePerRoundTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	GiveGold(Player, 10);
	TestTrue(TEXT("The first Purchase of the Round goes ahead"), Purchase(Player).IsActivated());
	TestEqual(TEXT("A second Purchase in the same turn is refused"), Purchase(Player).Rejection,
		EDoEActionRejection::AlreadyPurchasedThisRound);

	// Lap 1 of the other Player, then the Player's Lap 2 turn in the same Round.
	Test.GrowActive();
	Test.GrowActive();
	if (!TestTrue(TEXT("Lap 2 comes back to the Player"), Test.Active() == Player))
	{
		return false;
	}
	TestEqual(TEXT("A Purchase in a later turn of the same Round is refused"), Purchase(Player).Rejection,
		EDoEActionRejection::AlreadyPurchasedThisRound);
	TestEqual(TEXT("The refused Purchases left the Black Market alone"), Test.GameState->GetBlackMarket().Num(), 7);

	Test.GrowActive();
	Test.GrowActive();
	Test.FinishRollGathering();
	TestEqual(TEXT("The next Round has started"), Test.GameState->GetProgress().Round, 2);
	TestFalse(TEXT("A new Round clears the Purchase"), Player->HasPurchasedThisRound());
	if (Test.Active() != Player)
	{
		Test.GrowActive();
	}
	TestTrue(TEXT("The Player Purchases again in the next Round"), Purchase(Player).IsActivated());
	TestEqual(TEXT("The Black Market is not refilled in between"), Test.GameState->GetBlackMarket().Num(), 6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPurchaseReplicatesTest, "DynastyOfEras.Game.GameMode.Purchase.PurchasedThisRoundReplicates",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPurchaseReplicatesTest::RunTest(const FString& Parameters)
{
	const FBoolProperty* Property = FindFProperty<FBoolProperty>(ADoEPlayerState::StaticClass(), TEXT("bPurchasedThisRound"));
	if (TestNotNull(TEXT("The PlayerState holds whether its Player Purchased this Round"), Property))
	{
		TestTrue(TEXT("It replicates, so every client and a reconnecting one sees it"), Property->HasAnyPropertyFlags(CPF_Net));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPurchaseRejectionsTest, "DynastyOfEras.Game.GameMode.Purchase.RefusedWithReason",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPurchaseRejectionsTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	ADoEPlayerState* Other = Test.Waiting();
	GiveGold(Other, 10);

	TestEqual(TEXT("Every Player starts with too little Gold"), GoldOf(Player), 1.f);
	TestEqual(TEXT("Without 2 Gold the Purchase is refused"), Purchase(Player).Rejection, EDoEActionRejection::CannotAfford);
	GiveGold(Player, 1);
	TestEqual(TEXT("A Player who is not active cannot Purchase"), Purchase(Other).Rejection, EDoEActionRejection::TurnNotActive);
	TestEqual(TEXT("A tile the Black Market does not hold is refused"), Purchase(Player, TEXT("Farm")).Rejection,
		EDoEActionRejection::TileNotInBlackMarket);
	FDoEActionTargetData FreeAction = PurchaseOf(TEXT("Shrine"));
	FreeAction.bFreeAction = true;
	FreeAction.FreeActionValue = 3;
	TestEqual(TEXT("A Purchase cannot be a Free Action"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Purchase, FreeAction.MakeHandle()).Rejection, EDoEActionRejection::NotAFreeAction);

	const int32 Slots = Player->GetRuleModifiers().HoldingAreaSlots;
	for (int32 Slot = 1; Slot <= Slots; ++Slot)
	{
		Player->GetMutableHoldingArea().Add(TEXT("Farm"), Slots);
	}
	TestEqual(TEXT("A full Holding Area without a slot to discard is refused"), Purchase(Player).Rejection,
		EDoEActionRejection::HoldingAreaFull);

	TestEqual(TEXT("The refusals left the Gold alone"), GoldOf(Player), 2.f);
	TestEqual(TEXT("The refusals left the Black Market alone"), Test.GameState->GetBlackMarket().Num(), 8);
	TestFalse(TEXT("The refusals used up no Purchase"), Player->HasPurchasedThisRound());

	Test.GrowActive();
	TestEqual(TEXT("Once the turn is over the Player cannot Purchase"), Purchase(Player).Rejection, EDoEActionRejection::TurnNotActive);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPurchaseFullHoldingAreaTest, "DynastyOfEras.Game.GameMode.Purchase.DiscardsFromAFullHoldingArea",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPurchaseFullHoldingAreaTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	GiveGold(Player, 10);
	const int32 Slots = Player->GetRuleModifiers().HoldingAreaSlots;
	for (int32 Slot = 1; Slot <= Slots; ++Slot)
	{
		Player->GetMutableHoldingArea().Add(TEXT("Farm"), Slots);
	}
	const float GoldBefore = GoldOf(Player);

	TestEqual(TEXT("A full Holding Area without a slot to discard is refused"), Purchase(Player, TEXT("Shrine"), 0).Rejection,
		EDoEActionRejection::HoldingAreaFull);
	TestEqual(TEXT("A slot the Holding Area does not have is refused"), Purchase(Player, TEXT("Shrine"), Slots + 1).Rejection,
		EDoEActionRejection::InvalidDiscardSlot);
	TestEqual(TEXT("The refusals left the Gold alone"), GoldOf(Player), GoldBefore);
	TestEqual(TEXT("The refusals left the Black Market alone"), Test.GameState->GetBlackMarket().Num(), 8);
	TestFalse(TEXT("The refusals used up no Purchase"), Player->HasPurchasedThisRound());

	TestTrue(TEXT("Naming a slot to discard, the Purchase goes ahead"), Purchase(Player, TEXT("Shrine"), 1).IsActivated());
	const TArray<FName> Held = Player->GetHoldingAreaSlots();
	TestEqual(TEXT("The Holding Area stays full"), Held.Num(), Slots);
	TestEqual(TEXT("The discarded Farm is gone and the Shrine came in"), Held.FilterByPredicate([](FName Id) { return Id == TEXT("Farm"); }).Num(),
		Slots - 1);
	TestTrue(TEXT("The Shrine is held"), Held.Contains(FName(TEXT("Shrine"))));
	TestEqual(TEXT("The Purchase costs 2 Gold"), GoldOf(Player), GoldBefore - 2.f);
	TestEqual(TEXT("The Black Market lost the tile"), Test.GameState->GetBlackMarket().Num(), 7);
	TestTrue(TEXT("A Purchase does not end the turn"), Test.Active() == Player);
	TestTrue(TEXT("The Player still acts with an Action Die in the same turn"), Test.GrowActive().IsActivated());
	return true;
}

namespace
{
	/**
	 * Gives the first Player a Golden Age taken as a Bonus Lap, then plays Lap 1 and Lap 2 of both Players with Grow. When
	 * bPurchaseInLap2 is set, the first Player Purchases at the start of their Lap 2 turn. Returns the first Player, now on
	 * their Bonus Lap turn, or nullptr if the game did not get there.
	 */
	ADoEPlayerState* PlayToBonusLap(FDoEGameTestWorld& Test, bool bPurchaseInLap2)
	{
		Test.StartGame();
		ADoEPlayerState* Chooser = Test.Active();
		GiveGold(Chooser, 10);
		FDoEGameTestWorld::RollGoldenAge(Chooser);
		FDoEGameTestWorld::ClaimGoldenAge(Chooser, EDoEGoldenAgeChoice::BonusLap);
		for (int32 Turn = 0; Turn < 4; ++Turn)
		{
			if (bPurchaseInLap2 && Turn == 2 && Purchase(Chooser).IsActivated() == false)
			{
				return nullptr;
			}
			Test.GrowActive();
		}
		return Test.Active() == Chooser && Chooser->IsBonusLapTurn() ? Chooser : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPurchaseBonusLapTest, "DynastyOfEras.Game.GameMode.Purchase.BonusLapTurnCanPurchase",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPurchaseBonusLapTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ADoEPlayerState* Chooser = PlayToBonusLap(Test, false);
	if (!TestNotNull(TEXT("The Player who chose the Bonus Lap takes the Bonus Lap turn"), Chooser))
	{
		return false;
	}
	TestFalse(TEXT("The Player has not Purchased this Round"), Chooser->HasPurchasedThisRound());
	const float GoldBefore = GoldOf(Chooser);

	TestTrue(TEXT("The Bonus Lap turn Purchases a Black Market tile"), Purchase(Chooser).IsActivated());
	TestEqual(TEXT("The Purchase costs 2 Gold"), GoldOf(Chooser), GoldBefore - 2.f);
	TestEqual(TEXT("The tile goes into the Holding Area"), Chooser->GetHoldingAreaSlots()[0], FName(TEXT("Shrine")));
	TestEqual(TEXT("The published Black Market lost the tile"), Test.GameState->GetBlackMarket().Num(), 7);
	TestTrue(TEXT("The Purchase keeps the Bonus Lap turn"), Test.Active() == Chooser && Chooser->IsBonusLapTurn());
	TestFalse(TEXT("The Purchase spends no new Action Die"), Test.HasTag(Chooser, DoE::Tags::State_ActionDie_1_Used));
	TestEqual(TEXT("The Bonus Lap still refuses a Purchase made twice"), Purchase(Chooser).Rejection,
		EDoEActionRejection::AlreadyPurchasedThisRound);

	TestTrue(TEXT("The Bonus Lap turn still acts with its new Action Die"), Test.GrowActive().IsActivated());
	TestEqual(TEXT("The Round ends after the Bonus Lap"), Test.GameState->GetProgress().Round, 2);
	TestFalse(TEXT("The Purchase is cleared once the Bonus Lap's Round is over"), Chooser->HasPurchasedThisRound());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPurchaseBonusLapAlreadyTest, "DynastyOfEras.Game.GameMode.Purchase.BonusLapRefusedAfterLapPurchase",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPurchaseBonusLapAlreadyTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ADoEPlayerState* Chooser = PlayToBonusLap(Test, true);
	if (!TestNotNull(TEXT("The Player who Purchased in Lap 2 takes the Bonus Lap turn"), Chooser))
	{
		return false;
	}
	const float GoldBefore = GoldOf(Chooser);

	TestEqual(TEXT("The Bonus Lap belongs to the Round, so a second Purchase is refused"), Purchase(Chooser).Rejection,
		EDoEActionRejection::AlreadyPurchasedThisRound);
	TestEqual(TEXT("The refusal leaves the Gold alone"), GoldOf(Chooser), GoldBefore);
	TestEqual(TEXT("The refusal leaves the Black Market alone"), Test.GameState->GetBlackMarket().Num(), 7);
	TestTrue(TEXT("The Bonus Lap turn still acts with its new Action Die"), Test.GrowActive().IsActivated());
	return true;
}

#endif
