#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "DoETestGameEventRecorder.h"
#include "Rules/DoEEconomy.h"

using DoE::Test::FDoEGameTestWorld;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeStartTest, "DynastyOfEras.Game.GameMode.StartsFirstTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeStartTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	if (!TestNotNull(TEXT("The GameMode spawns an ADoEGameState"), Test.GameState))
	{
		return false;
	}
	TestEqual(TEXT("Before the start nothing is in progress"), Test.GameState->GetProgress().Phase, EDoEGamePhase::WaitingToStart);

	if (!TestTrue(TEXT("Two Players can start a game"), Test.GameMode->StartDynastyGame()))
	{
		return false;
	}
	TestFalse(TEXT("A game cannot be started twice"), Test.GameMode->StartDynastyGame());

	const FDoEGameProgress& Progress = Test.GameState->GetProgress();
	TestEqual(TEXT("The game is in progress"), Progress.Phase, EDoEGamePhase::InProgress);
	TestEqual(TEXT("It starts in the Ancient Era"), Progress.Era, EDoEEra::Ancient);
	TestEqual(TEXT("Round 1"), Progress.Round, 1);
	TestEqual(TEXT("Lap 1"), Progress.Lap, 1);
	TestEqual(TEXT("Both Players are in the play order"), Test.GameState->GetPlayOrder().Num(), 2);
	TestNull(TEXT("During the Roll Gathering nobody is active"), Test.Active());

	Test.FinishRollGathering();
	if (!TestNotNull(TEXT("After the Roll Gathering someone is active"), Test.Active()))
	{
		return false;
	}
	TestTrue(TEXT("The first Player in play order is active"), Test.GameState->GetPlayOrder()[0] == Test.Active());
	TestTrue(TEXT("The active Player holds State.Turn.Active"), Test.HasTag(Test.Active(), DoE::Tags::State_Turn_Active));
	TestFalse(TEXT("The waiting Player does not"), Test.HasTag(Test.Waiting(), DoE::Tags::State_Turn_Active));
	TestTrue(TEXT("The turn has a deadline"), Progress.TurnDeadline > 0.0);

	for (int32 Sector = 1; Sector <= 6; ++Sector)
	{
		TestEqual(FString::Printf(TEXT("Market Sector %d holds one tile more than there are Players"), Sector),
			Test.GameState->GetMarketSector(Sector).Num(), 3);
	}
	for (APlayerState* Player : Test.GameState->PlayerArray)
	{
		const ADoEPlayerState* DoEPlayer = Cast<ADoEPlayerState>(Player);
		TestNotNull(TEXT("Every Player has a Territory"), DoEPlayer->GetTerritory());
		const float Die1 = Test.Attribute(DoEPlayer, UDoEAttributeSet::GetActionDie1Attribute());
		TestTrue(TEXT("Every Player rolled Action Die 1"), Die1 >= 1.f && Die1 <= 6.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeRollGatheringDelaysFirstTurnTest, "DynastyOfEras.Game.GameMode.RollGatheringDelaysFirstTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeRollGatheringDelaysFirstTurnTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->RollGatheringDelaySeconds = 5.f;
	if (!TestTrue(TEXT("Two Players can start a game"), Test.GameMode->StartDynastyGame()))
	{
		return false;
	}
	ADoEPlayerState* First = Test.GameState->GetPlayOrder()[0];
	const FDoEGameProgress& Progress = Test.GameState->GetProgress();

	TestEqual(TEXT("The new Round is already published: Round 1"), Progress.Round, 1);
	TestEqual(TEXT("Lap 1"), Progress.Lap, 1);
	TestNull(TEXT("Nobody is active during the Roll Gathering"), Progress.ActivePlayer.Get());
	TestEqual(TEXT("No turn deadline during the Roll Gathering"), Progress.TurnDeadline, 0.0);
	TestFalse(TEXT("The first Player's turn is not open yet"), Test.HasTag(First, DoE::Tags::State_Turn_Active));
	TestFalse(TEXT("The first Player cannot act during the Roll Gathering"),
		First->HandleActionOnServer(DoE::Tags::Event_Action_Grow, Test.Die(1).MakeHandle()).IsActivated());
	Test.GameMode->HandleTurnTimeout();
	TestFalse(TEXT("A turn timeout during the Roll Gathering takes no action for the first Player"),
		Test.HasTag(First, DoE::Tags::State_ActionDie_1_Used));

	// A timer set this frame starts counting on the timer manager's next tick.
	Test.AdvanceTimers(0.f);
	Test.AdvanceTimers(4.f);
	TestNull(TEXT("Before the delay is over nobody is active"), Progress.ActivePlayer.Get());

	Test.AdvanceTimers(2.f);
	TestTrue(TEXT("Once the delay is over the first Player's turn starts"), Progress.ActivePlayer.Get() == First);
	TestTrue(TEXT("Their turn is open"), Test.HasTag(First, DoE::Tags::State_Turn_Active));
	TestTrue(TEXT("Their turn has a deadline"), Progress.TurnDeadline > 0.0);
	TestTrue(TEXT("Their action is accepted"),
		First->HandleActionOnServer(DoE::Tags::Event_Action_Grow, Test.Die(1).MakeHandle()).IsActivated());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeRollGatheringRollsFirstTest, "DynastyOfEras.Game.GameMode.RollGatheringShowsAnAlreadyRolledRound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeRollGatheringRollsFirstTest::RunTest(const FString& Parameters)
{
	// Over enough seeds that some Player rolls doubles (a Golden Age) at the game's start.
	int32 GoldenAges = 0;
	for (int32 Seed = 1; Seed <= 30; ++Seed)
	{
		FDoEGameTestWorld Test(4, Seed);
		Test.GameMode->StartDynastyGame();
		TestNull(TEXT("The first turn has not started"), Test.Active());
		for (const ADoEPlayerState* Player : Test.GameState->GetPlayOrder())
		{
			const int32 Die1 = FMath::RoundToInt32(Test.Attribute(Player, UDoEAttributeSet::GetActionDie1Attribute()));
			const int32 Die2 = FMath::RoundToInt32(Test.Attribute(Player, UDoEAttributeSet::GetActionDie2Attribute()));
			TestTrue(TEXT("Action Die 1 is already rolled"), Die1 >= 1 && Die1 <= 6);
			TestTrue(TEXT("Action Die 2 is already rolled"), Die2 >= 1 && Die2 <= 6);
			TestEqual(TEXT("A Golden Age is already judged: pending exactly on doubles"), Player->IsGoldenAgePending(), Die1 == Die2);
			GoldenAges += Player->IsGoldenAgePending() ? 1 : 0;
		}
	}
	TestTrue(TEXT("Some Player started in a Golden Age"), GoldenAges > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeRollGatheringEveryRoundTest, "DynastyOfEras.Game.GameMode.RollGatheringBeforeEveryRoundButNotLap2",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeRollGatheringEveryRoundTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	const FDoEGameProgress& Progress = Test.GameState->GetProgress();
	auto GrowNow = [&Test]()
	{
		ADoEPlayerState* Player = Test.Active();
		const int32 DieIndex = Test.HasTag(Player, DoE::Tags::State_ActionDie_1_Used) ? 2 : 1;
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Grow, Test.Die(DieIndex).MakeHandle()).IsActivated();
	};

	// Three Rounds of the Ancient Era: each Round's two Laps of two turns.
	for (int32 Round = 1; Round <= 3; ++Round)
	{
		GrowNow();
		GrowNow();
		TestEqual(FString::Printf(TEXT("Round %d's Lap 2 has started"), Round), Progress.Lap, 2);
		TestNotNull(TEXT("Lap 2 starts its first turn at once"), Test.Active());
		TestTrue(TEXT("with a deadline"), Progress.TurnDeadline > 0.0);
		GrowNow();
		GrowNow();
		const bool bNewEra = Round == 3;
		TestEqual(TEXT("The next Round is published"), Progress.Round, bNewEra ? 1 : Round + 1);
		TestEqual(TEXT("in its Era"), Progress.Era, bNewEra ? EDoEEra::Classical : EDoEEra::Ancient);
		TestNull(bNewEra ? TEXT("A new Era's first Round has a Roll Gathering too") : TEXT("A new Round has a Roll Gathering"),
			Test.Active());
		TestEqual(TEXT("with no deadline"), Progress.TurnDeadline, 0.0);
		Test.FinishRollGathering();
		TestNotNull(TEXT("Its first turn starts after the delay"), Test.Active());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModePlayOrderTrackTest, "DynastyOfEras.Game.GameMode.TurnsFollowPlayOrderTrack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModePlayOrderTrackTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(3);
	Test.GameMode->GameRules->PlayOrderTrackPlaces = 3;
	if (!TestTrue(TEXT("Three Players can start a game"), Test.StartGame()))
	{
		return false;
	}

	const FDoEGameProgress& Progress = Test.GameState->GetProgress();
	const TArray<ADoEPlayerState*> RoundOrder = ToRawPtrTArrayUnsafe(Progress.RoundOrder);
	TestEqual(TEXT("The Round's play order holds every Player"), RoundOrder.Num(), 3);
	TestEqual(TEXT("The Play Order Track has the rules' places"), Progress.PlayOrderTrack.Num(), 3);
	if (Progress.PlayOrderTrack.Num() == 3)
	{
		TestEqual(TEXT("Every Player starts stacked on the first place, in the Round's play order"),
			ToRawPtrTArrayUnsafe(Progress.PlayOrderTrack[0].Players), RoundOrder);
		TestEqual(TEXT("The second place is empty"), Progress.PlayOrderTrack[1].Players.Num(), 0);
		TestEqual(TEXT("The last place is empty"), Progress.PlayOrderTrack[2].Players.Num(), 0);
	}
	TestTrue(TEXT("The starting play order is the Round's"), Test.GameState->GetPlayOrder() == RoundOrder);

	TArray<ADoEPlayerState*> Turns;
	for (int32 Turn = 0; Turn < 6; ++Turn)
	{
		Turns.Add(Test.Active());
		Test.GrowActive();
	}
	const TArray<ADoEPlayerState*> Expected = { RoundOrder[0], RoundOrder[1], RoundOrder[2], RoundOrder[0], RoundOrder[1], RoundOrder[2] };
	TestTrue(TEXT("Both Laps take turns in the Round's play order"), Turns == Expected);
	TestEqual(TEXT("Round 2 has started"), Test.GameState->GetProgress().Round, 2);
	Test.FinishRollGathering();
	TestTrue(TEXT("Round 2 starts with the first Player on the track"), Test.Active() == RoundOrder[0]);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeTurnPassesTest, "DynastyOfEras.Game.GameMode.TurnPassesAfterActionDieIsSpent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeTurnPassesTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	ADoEPlayerState* Second = Test.Waiting();
	const float SecondPopulation = Test.Attribute(Second, UDoEAttributeSet::GetPopulationAttribute());

	TestTrue(TEXT("The first Player Grows"), Test.GrowActive().IsActivated());
	TestTrue(TEXT("The turn passes to the second Player"), Test.Active() == Second);
	TestEqual(TEXT("Still Lap 1"), Test.GameState->GetProgress().Lap, 1);
	TestFalse(TEXT("The first Player's turn is closed"), Test.HasTag(First, DoE::Tags::State_Turn_Active));
	TestTrue(TEXT("The second Player's turn is open"), Test.HasTag(Second, DoE::Tags::State_Turn_Active));

	Test.GrowActive();
	TestTrue(TEXT("Lap 2 starts with the first Player again"), Test.Active() == First);
	TestEqual(TEXT("Lap 2"), Test.GameState->GetProgress().Lap, 2);

	Test.GrowActive();
	Test.GrowActive();
	const FDoEGameProgress& Progress = Test.GameState->GetProgress();
	TestEqual(TEXT("Four turns end Round 1"), Progress.Round, 2);
	TestEqual(TEXT("Round 2 starts in Lap 1"), Progress.Lap, 1);
	Test.FinishRollGathering();
	TestTrue(TEXT("The first Player starts every Round of the Era"), Test.Active() == First);
	TestFalse(TEXT("The new Round frees Action Die 1"), Test.HasTag(First, DoE::Tags::State_ActionDie_1_Used));
	TestFalse(TEXT("The new Round frees Action Die 2"), Test.HasTag(First, DoE::Tags::State_ActionDie_2_Used));
	TestEqual(TEXT("Each Player Grew twice"), Test.Attribute(Second, UDoEAttributeSet::GetPopulationAttribute()), SecondPopulation + 4.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeStartingStockTest, "DynastyOfEras.Game.GameMode.PlayersStartWithStartingStock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeStartingStockTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	if (!TestTrue(TEXT("Four Players can start a game"), Test.StartGame()))
	{
		return false;
	}
	const TArray<ADoEPlayerState*>& PlayOrder = Test.GameState->GetPlayOrder();
	for (int32 Position = 0; Position < PlayOrder.Num(); ++Position)
	{
		const ADoEPlayerState* Player = PlayOrder[Position];
		TestEqual(TEXT("Every Player starts with the starting Gold"), Test.Attribute(Player, UDoEAttributeSet::GetGoldAttribute()),
			static_cast<float>(DoE::Rules::StartingGold));
		TestEqual(TEXT("Population follows play order: 1, 2, 3, 4"), Test.Attribute(Player, UDoEAttributeSet::GetPopulationAttribute()),
			static_cast<float>(Position + 1));
		const float Goods = Test.Attribute(Player, UDoEAttributeSet::GetFoodAttribute())
			+ Test.Attribute(Player, UDoEAttributeSet::GetMaterialsAttribute()) + Test.Attribute(Player, UDoEAttributeSet::GetLuxuriesAttribute());
		TestEqual(TEXT("Every Player starts with the starting goods"), Goods, static_cast<float>(DoE::Rules::StartingGoods));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeEraProductionTest, "DynastyOfEras.Game.GameMode.EraEndPaysProduction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeEraProductionTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoETileDefinition* Farm = Test.GameMode->Eras[0]->MarketTiles[0].Tile;
	Farm->Production.Food = 2;
	Farm->Production.Gold = 1;
	Test.StartGame();

	ADoEPlayerState* Producer = Test.GameState->GetPlayOrder()[0];
	ADoEPlayerState* Idle = Test.GameState->GetPlayOrder()[1];
	Producer->GetMutableTerritory()->PlaceTile(DoE::Rules::FHex(1, 0),
		DoE::Rules::FPlacedTile(Farm->GetTileId(), DoE::Rules::ETileCategory::Development, 3));
	const float ProducerFood = Test.Attribute(Producer, UDoEAttributeSet::GetFoodAttribute());
	const float ProducerGold = Test.Attribute(Producer, UDoEAttributeSet::GetGoldAttribute());
	const float IdleFood = Test.Attribute(Idle, UDoEAttributeSet::GetFoodAttribute());

	// Two Rounds of four turns: the Ancient Era is not over yet.
	for (int32 Turn = 0; Turn < 8; ++Turn)
	{
		Test.GrowActive();
	}
	TestEqual(TEXT("Nothing is produced during the Era"), Test.Attribute(Producer, UDoEAttributeSet::GetFoodAttribute()), ProducerFood);

	// The third Round ends the Era.
	for (int32 Turn = 0; Turn < 4; ++Turn)
	{
		Test.GrowActive();
	}
	TestEqual(TEXT("The Classical Era has started"), Test.GameState->GetProgress().Era, EDoEEra::Classical);
	TestEqual(TEXT("The Farm's Food is paid at the Era end"), Test.Attribute(Producer, UDoEAttributeSet::GetFoodAttribute()), ProducerFood + 2.f);
	TestEqual(TEXT("The Farm's Gold is paid at the Era end"), Test.Attribute(Producer, UDoEAttributeSet::GetGoldAttribute()), ProducerGold + 1.f);
	TestEqual(TEXT("A Player without producing tiles gains nothing"), Test.Attribute(Idle, UDoEAttributeSet::GetFoodAttribute()), IdleFood);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeEraEndScoresCultureOnlyTest, "DynastyOfEras.Game.GameMode.EraEndScoresCultureNotScience",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeEraEndScoresCultureOnlyTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->Scoring->CultureRankVictoryPoints = { 3, 2, 1 };
	UDoETileDefinition* Library = Test.AddTile(TEXT("Library"), EDoETileCategory::Building);
	Library->Science = 5;
	UDoETileDefinition* Temple = Test.AddTile(TEXT("Temple"), EDoETileCategory::Building);
	Temple->Culture = 2;
	Test.StartGame();

	ADoEPlayerState* Scholar = Test.GameState->GetPlayOrder()[0];
	ADoEPlayerState* Priest = Test.GameState->GetPlayOrder()[1];
	FDoEGameTestWorld::Place(Scholar, Library, DoE::Rules::FHex(1, 0));
	FDoEGameTestWorld::Place(Priest, Temple, DoE::Rules::FHex(1, 0));
	const float ScholarPoints = Test.Attribute(Scholar, UDoEAttributeSet::GetVictoryPointsAttribute());
	const float PriestPoints = Test.Attribute(Priest, UDoEAttributeSet::GetVictoryPointsAttribute());

	// Three Rounds of four turns end the Ancient Era.
	for (int32 Turn = 0; Turn < 12; ++Turn)
	{
		Test.GrowActive();
	}
	TestEqual(TEXT("The Classical Era has started"), Test.GameState->GetProgress().Era, EDoEEra::Classical);
	TestEqual(TEXT("The highest Culture scores its first place"), Test.Attribute(Priest, UDoEAttributeSet::GetVictoryPointsAttribute()),
		PriestPoints + 3.f);
	TestEqual(TEXT("The highest Science scores nothing"), Test.Attribute(Scholar, UDoEAttributeSet::GetVictoryPointsAttribute()), ScholarPoints);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeEraPassesTest,"DynastyOfEras.Game.GameMode.EraPassesAfterThreeRounds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeEraPassesTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* AncientStarter = Test.GameState->GetProgress().RoundOrder[0];
	Test.GameState->SetMarket({});

	// Three Rounds of four turns each.
	for (int32 Turn = 0; Turn < 12; ++Turn)
	{
		Test.GrowActive();
	}
	const FDoEGameProgress& Progress = Test.GameState->GetProgress();
	TestEqual(TEXT("The Classical Era starts"), Progress.Era, EDoEEra::Classical);
	TestEqual(TEXT("At Round 1"), Progress.Round, 1);
	TestEqual(TEXT("The new Era's Market is dealt and published with its first Round"), Test.GameState->GetMarketSector(1).Num(), 3);
	Test.FinishRollGathering();
	TestTrue(TEXT("With nobody advanced on the Play Order Track, the same Player starts the new Era"), Test.Active() == AncientStarter);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeEraStartShowsNewMarketTest, "DynastyOfEras.Game.GameMode.EraStartedSeesNewMarket",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeEraStartShowsNewMarketTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	UDoETestGameEventRecorder* Recorder = NewObject<UDoETestGameEventRecorder>();
	Recorder->AddToRoot();
	Recorder->Listen(Test.GameState);
	// Empty the published Market, so a listener still seeing the old one would see nothing.
	Test.GameState->SetMarket({});

	for (int32 Turn = 0; Turn < 12; ++Turn)
	{
		Test.GrowActive();
	}

	if (TestEqual(TEXT("The server fires OnEraStarted once for the Classical Era"), Recorder->StartedEras.Num(), 1))
	{
		TestEqual(TEXT("It names the Classical Era"), Recorder->StartedEras[0], EDoEEra::Classical);
		TestEqual(TEXT("A listener already sees the new Era's Market"), Recorder->MarketAtEraStart[0].Num(), 3);
	}
	Recorder->RemoveFromRoot();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeBlackMarketPublishedTest, "DynastyOfEras.Game.GameMode.BlackMarketPublishedEachEra",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeBlackMarketPublishedTest::RunTest(const FString& Parameters)
{
	for (int32 NumPlayers = 2; NumPlayers <= 4; ++NumPlayers)
	{
		FDoEGameTestWorld Test(NumPlayers);
		UDoETestGameEventRecorder* Recorder = NewObject<UDoETestGameEventRecorder>();
		Recorder->AddToRoot();
		Recorder->Listen(Test.GameState);
		Test.StartGame();

		const TArray<FName> Expected = { TEXT("Shrine"), TEXT("Shrine"), TEXT("Shrine"), TEXT("Shrine"), TEXT("Shrine"), TEXT("Shrine"),
			TEXT("Shrine"), TEXT("Shrine") };
		TestEqual(FString::Printf(TEXT("%d Players: the game starts with 8 Black Market tiles published"), NumPlayers),
			Test.GameState->GetBlackMarket(), Expected);
		if (TestEqual(TEXT("The start fires OnBlackMarketChanged once"), Recorder->BlackMarketChanges.Num(), 1))
		{
			TestEqual(TEXT("A listener sees the dealt Black Market"), Recorder->BlackMarketChanges[0].Num(), 8);
		}

		// Empty the published Black Market, so a listener still seeing the old one at the next Era would see nothing.
		Test.GameState->SetBlackMarket({});
		Recorder->BlackMarketChanges.Reset();
		while (Test.GameState->GetProgress().Era == EDoEEra::Ancient)
		{
			Test.GrowActive();
		}
		// OnEraStarted fired for the Ancient Era at the start, then for the Classical Era.
		if (TestEqual(TEXT("The server fires OnEraStarted once for the Classical Era"), Recorder->StartedEras.Num(), 2))
		{
			TestEqual(TEXT("A listener already sees the new Era's Black Market"), Recorder->BlackMarketAtEraStart[1].Num(), 8);
		}
		TestEqual(TEXT("The new Era's Black Market fires OnBlackMarketChanged once"), Recorder->BlackMarketChanges.Num(), 1);

		Test.PlayToGameEnd();
		TestEqual(TEXT("The Black Market is discarded when the game ends"), Test.GameState->GetBlackMarket().Num(), 0);
		Recorder->RemoveFromRoot();
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeBlackMarketReplicatesTest, "DynastyOfEras.Game.GameMode.BlackMarketReplicatesToClients",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeBlackMarketReplicatesTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();

	const FArrayProperty* Property = FindFProperty<FArrayProperty>(ADoEGameState::StaticClass(), TEXT("BlackMarket"));
	if (!TestNotNull(TEXT("The GameState holds the Black Market"), Property))
	{
		return false;
	}
	TestTrue(TEXT("It replicates"), Property->HasAnyPropertyFlags(CPF_Net));

	// A client GameState receives it as the net driver delivers it: the property, then its RepNotify.
	ADoEGameState* Client = Test.World->SpawnActorDeferred<ADoEGameState>(ADoEGameState::StaticClass(), FTransform::Identity);
	Client->SwapRoles();
	Client->FinishSpawning(FTransform::Identity);
	UDoETestGameEventRecorder* Recorder = NewObject<UDoETestGameEventRecorder>();
	Recorder->AddToRoot();
	Recorder->Listen(Client);
	const TArray<FName> Published = Test.GameState->GetBlackMarket();
	Property->CopyCompleteValue(Property->ContainerPtrToValuePtr<void>(Client), &Published);
	Client->ProcessEvent(Client->FindFunctionChecked(Property->RepNotifyFunc), nullptr);

	TestEqual(TEXT("The client shows the server's Black Market"), Client->GetBlackMarket(), Published);
	if (TestEqual(TEXT("The client fires OnBlackMarketChanged when it arrives"), Recorder->BlackMarketChanges.Num(), 1))
	{
		TestEqual(TEXT("A client listener sees the arrived Black Market"), Recorder->BlackMarketChanges[0], Published);
	}
	Recorder->RemoveFromRoot();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeTimeoutRepairsUsedDiceTest, "DynastyOfEras.Game.GameMode.TimeoutEndsTurnWithUnexpectedUsedDice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeTimeoutRepairsUsedDiceTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	// Both Action Dice used in Lap 1: no turn can leave this state through an action.
	Player->MarkActionDieUsed(1);
	Player->MarkActionDieUsed(2);

	Test.TimeOutActive();

	TestFalse(TEXT("The timeout still ends the turn"), Test.Active() == Player);
	TestEqual(TEXT("The game goes on in Lap 1"), Test.GameState->GetProgress().Lap, 1);
	Test.GrowActive();
	TestTrue(TEXT("Lap 2 comes back to the Player"), Test.Active() == Player);
	TestTrue(TEXT("Their Action Die 2 is free for Lap 2"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Grow,
		Test.Die(2).MakeHandle()).IsActivated());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeAcquirePublishesMarketTest, "DynastyOfEras.Game.GameMode.AcquirePublishesMarket",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeAcquirePublishesMarketTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const int32 DieValue = FMath::RoundToInt32(Test.Attribute(Player, UDoEAttributeSet::GetActionDie1Attribute()));

	FDoEActionTargetData Acquire = Test.Die(1);
	Acquire.MarketSector = DieValue;
	Acquire.MarketTile = TEXT("Farm");
	TestTrue(TEXT("The active Player Acquires from the Sector of their Action Die"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Acquire, Acquire.MakeHandle()).IsActivated());
	TestEqual(TEXT("The published Sector lost the tile"), Test.GameState->GetMarketSector(DieValue).Num(), 2);
	TestFalse(TEXT("Acquiring spent the turn"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeTimerTest, "DynastyOfEras.Game.GameMode.TurnTimesOutAfterActionTimeLimit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeTimerTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const float PopulationBefore = Test.Attribute(Player, UDoEAttributeSet::GetPopulationAttribute());

	// A timer set this frame starts counting on the timer manager's next tick.
	Test.AdvanceTimers(0.f);
	Test.AdvanceTimers(Test.GameMode->ActionTimeLimitSeconds - 1.f);
	TestTrue(TEXT("Before the time limit the turn is still running"), Test.Active() == Player);

	Test.AdvanceTimers(2.f);
	TestFalse(TEXT("At the time limit the turn passes"), Test.Active() == Player);
	TestEqual(TEXT("The timed-out Player Grew by default"), Test.Attribute(Player, UDoEAttributeSet::GetPopulationAttribute()),
		PopulationBefore + 2.f);
	TestTrue(TEXT("The timed-out turn spent the lowest unused Action Die"), Test.HasTag(Player, DoE::Tags::State_ActionDie_1_Used));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeTimeoutGoldenAgeTest, "DynastyOfEras.Game.GameMode.TimeoutTakesGoldenAgeAsGold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeTimeoutGoldenAgeTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	if (!TestTrue(TEXT("The game starts"), Test.GameMode->StartDynastyGame()))
	{
		return false;
	}
	// The Round's roll brings the first Player a Golden Age, so it is pending when their turn starts.
	ADoEPlayerState* Player = Test.GameState->GetPlayOrder()[0];
	FDoEGameTestWorld::RollGoldenAge(Player);
	Test.FinishRollGathering();
	const float GoldBefore = Test.GoldOf(Player);
	const float PopulationBefore = Test.Attribute(Player, UDoEAttributeSet::GetPopulationAttribute());
	const float ChoiceLimit = Test.GameMode->GoldenAgeChoiceTimeLimitSeconds;
	TestTrue(TEXT("The choice has less time than an action"), ChoiceLimit < Test.GameMode->ActionTimeLimitSeconds);
	TestEqual(TEXT("The published deadline is the choice's"), Test.GameState->GetProgress().TurnDeadline,
		Test.GameState->GetServerWorldTimeSeconds() + ChoiceLimit, 0.01);

	// A timer set this frame starts counting on the timer manager's next tick.
	Test.AdvanceTimers(0.f);
	Test.AdvanceTimers(ChoiceLimit - 1.f);
	TestTrue(TEXT("Before the choice's time limit the Golden Age is still pending"), Player->IsGoldenAgePending());

	Test.AdvanceTimers(2.f);
	TestFalse(TEXT("At the choice's time limit the Golden Age is no longer pending"), Player->IsGoldenAgePending());
	TestEqual(TEXT("A Player who does not choose in time gets the Gold"), Test.GoldOf(Player), GoldBefore + 2.f);
	TestFalse(TEXT("No Bonus Lap is chosen for them"), Player->HasChosenBonusLap());
	TestEqual(TEXT("No action is taken for them"), Test.Attribute(Player, UDoEAttributeSet::GetPopulationAttribute()),
		PopulationBefore);
	TestTrue(TEXT("Their turn goes on"), Test.Active() == Player);

	// The turn's own action timer starts once the choice is made.
	Test.AdvanceTimers(0.f);
	Test.AdvanceTimers(Test.GameMode->ActionTimeLimitSeconds - 1.f);
	TestTrue(TEXT("The turn then has the full action time"), Test.Active() == Player);
	Test.AdvanceTimers(2.f);
	TestEqual(TEXT("When it runs out the Player Grows"), Test.Attribute(Player, UDoEAttributeSet::GetPopulationAttribute()),
		PopulationBefore + 2.f);
	TestFalse(TEXT("The turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeGoldenAgeChoiceStartsActionTimerTest, "DynastyOfEras.Game.GameMode.GoldenAgeChoiceStartsTheActionTimer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeGoldenAgeChoiceStartsActionTimerTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	if (!TestTrue(TEXT("The game starts"), Test.GameMode->StartDynastyGame()))
	{
		return false;
	}
	ADoEPlayerState* Player = Test.GameState->GetPlayOrder()[0];
	FDoEGameTestWorld::RollGoldenAge(Player);
	Test.FinishRollGathering();
	const float GoldBefore = Test.GoldOf(Player);

	Test.AdvanceTimers(0.f);
	Test.AdvanceTimers(Test.GameMode->GoldenAgeChoiceTimeLimitSeconds - 1.f);
	TestTrue(TEXT("The Player chooses a Bonus Lap in time"),
		FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::BonusLap).IsActivated());
	TestEqual(TEXT("The published deadline is now the action's"), Test.GameState->GetProgress().TurnDeadline,
		Test.GameState->GetServerWorldTimeSeconds() + Test.GameMode->ActionTimeLimitSeconds, 0.01);

	Test.AdvanceTimers(0.f);
	Test.AdvanceTimers(Test.GameMode->ActionTimeLimitSeconds - 1.f);
	TestTrue(TEXT("The choice's time limit no longer applies"), Test.Active() == Player);
	TestEqual(TEXT("The Bonus Lap choice adds no Gold"), Test.GoldOf(Player), GoldBefore);
	TestTrue(TEXT("The Bonus Lap stays chosen"), Player->HasChosenBonusLap());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeNoGoldenAgeNoChoiceTimeTest, "DynastyOfEras.Game.GameMode.TurnWithoutGoldenAgeHasNoChoiceTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeNoGoldenAgeNoChoiceTimeTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	if (!TestTrue(TEXT("The game starts"), Test.GameMode->StartDynastyGame()))
	{
		return false;
	}
	ADoEPlayerState* Player = Test.GameState->GetPlayOrder()[0];
	DoE::Rules::FActionDiceRoll Roll;
	Roll[0] = 2;
	Roll[1] = 5;
	Player->ApplyActionDiceRoll(Roll);
	Test.FinishRollGathering();

	TestEqual(TEXT("A turn without a Golden Age starts with the action's deadline"), Test.GameState->GetProgress().TurnDeadline,
		Test.GameState->GetServerWorldTimeSeconds() + Test.GameMode->ActionTimeLimitSeconds, 0.01);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeGameOverTest, "DynastyOfEras.Game.GameMode.LastTurnEndsGame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeGameOverTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	TMap<const APlayerState*, float> StartingPopulation;
	for (const APlayerState* Player : Test.GameState->PlayerArray)
	{
		StartingPopulation.Add(Player, Test.Attribute(Cast<ADoEPlayerState>(Player), UDoEAttributeSet::GetPopulationAttribute()));
	}

	// 5 Eras x 3 Rounds x 2 Laps x 2 Players.
	for (int32 Turn = 0; Turn < 60; ++Turn)
	{
		Test.TimeOutActive();
	}

	const FDoEGameProgress& Progress = Test.GameState->GetProgress();
	TestEqual(TEXT("The game is over"), Progress.Phase, EDoEGamePhase::GameOver);
	TestNull(TEXT("Nobody is active"), Progress.ActivePlayer.Get());
	TestEqual(TEXT("No turn is running"), Progress.TurnDeadline, 0.0);
	TestTrue(TEXT("The winners are published"), Test.GameState->GetWinners().Num() >= 1);
	for (APlayerState* Player : Test.GameState->PlayerArray)
	{
		const ADoEPlayerState* DoEPlayer = Cast<ADoEPlayerState>(Player);
		TestFalse(TEXT("No turn is open"), Test.HasTag(DoEPlayer, DoE::Tags::State_Turn_Active));
		TestEqual(TEXT("Every Player Grew in each of their 30 turns"), Test.Attribute(DoEPlayer, UDoEAttributeSet::GetPopulationAttribute()),
			StartingPopulation[Player] + 60.f);
	}

	Test.TimeOutActive();
	TestEqual(TEXT("A timeout after the game changes nothing"), Progress.Phase, EDoEGamePhase::GameOver);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeStartNeedsPlayersTest, "DynastyOfEras.Game.GameMode.StartNeedsTwoPlayers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeStartNeedsPlayersTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(1);
	TestFalse(TEXT("One Player cannot start a game"), Test.StartGame());
	TestEqual(TEXT("Nothing is in progress"), Test.GameState->GetProgress().Phase, EDoEGamePhase::WaitingToStart);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeStartNeedsTrackPlacesTest, "DynastyOfEras.Game.GameMode.StartNeedsPlayOrderTrackPlaces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeStartNeedsTrackPlacesTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->GameRules->PlayOrderTrackPlaces = 0;
	TestFalse(TEXT("The rules data's Play Order Track needs a place"), Test.StartGame());
	TestEqual(TEXT("Nothing is in progress"), Test.GameState->GetProgress().Phase, EDoEGamePhase::WaitingToStart);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeSeatsTest, "DynastyOfEras.Game.GameMode.SeatsFollowStartingPlayOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeSeatsTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	for (APlayerState* Player : Test.GameState->PlayerArray)
	{
		TestEqual(TEXT("Before the start no Player has a Seat"), Cast<ADoEPlayerState>(Player)->GetSeat(), INDEX_NONE);
	}
	if (!TestTrue(TEXT("Four Players can start a game"), Test.StartGame()))
	{
		return false;
	}

	// The test palette: red, green, blue, yellow (FDoEGameTestWorld).
	const FLinearColor Palette[] = { FLinearColor::Red, FLinearColor::Green, FLinearColor::Blue, FLinearColor::Yellow };
	const TArray<ADoEPlayerState*>& PlayOrder = Test.GameState->GetPlayOrder();
	TestEqual(TEXT("All four Players are in the play order"), PlayOrder.Num(), 4);
	for (int32 Position = 0; Position < PlayOrder.Num(); ++Position)
	{
		TestEqual(FString::Printf(TEXT("Player %d in the starting play order sits in Seat %d"), Position + 1, Position),
			PlayOrder[Position]->GetSeat(), Position);
		TestEqual(FString::Printf(TEXT("Seat %d wears the palette's color %d"), Position, Position),
			PlayOrder[Position]->GetPlayerColor(), Palette[Position]);
	}
	TestFalse(TEXT("A Seat is given only once"), PlayOrder[0]->AssignSeat(3, FLinearColor::Black));
	TestEqual(TEXT("and stays as it was"), PlayOrder[0]->GetSeat(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeSeatsWithoutPaletteTest, "DynastyOfEras.Game.GameMode.SeatsWithoutPaletteAreWhite",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeSeatsWithoutPaletteTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->PlayerColors = nullptr;
	if (!TestTrue(TEXT("A game starts without a palette"), Test.StartGame()))
	{
		return false;
	}
	for (ADoEPlayerState* Player : Test.GameState->GetPlayOrder())
	{
		TestTrue(TEXT("Every Player still gets a Seat"), Player->GetSeat() != INDEX_NONE);
		TestEqual(TEXT("and wears white"), Player->GetPlayerColor(), FLinearColor::White);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeBonusLapTurnTest, "DynastyOfEras.Game.GameMode.BonusLap.ChosenBonusLapGivesATurnAfterLap2",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeBonusLapTurnTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Chooser = Test.Active();
	ADoEPlayerState* Other = Test.Waiting();
	FDoEGameTestWorld::RollGoldenAge(Chooser);

	TestEqual(TEXT("Before the choice the Player cannot Grow"),
		Chooser->HandleActionOnServer(DoE::Tags::Event_Action_Grow, FDoEGameTestWorld::Die(1).MakeHandle()).Rejection,
		EDoEActionRejection::GoldenAgeChoicePending);
	TestTrue(TEXT("The Player takes the Golden Age as a Bonus Lap turn"),
		FDoEGameTestWorld::ClaimGoldenAge(Chooser, EDoEGoldenAgeChoice::BonusLap).IsActivated());
	TestTrue(TEXT("The claim keeps the turn"), Test.Active() == Chooser);

	// Lap 1 and Lap 2 for both Players.
	for (int32 Turn = 0; Turn < 4; ++Turn)
	{
		Test.GrowActive();
	}

	const FDoEGameProgress& Progress = Test.GameState->GetProgress();
	TestEqual(TEXT("The Bonus Lap stays in Round 1"), Progress.Round, 1);
	TestTrue(TEXT("The Player who chose it takes the Bonus Lap turn"), Test.Active() == Chooser);
	TestTrue(TEXT("It is a Bonus Lap turn"), Chooser->IsBonusLapTurn());
	TestFalse(TEXT("The other Player is not on a Bonus Lap turn"), Other->IsBonusLapTurn());
	TestFalse(TEXT("The new Action Die is free"), Test.HasTag(Chooser, DoE::Tags::State_ActionDie_1_Used));
	TestTrue(TEXT("Action Die 2 is used"), Test.HasTag(Chooser, DoE::Tags::State_ActionDie_2_Used));
	const float Die = Test.Attribute(Chooser, UDoEAttributeSet::GetActionDie1Attribute());
	TestTrue(TEXT("The new Action Die shows a face"), Die >= 1.f && Die <= 6.f);

	FDoEActionTargetData Acquire = FDoEGameTestWorld::Die(1);
	Acquire.MarketSector = static_cast<uint8>(Die);
	Acquire.MarketTile = TEXT("Farm");
	TestEqual(TEXT("The Bonus Lap turn cannot Acquire"),
		Chooser->HandleActionOnServer(DoE::Tags::Event_Action_Acquire, Acquire.MakeHandle()).Rejection, EDoEActionRejection::NoAcquireInBonusLap);
	TestTrue(TEXT("The Bonus Lap turn Grows with the new die"), Test.GrowActive().IsActivated());

	TestEqual(TEXT("The Round ends after the Bonus Lap"), Test.GameState->GetProgress().Round, 2);
	Test.FinishRollGathering();
	TestFalse(TEXT("The next Round's roll ends the Bonus Lap turn"), Chooser->IsBonusLapTurn());
	TestFalse(TEXT("The next Round's roll drops the Bonus Lap choice"), Chooser->HasChosenBonusLap());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameModeGoldNoBonusLapTest, "DynastyOfEras.Game.GameMode.BonusLap.GoldGivesNoBonusLapTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameModeGoldNoBonusLapTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Chooser = Test.Active();
	FDoEGameTestWorld::RollGoldenAge(Chooser);
	FDoEGameTestWorld::ClaimGoldenAge(Chooser, EDoEGoldenAgeChoice::Gold);

	for (int32 Turn = 0; Turn < 4; ++Turn)
	{
		Test.GrowActive();
	}
	TestEqual(TEXT("Round 2 follows Lap 2 at once"), Test.GameState->GetProgress().Round, 2);
	TestFalse(TEXT("Nobody takes a Bonus Lap turn"), Chooser->IsBonusLapTurn());
	return true;
}

#endif
