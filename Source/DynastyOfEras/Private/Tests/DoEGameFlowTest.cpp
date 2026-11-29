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
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowStartTest, "DynastyOfEras.Rules.GameFlow.Start",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowStartTest::RunTest(const FString& Parameters)
{
	for (int32 NumPlayers = 2; NumPlayers <= 4; ++NumPlayers)
	{
		const TOptional<FGameFlow> Started = FGameFlow::Start(NumPlayers, MakeEras(), 7);
		if (!TestTrue(FString::Printf(TEXT("%d Players can start a game"), NumPlayers), Started.IsSet()))
		{
			continue;
		}
		const FGameFlow& Flow = Started.GetValue();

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

		for (int32 Player = 0; Player < NumPlayers; ++Player)
		{
			for (int32 Die = 1; Die <= 2; ++Die)
			{
				const TOptional<int32> Value = Flow.GetDieValue(Player, Die);
				TestTrue(TEXT("Every Player has rolled both Action Dice"), Value.IsSet() && *Value >= 1 && *Value <= 6);
				TestFalse(TEXT("No Action Die is used yet"), Flow.IsDieUsed(Player, Die));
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

	TestFalse(TEXT("A Player cannot act off-turn"), Flow.UseDie(Order[1], 1));
	TestFalse(TEXT("There is no Action Die 3"), Flow.UseDie(Order[0], 3));
	TestEqual(TEXT("A rejected die changes nothing"), Flow.GetActivePlayer(), Order[0]);

	// Lap 1: each Player in play order uses one die.
	TestTrue(TEXT("The first Player uses die 1"), Flow.UseDie(Order[0], 1));
	TestTrue(TEXT("Die 1 is used"), Flow.IsDieUsed(Order[0], 1));
	TestEqual(TEXT("The turn passes to the next Player"), Flow.GetActivePlayer(), Order[1]);
	TestTrue(TEXT("The second Player uses die 2"), Flow.UseDie(Order[1], 2));
	TestTrue(TEXT("The third Player uses die 1"), Flow.UseDie(Order[2], 1));

	// Lap 2: the same order again, each with the remaining die.
	TestEqual(TEXT("Lap 2 follows lap 1"), Flow.GetLap(), 2);
	TestEqual(TEXT("Lap 2 starts with the same Player"), Flow.GetActivePlayer(), Order[0]);
	TestFalse(TEXT("A used die cannot be used again"), Flow.UseDie(Order[0], 1));
	TestTrue(TEXT("The first Player uses the remaining die"), Flow.UseDie(Order[0], 2));
	TestTrue(TEXT("The second Player uses the remaining die"), Flow.UseDie(Order[1], 1));
	TestEqual(TEXT("Still round 1 before the last turn"), Flow.GetRound(), 1);
	TestTrue(TEXT("The third Player uses the remaining die"), Flow.UseDie(Order[2], 2));

	// Every die used: the round ends and the next one begins with a fresh roll.
	TestEqual(TEXT("Round 2 follows"), Flow.GetRound(), 2);
	TestEqual(TEXT("Round 2 starts on lap 1"), Flow.GetLap(), 1);
	TestEqual(TEXT("Still the Ancient Era"), Flow.GetEra(), EEra::Ancient);
	TestEqual(TEXT("The same Player starts every round of an Era"), Flow.GetActivePlayer(), Order[0]);
	for (int32 Player = 0; Player < 3; ++Player)
	{
		TestFalse(TEXT("A new round frees die 1"), Flow.IsDieUsed(Player, 1));
		TestFalse(TEXT("A new round frees die 2"), Flow.IsDieUsed(Player, 2));
	}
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
			// The start Player moves one place along the play order each Era.
			for (int32 Round = 1; Round <= 3; ++Round)
			{
				for (int32 Lap = 1; Lap <= 2; ++Lap)
				{
					for (int32 Turn = 0; Turn < NumPlayers; ++Turn)
					{
						const int32 Expected = Order[(EraIndex + Turn) % NumPlayers];
						if (Flow.GetEra() != static_cast<EEra>(EraIndex) || Flow.GetRound() != Round || Flow.GetLap() != Lap
							|| Flow.GetActivePlayer() != Expected || !Flow.UseDie(Expected, Lap))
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
		TestFalse(TEXT("No die can be used after the game"), Flow.UseDie(Order[0], 1));
	}
	return true;
}

namespace
{
	/** Plays every turn of the current Era, each Player spending die 1 then die 2. */
	void PlayEra(FGameFlow& Flow)
	{
		const EEra Era = Flow.GetEra();
		while (!Flow.IsGameOver() && Flow.GetEra() == Era)
		{
			Flow.UseDie(Flow.GetActivePlayer(), Flow.GetLap());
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
	const TArray<int32> Order = Flow.GetPlayOrder();

	TestEqual(TEXT("With both Action Dice free, a timed-out turn spends die 1"), Flow.GetTimeoutDie(), TOptional<int32>(1));
	Flow.UseDie(Order[0], 2);
	Flow.UseDie(Order[1], 1);
	TestEqual(TEXT("Lap 2 is the first Player's again"), Flow.GetActivePlayer(), Order[0]);
	TestEqual(TEXT("A timed-out turn spends the remaining die"), Flow.GetTimeoutDie(), TOptional<int32>(1));
	Flow.UseDie(Order[0], 1);
	TestEqual(TEXT("The second Player's remaining die is die 2"), Flow.GetTimeoutDie(), TOptional<int32>(2));

	while (!Flow.IsGameOver())
	{
		Flow.UseDie(Flow.GetActivePlayer(), Flow.GetTimeoutDie().Get(1));
	}
	TestFalse(TEXT("No turn times out after the game"), Flow.GetTimeoutDie().IsSet());
	TestEqual(TEXT("The Market is discarded when the game ends"), Flow.GetMarketSector(1).Num(), 0);
	return true;
}

namespace
{
	/** Everything random in a whole game: the play order, then before every turn each Player's Action Dice and the Market. */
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
			for (int32 Player = 0; Player < NumPlayers; ++Player)
			{
				Record.Add(FString::Printf(TEXT("Action Dice %d %d"), *Flow.GetDieValue(Player, 1), *Flow.GetDieValue(Player, 2)));
			}
			for (int32 Sector = 1; Sector <= FGameFlow::NumMarketSectors; ++Sector)
			{
				for (const FName& Tile : Flow.GetMarketSector(Sector))
				{
					Record.Add(Tile.ToString());
				}
			}
			Flow.UseDie(Flow.GetActivePlayer(), Flow.GetLap());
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
