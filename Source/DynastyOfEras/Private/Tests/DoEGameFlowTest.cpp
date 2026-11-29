#include "Misc/AutomationTest.h"
#include "Rules/DoEGameFlow.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace DoE::Rules;

namespace
{
	/** Five Eras in order; each brings its own tile type, PoolSize copies, so Market contents name their Era. */
	TArray<FEraSpec> MakeEras(int32 PoolSize = 40)
	{
		const TCHAR* TileIds[] = { TEXT("AncientTile"), TEXT("ClassicalTile"), TEXT("MedievalTile"), TEXT("RenaissanceTile"), TEXT("IndustrialTile") };
		TArray<FEraSpec> Eras;
		for (int32 Index = 0; Index < FGameFlow::NumEras; ++Index)
		{
			FEraSpec& Era = Eras.AddDefaulted_GetRef();
			Era.Era = static_cast<EEra>(Index);
			Era.MarketTiles.Add({ FName(TileIds[Index]), PoolSize });
		}
		return Eras;
	}

	const FUsedActionDice NoneUsed(false, false);
	const FUsedActionDice Die1Used(true, false);
	const FUsedActionDice Die2Used(false, true);
	const FUsedActionDice BothUsed(true, true);

	/** The Used Action Dice a Player reports at the end of a turn in the given Lap: one Action Die spent per Lap, die 1 first. */
	FUsedActionDice UsedAfterLap(int32 Lap)
	{
		return Lap >= 2 ? BothUsed : Die1Used;
	}

	/** Plays the active Player's turn as the GAS layer would: roll if the Round has not been rolled yet, then spend one Action Die. */
	TOptional<ETurnEnd> PlayTurn(FGameFlow& Flow)
	{
		Flow.RollActionDice();
		return Flow.EndTurn(Flow.GetActivePlayer(), UsedAfterLap(Flow.GetLap()));
	}

	/** Plays every turn of the current Era. */
	void PlayEra(FGameFlow& Flow)
	{
		const EEra Era = Flow.GetEra();
		while (!Flow.IsGameOver() && Flow.GetEra() == Era)
		{
			PlayTurn(Flow);
		}
	}

	void PlayToEnd(FGameFlow& Flow)
	{
		while (!Flow.IsGameOver())
		{
			PlayTurn(Flow);
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowStartTest, "DynastyOfEras.Rules.GameFlow.Start",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowStartTest::RunTest(const FString& Parameters)
{
	for (int32 NumPlayers = FGameFlow::MinPlayers; NumPlayers <= FGameFlow::MaxPlayers; ++NumPlayers)
	{
		TOptional<FGameFlow> Started = FGameFlow::Start(NumPlayers, MakeEras(), 7);
		if (!TestTrue(FString::Printf(TEXT("%d Players can start a game"), NumPlayers), Started.IsSet()))
		{
			continue;
		}
		FGameFlow& Flow = Started.GetValue();

		TestEqual(TEXT("The game starts in the Ancient Era"), Flow.GetEra(), EEra::Ancient);
		TestEqual(TEXT("The game starts in Round 1"), Flow.GetRound(), 1);
		TestEqual(TEXT("The game starts on Lap 1"), Flow.GetLap(), 1);
		TestFalse(TEXT("The game is not over"), Flow.IsGameOver());

		TArray<int32> SortedOrder = Flow.GetPlayOrder();
		SortedOrder.Sort();
		TArray<int32> AllPlayers;
		for (int32 Player = 0; Player < NumPlayers; ++Player)
		{
			AllPlayers.Add(Player);
		}
		TestEqual(TEXT("The play order holds every Player once"), SortedOrder, AllPlayers);
		TestEqual(TEXT("The first in play order starts"), Flow.GetActivePlayer(), Flow.GetPlayOrder()[0]);

		const TArray<FActionDiceRoll> Roll = Flow.RollActionDice();
		TestEqual(TEXT("A roll holds one pair of Action Dice per Player"), Roll.Num(), NumPlayers);
		for (const FActionDiceRoll& PlayerRoll : Roll)
		{
			for (int32 Value : PlayerRoll)
			{
				TestTrue(TEXT("Every Action Die lands on a face"), Value >= ActionDieMin && Value <= ActionDieMax);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowRejectsBadStartTest, "DynastyOfEras.Rules.GameFlow.RejectsBadStart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowRejectsBadStartTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("1 Player cannot start a game"), FGameFlow::Start(1, MakeEras(), 7).IsSet());
	TestFalse(TEXT("5 Players cannot start a game"), FGameFlow::Start(5, MakeEras(), 7).IsSet());

	TArray<FEraSpec> Missing = MakeEras();
	Missing.Pop();
	TestFalse(TEXT("Four Eras cannot start a game"), FGameFlow::Start(2, Missing, 7).IsSet());

	TArray<FEraSpec> Swapped = MakeEras();
	Swapped.Swap(1, 2);
	TestFalse(TEXT("Eras out of order cannot start a game"), FGameFlow::Start(2, Swapped, 7).IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowRollOncePerRoundTest, "DynastyOfEras.Rules.GameFlow.RollOncePerRound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowRollOncePerRoundTest::RunTest(const FString& Parameters)
{
	FGameFlow Flow = FGameFlow::Start(2, MakeEras(), 7).GetValue();
	const TArray<int32> Order = Flow.GetPlayOrder();

	TestFalse(TEXT("No turn ends before the Round is rolled"), Flow.EndTurn(Order[0], Die1Used).IsSet());
	TestEqual(TEXT("The Round is rolled once"), Flow.RollActionDice().Num(), 2);
	TestEqual(TEXT("A second roll in the same Round is refused"), Flow.RollActionDice().Num(), 0);

	while (Flow.GetRound() == 1)
	{
		Flow.EndTurn(Flow.GetActivePlayer(), UsedAfterLap(Flow.GetLap()));
	}
	TestFalse(TEXT("A new Round must be rolled before its first turn ends"), Flow.EndTurn(Order[0], Die1Used).IsSet());
	TestEqual(TEXT("A new Round is rolled again"), Flow.RollActionDice().Num(), 2);
	TestEqual(TEXT("Its first turn can then end"), Flow.EndTurn(Order[0], Die1Used), TOptional<ETurnEnd>(ETurnEnd::NextTurn));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowTurnsTest, "DynastyOfEras.Rules.GameFlow.Turns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowTurnsTest::RunTest(const FString& Parameters)
{
	FGameFlow Flow = FGameFlow::Start(3, MakeEras(), 7).GetValue();
	const TArray<int32> Order = Flow.GetPlayOrder();
	Flow.RollActionDice();

	TestFalse(TEXT("A Player cannot end someone else's turn"), Flow.EndTurn(Order[1], Die1Used).IsSet());
	TestFalse(TEXT("A turn cannot end before an Action Die is spent"), Flow.EndTurn(Order[0], NoneUsed).IsSet());
	TestFalse(TEXT("A turn spends only one Action Die"), Flow.EndTurn(Order[0], BothUsed).IsSet());
	TestEqual(TEXT("A rejected turn end changes nothing"), Flow.GetActivePlayer(), Order[0]);

	// Lap 1: each Player in play order spends one Action Die.
	TestEqual(TEXT("The first Player ends a turn having spent Action Die 1"), Flow.EndTurn(Order[0], Die1Used), TOptional<ETurnEnd>(ETurnEnd::NextTurn));
	TestEqual(TEXT("The turn passes to the next Player"), Flow.GetActivePlayer(), Order[1]);
	TestEqual(TEXT("The second Player may spend Action Die 2 first"), Flow.EndTurn(Order[1], Die2Used), TOptional<ETurnEnd>(ETurnEnd::NextTurn));
	TestEqual(TEXT("The third Player ends Lap 1"), Flow.EndTurn(Order[2], Die1Used), TOptional<ETurnEnd>(ETurnEnd::NextTurn));

	// Lap 2: the same order again, each spending the remaining Action Die.
	TestEqual(TEXT("Lap 2 follows Lap 1"), Flow.GetLap(), 2);
	TestEqual(TEXT("Lap 2 starts with the same Player"), Flow.GetActivePlayer(), Order[0]);
	TestFalse(TEXT("A Lap 2 turn cannot end without spending the remaining Action Die"), Flow.EndTurn(Order[0], Die1Used).IsSet());
	TestEqual(TEXT("The first Player spends the remaining Action Die"), Flow.EndTurn(Order[0], BothUsed), TOptional<ETurnEnd>(ETurnEnd::NextTurn));
	TestEqual(TEXT("The second Player spends the remaining Action Die"), Flow.EndTurn(Order[1], BothUsed), TOptional<ETurnEnd>(ETurnEnd::NextTurn));
	TestEqual(TEXT("Still Round 1 before the last turn"), Flow.GetRound(), 1);
	TestEqual(TEXT("The last turn of a Round starts the next Round"), Flow.EndTurn(Order[2], BothUsed), TOptional<ETurnEnd>(ETurnEnd::NextRound));

	TestEqual(TEXT("Round 2 follows"), Flow.GetRound(), 2);
	TestEqual(TEXT("Round 2 starts on Lap 1"), Flow.GetLap(), 1);
	TestEqual(TEXT("Still the Ancient Era"), Flow.GetEra(), EEra::Ancient);
	TestEqual(TEXT("The same Player starts every Round of an Era"), Flow.GetActivePlayer(), Order[0]);
	Flow.RollActionDice();
	TestEqual(TEXT("Round 2's first turn expects freshly freed Action Dice"), Flow.EndTurn(Order[0], Die1Used), TOptional<ETurnEnd>(ETurnEnd::NextTurn));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowFullGameTest, "DynastyOfEras.Rules.GameFlow.FullGame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowFullGameTest::RunTest(const FString& Parameters)
{
	for (int32 NumPlayers = FGameFlow::MinPlayers; NumPlayers <= FGameFlow::MaxPlayers; ++NumPlayers)
	{
		FGameFlow Flow = FGameFlow::Start(NumPlayers, MakeEras(), 11).GetValue();
		const TArray<int32> Order = Flow.GetPlayOrder();
		int32 Mismatches = 0;

		for (int32 EraIndex = 0; EraIndex < FGameFlow::NumEras; ++EraIndex)
		{
			for (int32 Round = 1; Round <= FGameFlow::RoundsPerEra; ++Round)
			{
				Flow.RollActionDice();
				for (int32 Lap = 1; Lap <= ActionDicePerPlayer; ++Lap)
				{
					for (int32 Turn = 0; Turn < NumPlayers; ++Turn)
					{
						// The start Player moves one place along the play order each Era.
						const int32 Expected = Order[(EraIndex + Turn) % NumPlayers];
						const bool bLastTurnOfRound = Lap == ActionDicePerPlayer && Turn == NumPlayers - 1;
						const ETurnEnd ExpectedEnd = !bLastTurnOfRound ? ETurnEnd::NextTurn
							: Round < FGameFlow::RoundsPerEra ? ETurnEnd::NextRound
							: EraIndex < FGameFlow::NumEras - 1 ? ETurnEnd::NextEra
							: ETurnEnd::GameOver;

						if (Flow.GetEra() != static_cast<EEra>(EraIndex) || Flow.GetRound() != Round || Flow.GetLap() != Lap
							|| Flow.GetActivePlayer() != Expected || Flow.EndTurn(Expected, UsedAfterLap(Lap)) != TOptional<ETurnEnd>(ExpectedEnd))
						{
							++Mismatches;
							AddError(FString::Printf(TEXT("%d Players: unexpected state at Era %d, Round %d, Lap %d, turn %d"),
								NumPlayers, EraIndex, Round, Lap, Turn));
						}
						if (Mismatches > 3)
						{
							return false;
						}
					}
				}
			}
		}

		TestTrue(FString::Printf(TEXT("%d Players: the game ends after the third Round of the fifth Era"), NumPlayers), Flow.IsGameOver());
		TestEqual(TEXT("Nobody is active after the game"), Flow.GetActivePlayer(), INDEX_NONE);
		TestFalse(TEXT("No turn can end after the game"), Flow.EndTurn(Order[0], Die1Used).IsSet());
		TestEqual(TEXT("Nobody rolls after the game"), Flow.RollActionDice().Num(), 0);
	}
	return true;
}

namespace
{
	/** Every tile in the six Market Sectors, after checking each Sector holds ExpectedPerSector tiles. */
	TArray<FName> CheckAndCollectMarket(FAutomationTestBase& Test, const FGameFlow& Flow, int32 ExpectedPerSector)
	{
		TArray<FName> All;
		for (int32 Sector = 1; Sector <= FGameFlow::NumMarketSectors; ++Sector)
		{
			const TConstArrayView<FName> Tiles = Flow.GetMarketSector(Sector);
			Test.TestEqual(FString::Printf(TEXT("Market Sector %d holds %d tiles"), Sector, ExpectedPerSector), Tiles.Num(), ExpectedPerSector);
			All.Append(Tiles.GetData(), Tiles.Num());
		}
		return All;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowMarketTest, "DynastyOfEras.Rules.GameFlow.Market",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowMarketTest::RunTest(const FString& Parameters)
{
	for (int32 NumPlayers = FGameFlow::MinPlayers; NumPlayers <= FGameFlow::MaxPlayers; ++NumPlayers)
	{
		FGameFlow Flow = FGameFlow::Start(NumPlayers, MakeEras(), 3).GetValue();
		// Each Sector holds one tile more than there are Players.
		const int32 PerSector = NumPlayers + 1;

		for (const FName& Tile : CheckAndCollectMarket(*this, Flow, PerSector))
		{
			TestEqual(TEXT("The Ancient Market holds only Ancient tiles"), Tile, FName(TEXT("AncientTile")));
		}

		PlayEra(Flow);
		for (const FName& Tile : CheckAndCollectMarket(*this, Flow, PerSector))
		{
			TestEqual(TEXT("A new Era replaces the Market with its own tiles"), Tile, FName(TEXT("ClassicalTile")));
		}

		PlayToEnd(Flow);
		TestEqual(TEXT("The Market is discarded when the game ends"), Flow.GetMarketSector(1).Num(), 0);
	}

	const FGameFlow Flow = FGameFlow::Start(2, MakeEras(), 3).GetValue();
	TestEqual(TEXT("There is no Market Sector 0"), Flow.GetMarketSector(0).Num(), 0);
	TestEqual(TEXT("There is no Market Sector 7"), Flow.GetMarketSector(7).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowMarketDrawsFromPoolTest, "DynastyOfEras.Rules.GameFlow.MarketDrawsFromPool",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowMarketDrawsFromPoolTest::RunTest(const FString& Parameters)
{
	// 2 Players need 18 tiles: a pool of exactly 18 is dealt out whole, whatever the shuffle.
	TArray<FEraSpec> Eras = MakeEras();
	Eras[0].MarketTiles = { { TEXT("Farm"), 10 }, { TEXT("Mine"), 7 }, { TEXT("Wonder"), 1 } };
	const FGameFlow Flow = FGameFlow::Start(2, Eras, 5).GetValue();

	TMap<FName, int32> Counts;
	for (const FName& Tile : CheckAndCollectMarket(*this, Flow, 3))
	{
		++Counts.FindOrAdd(Tile);
	}
	TestEqual(TEXT("Every Farm is dealt"), Counts.FindRef(TEXT("Farm")), 10);
	TestEqual(TEXT("Every Mine is dealt"), Counts.FindRef(TEXT("Mine")), 7);
	TestEqual(TEXT("The Wonder is dealt"), Counts.FindRef(TEXT("Wonder")), 1);

	Eras[0].MarketTiles = { { TEXT("Farm"), 17 } };
	TestFalse(TEXT("An Era too small to fill the Market cannot start a game"), FGameFlow::Start(2, Eras, 5).IsSet());
	// 4 Players need 30 tiles; only the last Era is short.
	TArray<FEraSpec> ShortLastEra = MakeEras();
	ShortLastEra[4].MarketTiles = { { TEXT("Factory"), 29 } };
	TestTrue(TEXT("3 Players need only 24 tiles"), FGameFlow::Start(3, ShortLastEra, 5).IsSet());
	TestFalse(TEXT("Every Era is checked, not only the first"), FGameFlow::Start(4, ShortLastEra, 5).IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowTimeoutDieTest, "DynastyOfEras.Rules.GameFlow.TimeoutDie",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowTimeoutDieTest::RunTest(const FString& Parameters)
{
	FGameFlow Flow = FGameFlow::Start(2, MakeEras(), 7).GetValue();
	const TArray<int32> Order = Flow.GetPlayOrder();
	Flow.RollActionDice();

	// A timed-out turn spends one Action Die, like any other turn.
	TestEqual(TEXT("Lap 1 with both Action Dice free: spend Action Die 1"), Flow.GetTimeoutDie(NoneUsed), TOptional<int32>(1));
	TestFalse(TEXT("Lap 1 with an Action Die already spent is not a legal state"), Flow.GetTimeoutDie(Die1Used).IsSet());

	Flow.EndTurn(Order[0], Die1Used);
	Flow.EndTurn(Order[1], Die2Used);
	TestEqual(TEXT("Lap 2 with Action Die 1 used: spend Action Die 2"), Flow.GetTimeoutDie(Die1Used), TOptional<int32>(2));
	TestEqual(TEXT("Lap 2 with Action Die 2 used: spend Action Die 1"), Flow.GetTimeoutDie(Die2Used), TOptional<int32>(1));
	TestFalse(TEXT("Lap 2 with no Action Die used is not a legal state"), Flow.GetTimeoutDie(NoneUsed).IsSet());
	TestFalse(TEXT("With both used, there is no Action Die to spend"), Flow.GetTimeoutDie(BothUsed).IsSet());

	PlayToEnd(Flow);
	TestFalse(TEXT("No turn times out after the game"), Flow.GetTimeoutDie(NoneUsed).IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEUsedActionDiceTest, "DynastyOfEras.Rules.ActionDie.UsedActionDice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEUsedActionDiceTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("None used: first unused is Action Die 1"), NoneUsed.FirstUnused(), TOptional<int32>(1));
	TestEqual(TEXT("Action Die 1 used: first unused is Action Die 2"), Die1Used.FirstUnused(), TOptional<int32>(2));
	TestEqual(TEXT("Action Die 2 used: first unused is Action Die 1"), Die2Used.FirstUnused(), TOptional<int32>(1));
	TestFalse(TEXT("Both used: none unused"), BothUsed.FirstUnused().IsSet());
	TestEqual(TEXT("Counts used Action Dice"), BothUsed.NumUsed(), 2);
	TestFalse(TEXT("There is no Action Die 3"), BothUsed.IsUsed(3));
	return true;
}

namespace
{
	/** Everything random in a whole game: the play order, then every Round's Action Die roll and the Market at that point. */
	TArray<FString> RecordGame(int32 NumPlayers, int32 Seed)
	{
		// Two tile types per Era, so the Market's shuffle shows in which Sector each lands.
		TArray<FEraSpec> Eras = MakeEras(20);
		for (FEraSpec& Era : Eras)
		{
			Era.MarketTiles.Add({ FName(*FString::Printf(TEXT("Other%d"), static_cast<int32>(Era.Era))), 20 });
		}

		FGameFlow Flow = FGameFlow::Start(NumPlayers, Eras, Seed).GetValue();
		TArray<FString> Record;
		for (int32 Player : Flow.GetPlayOrder())
		{
			Record.Add(FString::Printf(TEXT("order %d"), Player));
		}
		while (!Flow.IsGameOver())
		{
			// Rolling more than once per Round is refused, so extra calls cannot shift the stream.
			for (const FActionDiceRoll& PlayerRoll : Flow.RollActionDice())
			{
				Record.Add(FString::Printf(TEXT("Action Dice %d %d"), PlayerRoll[0], PlayerRoll[1]));
			}
			for (int32 Sector = 1; Sector <= FGameFlow::NumMarketSectors; ++Sector)
			{
				for (const FName& Tile : Flow.GetMarketSector(Sector))
				{
					Record.Add(Tile.ToString());
				}
			}
			PlayTurn(Flow);
		}
		return Record;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowSeedTest, "DynastyOfEras.Rules.GameFlow.Seed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowSeedTest::RunTest(const FString& Parameters)
{
	for (int32 NumPlayers = FGameFlow::MinPlayers; NumPlayers <= FGameFlow::MaxPlayers; ++NumPlayers)
	{
		TestEqual(FString::Printf(TEXT("%d Players: the same seed replays the same game"), NumPlayers), RecordGame(NumPlayers, 42), RecordGame(NumPlayers, 42));
		TestNotEqual(FString::Printf(TEXT("%d Players: another seed plays another game"), NumPlayers), RecordGame(NumPlayers, 42), RecordGame(NumPlayers, 43));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowTakeMarketTileTest, "DynastyOfEras.Rules.GameFlow.TakeMarketTile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowTakeMarketTileTest::RunTest(const FString& Parameters)
{
	FGameFlow Flow = FGameFlow::Start(2, MakeEras(), 7).GetValue();
	const FName Ancient(TEXT("AncientTile"));
	TestEqual(TEXT("A 2-Player Sector starts with 3 tiles"), Flow.GetMarketSector(4).Num(), 3);

	TestTrue(TEXT("A tile in the Sector can be taken"), Flow.TakeMarketTile(4, Ancient));
	TestEqual(TEXT("Taking removes one copy"), Flow.GetMarketSector(4).Num(), 2);
	TestEqual(TEXT("Other Sectors are untouched"), Flow.GetMarketSector(3).Num(), 3);

	TestFalse(TEXT("A tile type not in the Sector cannot be taken"), Flow.TakeMarketTile(4, TEXT("IndustrialTile")));
	TestFalse(TEXT("There is no Sector 7"), Flow.TakeMarketTile(7, Ancient));
	TestEqual(TEXT("Failed takes change nothing"), Flow.GetMarketSector(4).Num(), 2);

	PlayToEnd(Flow);
	TestFalse(TEXT("Nothing can be taken once the game is over"), Flow.TakeMarketTile(3, TEXT("IndustrialTile")));
	return true;
}

#endif
