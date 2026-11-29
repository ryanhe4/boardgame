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

	/** The Used Action Dice a Player reports at the end of a turn in the given lap: one die spent per lap, die 1 first. */
	FUsedActionDice UsedAfterLap(int32 Lap)
	{
		return FUsedActionDice(true, Lap >= 2);
	}

	/** Ends the active Player's turn as if they spent one Action Die on it. */
	TOptional<ETurnEnd> PlayTurn(FGameFlow& Flow)
	{
		return Flow.EndTurn(Flow.GetActivePlayer(), UsedAfterLap(Flow.GetLap()));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowStartTest, "DynastyOfEras.Rules.GameFlow.Start",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowStartTest::RunTest(const FString& Parameters)
{
	for (int32 NumPlayers = 2; NumPlayers <= 4; ++NumPlayers)
	{
		TOptional<FGameFlow> Started = FGameFlow::Start(NumPlayers, MakeEras(), 7);
		if (!TestTrue(FString::Printf(TEXT("%d Players can start a game"), NumPlayers), Started.IsSet()))
		{
			continue;
		}
		FGameFlow& Flow = Started.GetValue();

		TestEqual(TEXT("The game starts in the Ancient Era"), Flow.GetEra(), EEra::Ancient);
		TestEqual(TEXT("The game starts in round 1"), Flow.GetRound(), 1);
		TestEqual(TEXT("The game starts on lap 1"), Flow.GetLap(), 1);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowTurnsTest, "DynastyOfEras.Rules.GameFlow.Turns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowTurnsTest::RunTest(const FString& Parameters)
{
	FGameFlow Flow = FGameFlow::Start(3, MakeEras(), 7).GetValue();
	const TArray<int32> Order = Flow.GetPlayOrder();
	const FUsedActionDice None(false, false);
	const FUsedActionDice Die1(true, false);
	const FUsedActionDice Die2(false, true);
	const FUsedActionDice Both(true, true);

	TestFalse(TEXT("A Player cannot end someone else's turn"), Flow.EndTurn(Order[1], Die1).IsSet());
	TestFalse(TEXT("A turn cannot end before an Action Die is spent"), Flow.EndTurn(Order[0], None).IsSet());
	TestFalse(TEXT("A turn spends only one Action Die"), Flow.EndTurn(Order[0], Both).IsSet());
	TestEqual(TEXT("A rejected turn end changes nothing"), Flow.GetActivePlayer(), Order[0]);

	// Lap 1: each Player in play order spends one die.
	TestEqual(TEXT("The first Player ends a turn having spent die 1"), Flow.EndTurn(Order[0], Die1), TOptional<ETurnEnd>(ETurnEnd::NextTurn));
	TestEqual(TEXT("The turn passes to the next Player"), Flow.GetActivePlayer(), Order[1]);
	TestEqual(TEXT("The second Player may spend die 2 first"), Flow.EndTurn(Order[1], Die2), TOptional<ETurnEnd>(ETurnEnd::NextTurn));
	TestEqual(TEXT("The third Player ends lap 1"), Flow.EndTurn(Order[2], Die1), TOptional<ETurnEnd>(ETurnEnd::NextTurn));

	// Lap 2: the same order again, each spending the remaining die.
	TestEqual(TEXT("Lap 2 follows lap 1"), Flow.GetLap(), 2);
	TestEqual(TEXT("Lap 2 starts with the same Player"), Flow.GetActivePlayer(), Order[0]);
	TestFalse(TEXT("A lap-2 turn cannot end without spending the remaining die"), Flow.EndTurn(Order[0], Die1).IsSet());
	TestEqual(TEXT("The first Player spends the remaining die"), Flow.EndTurn(Order[0], Both), TOptional<ETurnEnd>(ETurnEnd::NextTurn));
	TestEqual(TEXT("The second Player spends the remaining die"), Flow.EndTurn(Order[1], Both), TOptional<ETurnEnd>(ETurnEnd::NextTurn));
	TestEqual(TEXT("Still round 1 before the last turn"), Flow.GetRound(), 1);
	TestEqual(TEXT("The last turn of a round starts the next round"), Flow.EndTurn(Order[2], Both), TOptional<ETurnEnd>(ETurnEnd::NextRound));

	TestEqual(TEXT("Round 2 follows"), Flow.GetRound(), 2);
	TestEqual(TEXT("Round 2 starts on lap 1"), Flow.GetLap(), 1);
	TestEqual(TEXT("Still the Ancient Era"), Flow.GetEra(), EEra::Ancient);
	TestEqual(TEXT("The same Player starts every round of an Era"), Flow.GetActivePlayer(), Order[0]);
	TestEqual(TEXT("Round 2's first turn expects freshly freed Action Dice"), Flow.EndTurn(Order[0], Die1), TOptional<ETurnEnd>(ETurnEnd::NextTurn));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowFullGameTest, "DynastyOfEras.Rules.GameFlow.FullGame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowFullGameTest::RunTest(const FString& Parameters)
{
	for (int32 NumPlayers = 2; NumPlayers <= 4; ++NumPlayers)
	{
		FGameFlow Flow = FGameFlow::Start(NumPlayers, MakeEras(), 11).GetValue();
		const TArray<int32> Order = Flow.GetPlayOrder();
		int32 Mismatches = 0;

		for (int32 EraIndex = 0; EraIndex < FGameFlow::NumEras; ++EraIndex)
		{
			for (int32 Round = 1; Round <= 3; ++Round)
			{
				for (int32 Lap = 1; Lap <= 2; ++Lap)
				{
					for (int32 Turn = 0; Turn < NumPlayers; ++Turn)
					{
						// The start Player moves one place along the play order each Era.
						const int32 Expected = Order[(EraIndex + Turn) % NumPlayers];
						const bool bLastTurnOfRound = Lap == 2 && Turn == NumPlayers - 1;
						const ETurnEnd ExpectedEnd = !bLastTurnOfRound ? ETurnEnd::NextTurn
							: Round < 3 ? ETurnEnd::NextRound
							: EraIndex < FGameFlow::NumEras - 1 ? ETurnEnd::NextEra
							: ETurnEnd::GameOver;

						if (Flow.GetEra() != static_cast<EEra>(EraIndex) || Flow.GetRound() != Round || Flow.GetLap() != Lap
							|| Flow.GetActivePlayer() != Expected || Flow.EndTurn(Expected, UsedAfterLap(Lap)) != TOptional<ETurnEnd>(ExpectedEnd))
						{
							++Mismatches;
							AddError(FString::Printf(TEXT("%d Players: unexpected state at Era %d, round %d, lap %d, turn %d"),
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

		TestTrue(FString::Printf(TEXT("%d Players: the game ends after the third round of the fifth Era"), NumPlayers), Flow.IsGameOver());
		TestEqual(TEXT("Nobody is active after the game"), Flow.GetActivePlayer(), INDEX_NONE);
		TestFalse(TEXT("No turn can end after the game"), Flow.EndTurn(Order[0], UsedAfterLap(1)).IsSet());
		TestEqual(TEXT("Nobody rolls after the game"), Flow.RollActionDice().Num(), 0);
	}
	return true;
}

namespace
{
	/** Plays every turn of the current Era. */
	void PlayEra(FGameFlow& Flow)
	{
		const EEra Era = Flow.GetEra();
		while (!Flow.IsGameOver() && Flow.GetEra() == Era)
		{
			PlayTurn(Flow);
		}
	}

	/** Every tile in the six Market Sectors, and checks each Sector holds Expected tiles. */
	TArray<FName> MarketTiles(FAutomationTestBase& Test, const FGameFlow& Flow, int32 ExpectedPerSector)
	{
		TArray<FName> All;
		for (int32 Sector = 1; Sector <= FGameFlow::NumMarketSectors; ++Sector)
		{
			const TConstArrayView<FName> Tiles = Flow.GetMarketSector(Sector);
			Test.TestEqual(FString::Printf(TEXT("Market Sector %d holds one tile more than there are Players"), Sector), Tiles.Num(), ExpectedPerSector);
			All.Append(Tiles.GetData(), Tiles.Num());
		}
		return All;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowMarketTest, "DynastyOfEras.Rules.GameFlow.Market",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowMarketTest::RunTest(const FString& Parameters)
{
	for (int32 NumPlayers = 2; NumPlayers <= 4; ++NumPlayers)
	{
		FGameFlow Flow = FGameFlow::Start(NumPlayers, MakeEras(), 3).GetValue();

		for (const FName& Tile : MarketTiles(*this, Flow, NumPlayers + 1))
		{
			TestEqual(TEXT("The Ancient Market holds only Ancient tiles"), Tile, FName(TEXT("AncientTile")));
		}

		PlayEra(Flow);
		for (const FName& Tile : MarketTiles(*this, Flow, NumPlayers + 1))
		{
			TestEqual(TEXT("A new Era replaces the Market with its own tiles"), Tile, FName(TEXT("ClassicalTile")));
		}

		while (!Flow.IsGameOver())
		{
			PlayTurn(Flow);
		}
		TestEqual(TEXT("The Market is discarded when the game ends"), Flow.GetMarketSector(1).Num(), 0);
	}

	TestEqual(TEXT("There is no Market Sector 0"), FGameFlow::Start(2, MakeEras(), 3)->GetMarketSector(0).Num(), 0);
	TestEqual(TEXT("There is no Market Sector 7"), FGameFlow::Start(2, MakeEras(), 3)->GetMarketSector(7).Num(), 0);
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
	for (const FName& Tile : MarketTiles(*this, Flow, 3))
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

	// A timed-out turn spends one die, like any other turn.
	TestEqual(TEXT("With both Action Dice free, a timed-out turn spends die 1"), Flow.GetTimeoutDie(FUsedActionDice(false, false)), TOptional<int32>(1));
	TestEqual(TEXT("With die 1 used, it spends die 2"), Flow.GetTimeoutDie(FUsedActionDice(true, false)), TOptional<int32>(2));
	TestEqual(TEXT("With die 2 used, it spends die 1"), Flow.GetTimeoutDie(FUsedActionDice(false, true)), TOptional<int32>(1));
	TestFalse(TEXT("With both used, there is no die to spend"), Flow.GetTimeoutDie(FUsedActionDice(true, true)).IsSet());

	while (!Flow.IsGameOver())
	{
		PlayTurn(Flow);
	}
	TestFalse(TEXT("No turn times out after the game"), Flow.GetTimeoutDie(FUsedActionDice(false, false)).IsSet());
	return true;
}

namespace
{
	/** Everything random in a whole game: the play order, then every Round's Action Dice and the Market at its start. */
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
		bool bRoundStarts = true;
		while (!Flow.IsGameOver())
		{
			if (bRoundStarts)
			{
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
			}
			const TOptional<ETurnEnd> End = PlayTurn(Flow);
			bRoundStarts = End == ETurnEnd::NextRound || End == ETurnEnd::NextEra;
		}
		return Record;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowSeedTest, "DynastyOfEras.Rules.GameFlow.Seed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowSeedTest::RunTest(const FString& Parameters)
{
	for (int32 NumPlayers = 2; NumPlayers <= 4; ++NumPlayers)
	{
		TestEqual(FString::Printf(TEXT("%d Players: the same seed replays the same game"), NumPlayers), RecordGame(NumPlayers, 42), RecordGame(NumPlayers, 42));
		TestNotEqual(FString::Printf(TEXT("%d Players: another seed plays another game"), NumPlayers), RecordGame(NumPlayers, 42), RecordGame(NumPlayers, 43));
	}
	return true;
}

#endif
