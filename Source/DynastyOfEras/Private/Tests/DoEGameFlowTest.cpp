#include "Misc/AutomationTest.h"
#include "Rules/DoEGameFlow.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace DoE::Rules;

namespace
{
	/**
	 * Five Eras in order; each brings its own tile type, PoolSize copies, so Market contents name their Era, and its own
	 * Black Market tile type, 9 copies (as most standard Eras), so Black Market contents name their Era too.
	 */
	TArray<FEraSpec> MakeEras(int32 PoolSize = 40)
	{
		const TCHAR* TileIds[] = { TEXT("AncientTile"), TEXT("ClassicalTile"), TEXT("MedievalTile"), TEXT("RenaissanceTile"), TEXT("IndustrialTile") };
		TArray<FEraSpec> Eras;
		for (int32 Index = 0; Index < FGameFlow::NumEras; ++Index)
		{
			FEraSpec& Era = Eras.AddDefaulted_GetRef();
			Era.Era = static_cast<EEra>(Index);
			Era.MarketTiles.Add({ FName(TileIds[Index]), PoolSize });
			Era.BlackMarketTiles.Add({ FName(FString(TEXT("Black")) + TileIds[Index]), 9 });
		}
		return Eras;
	}

	/** Places on the Play Order Track; any count of one or more plays the same until someone advances. */
	constexpr int32 TrackPlaces = 4;

	const FUsedActionDice NoneUsed(false, false);
	const FUsedActionDice Die1Used(true, false);
	const FUsedActionDice Die2Used(false, true);
	const FUsedActionDice BothUsed(true, true);

	/** The Used Action Dice a Player reports at the end of a turn in the given Lap: one Action Die spent per Lap, die 1 first. */
	FUsedActionDice UsedAfterLap(int32 Lap)
	{
		return Lap >= 2 ? BothUsed : Die1Used;
	}

	/**
	 * Plays the active Player's turn as the GAS layer would: roll if the Round (or this Bonus Lap turn) has not been
	 * rolled yet, then spend one Action Die. A Bonus Lap turn starts with Action Die 2 used and ends with both used.
	 */
	TOptional<ETurnEnd> PlayTurn(FGameFlow& Flow)
	{
		Flow.RollActionDice();
		if (Flow.IsBonusLapTurn())
		{
			Flow.RollBonusLapDie();
			return Flow.EndTurn(Flow.GetActivePlayer(), BothUsed);
		}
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
		TOptional<FGameFlow> Started = FGameFlow::Start(NumPlayers, MakeEras(), 7, TrackPlaces);
		if (!TestTrue(FString::Printf(TEXT("%d Players can start a game"), NumPlayers), Started.IsSet()))
		{
			continue;
		}
		FGameFlow& Flow = Started.GetValue();

		TestEqual(TEXT("The game starts in the Ancient Era"), Flow.GetEra(), EEra::Ancient);
		TestEqual(TEXT("The game starts in Round 1"), Flow.GetRound(), 1);
		TestEqual(TEXT("The game starts on Lap 1"), Flow.GetLap(), 1);
		TestFalse(TEXT("The game is not over"), Flow.IsGameOver());

		TArray<int32> SortedOrder = Flow.GetRoundOrder();
		SortedOrder.Sort();
		TArray<int32> AllPlayers;
		for (int32 Player = 0; Player < NumPlayers; ++Player)
		{
			AllPlayers.Add(Player);
		}
		TestEqual(TEXT("The play order holds every Player once"), SortedOrder, AllPlayers);
		TestEqual(TEXT("The first in play order starts"), Flow.GetActivePlayer(), Flow.GetRoundOrder()[0]);

		const FPlayOrderTrack& Track = Flow.GetPlayOrderTrack();
		TestEqual(TEXT("The Play Order Track has the given places"), Track.NumPlaces(), TrackPlaces);
		TestEqual(TEXT("Every Player starts stacked on the first place, in the first Round's order"),
			TArray<int32>(Track.GetPlayersAt(0)), Flow.GetRoundOrder());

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
	TestFalse(TEXT("1 Player cannot start a game"), FGameFlow::Start(1, MakeEras(), 7, TrackPlaces).IsSet());
	TestFalse(TEXT("5 Players cannot start a game"), FGameFlow::Start(5, MakeEras(), 7, TrackPlaces).IsSet());

	TArray<FEraSpec> Missing = MakeEras();
	Missing.Pop();
	TestFalse(TEXT("Four Eras cannot start a game"), FGameFlow::Start(2, Missing, 7, TrackPlaces).IsSet());

	TArray<FEraSpec> Swapped = MakeEras();
	Swapped.Swap(1, 2);
	TestFalse(TEXT("Eras out of order cannot start a game"), FGameFlow::Start(2, Swapped, 7, TrackPlaces).IsSet());

	TestFalse(TEXT("A Play Order Track without places cannot start a game"), FGameFlow::Start(2, MakeEras(), 7, 0).IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowRollOncePerRoundTest, "DynastyOfEras.Rules.GameFlow.RollOncePerRound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowRollOncePerRoundTest::RunTest(const FString& Parameters)
{
	FGameFlow Flow = FGameFlow::Start(2, MakeEras(), 7, TrackPlaces).GetValue();
	const TArray<int32> Order = Flow.GetRoundOrder();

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
	FGameFlow Flow = FGameFlow::Start(3, MakeEras(), 7, TrackPlaces).GetValue();
	const TArray<int32> Order = Flow.GetRoundOrder();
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
		FGameFlow Flow = FGameFlow::Start(NumPlayers, MakeEras(), 11, TrackPlaces).GetValue();
		const TArray<int32> Order = Flow.GetRoundOrder();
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
						// Nobody advances on the Play Order Track: every Round of every Era keeps the first Round's order.
						const int32 Expected = Order[Turn];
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
		FGameFlow Flow = FGameFlow::Start(NumPlayers, MakeEras(), 3, TrackPlaces).GetValue();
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

	const FGameFlow Flow = FGameFlow::Start(2, MakeEras(), 3, TrackPlaces).GetValue();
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
	const FGameFlow Flow = FGameFlow::Start(2, Eras, 5, TrackPlaces).GetValue();

	TMap<FName, int32> Counts;
	for (const FName& Tile : CheckAndCollectMarket(*this, Flow, 3))
	{
		++Counts.FindOrAdd(Tile);
	}
	TestEqual(TEXT("Every Farm is dealt"), Counts.FindRef(TEXT("Farm")), 10);
	TestEqual(TEXT("Every Mine is dealt"), Counts.FindRef(TEXT("Mine")), 7);
	TestEqual(TEXT("The Wonder is dealt"), Counts.FindRef(TEXT("Wonder")), 1);

	Eras[0].MarketTiles = { { TEXT("Farm"), 17 } };
	TestFalse(TEXT("An Era too small to fill the Market cannot start a game"), FGameFlow::Start(2, Eras, 5, TrackPlaces).IsSet());
	// 4 Players need 30 tiles; only the last Era is short.
	TArray<FEraSpec> ShortLastEra = MakeEras();
	ShortLastEra[4].MarketTiles = { { TEXT("Factory"), 29 } };
	TestTrue(TEXT("3 Players need only 24 tiles"), FGameFlow::Start(3, ShortLastEra, 5, TrackPlaces).IsSet());
	TestFalse(TEXT("Every Era is checked, not only the first"), FGameFlow::Start(4, ShortLastEra, 5, TrackPlaces).IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowBlackMarketTest, "DynastyOfEras.Rules.GameFlow.BlackMarket.DealtEachEra",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowBlackMarketTest::RunTest(const FString& Parameters)
{
	for (int32 NumPlayers = FGameFlow::MinPlayers; NumPlayers <= FGameFlow::MaxPlayers; ++NumPlayers)
	{
		FGameFlow Flow = FGameFlow::Start(NumPlayers, MakeEras(), 3, TrackPlaces).GetValue();
		const TArray<FName> Dealt(Flow.GetBlackMarket());
		TestEqual(FString::Printf(TEXT("%d Players: the Black Market holds 8 tiles"), NumPlayers), Dealt.Num(), 8);
		for (const FName& Tile : Dealt)
		{
			TestEqual(TEXT("The Ancient Black Market holds only Ancient Black Market tiles"), Tile, FName(TEXT("BlackAncientTile")));
		}

		// Through every Round of the Era, nothing is added or replaced.
		while (Flow.GetEra() == EEra::Ancient && Flow.GetRound() < FGameFlow::RoundsPerEra)
		{
			PlayTurn(Flow);
		}
		TestEqual(TEXT("The Black Market is not refilled or redealt during the Era"), TArray<FName>(Flow.GetBlackMarket()), Dealt);

		PlayEra(Flow);
		TestEqual(TEXT("A new Era deals a new Black Market of 8 tiles"), Flow.GetBlackMarket().Num(), 8);
		for (const FName& Tile : Flow.GetBlackMarket())
		{
			TestEqual(TEXT("The old Era's Black Market tiles are discarded"), Tile, FName(TEXT("BlackClassicalTile")));
		}

		PlayToEnd(Flow);
		TestEqual(TEXT("The Black Market is discarded when the game ends"), Flow.GetBlackMarket().Num(), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowBlackMarketDrawsFromListTest, "DynastyOfEras.Rules.GameFlow.BlackMarket.DrawsFromItsList",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowBlackMarketDrawsFromListTest::RunTest(const FString& Parameters)
{
	// A list of exactly 8 is dealt out whole, whatever the shuffle; the Market's tiles never reach the Black Market.
	TArray<FEraSpec> Eras = MakeEras();
	Eras[0].BlackMarketTiles = { { TEXT("Farm"), 5 }, { TEXT("Shrine"), 3 } };
	const FGameFlow Flow = FGameFlow::Start(4, Eras, 5, TrackPlaces).GetValue();
	TMap<FName, int32> Counts;
	for (const FName& Tile : Flow.GetBlackMarket())
	{
		++Counts.FindOrAdd(Tile);
	}
	TestEqual(TEXT("Every Farm is dealt"), Counts.FindRef(TEXT("Farm")), 5);
	TestEqual(TEXT("Every Shrine is dealt"), Counts.FindRef(TEXT("Shrine")), 3);
	TestEqual(TEXT("Nothing else is dealt"), Counts.Num(), 2);

	TArray<FEraSpec> ShortList = MakeEras();
	ShortList[3].BlackMarketTiles = { { TEXT("Bank"), 7 } };
	for (int32 NumPlayers = FGameFlow::MinPlayers; NumPlayers <= FGameFlow::MaxPlayers; ++NumPlayers)
	{
		TestFalse(FString::Printf(TEXT("%d Players: an Era whose Black Market list has fewer than 8 tiles cannot start a game"), NumPlayers),
			FGameFlow::Start(NumPlayers, ShortList, 5, TrackPlaces).IsSet());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowTimeoutDieTest, "DynastyOfEras.Rules.GameFlow.TimeoutDie",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowTimeoutDieTest::RunTest(const FString& Parameters)
{
	FGameFlow Flow = FGameFlow::Start(2, MakeEras(), 7, TrackPlaces).GetValue();
	const TArray<int32> Order = Flow.GetRoundOrder();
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
	/**
	 * Everything random in a whole game: the play order, then every Round's Action Die roll and the Market at that point,
	 * and every Era's Black Market as dealt.
	 */
	TArray<FString> RecordGame(int32 NumPlayers, int32 Seed)
	{
		// Two tile types per Era, so the Market's shuffle shows in which Sector each lands.
		TArray<FEraSpec> Eras = MakeEras(20);
		for (FEraSpec& Era : Eras)
		{
			Era.MarketTiles.Add({ FName(*FString::Printf(TEXT("Other%d"), static_cast<int32>(Era.Era))), 20 });
			// And two Black Market tile types, so its shuffle shows in which places each lands.
			Era.BlackMarketTiles.Add({ FName(*FString::Printf(TEXT("OtherBlack%d"), static_cast<int32>(Era.Era))), 5 });
		}

		FGameFlow Flow = FGameFlow::Start(NumPlayers, Eras, Seed, TrackPlaces).GetValue();
		TArray<FString> Record;
		for (int32 Player : Flow.GetRoundOrder())
		{
			Record.Add(FString::Printf(TEXT("order %d"), Player));
		}
		TOptional<EEra> RecordedEra;
		while (!Flow.IsGameOver())
		{
			if (!RecordedEra.IsSet() || RecordedEra.GetValue() != Flow.GetEra())
			{
				RecordedEra = Flow.GetEra();
				for (const FName& Tile : Flow.GetBlackMarket())
				{
					Record.Add(TEXT("Black Market ") + Tile.ToString());
				}
			}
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
	FGameFlow Flow = FGameFlow::Start(2, MakeEras(), 7, TrackPlaces).GetValue();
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

namespace
{
	/** Plays the Round's two regular Laps and returns how the last of their turns ended. */
	TOptional<ETurnEnd> PlayRegularLaps(FGameFlow& Flow)
	{
		TOptional<ETurnEnd> End;
		for (int32 Turn = 0; Turn < ActionDicePerPlayer * Flow.NumPlayers(); ++Turn)
		{
			End = PlayTurn(Flow);
		}
		return End;
	}

	/** Plays turns until the given Round of the given Era is about to start its first turn. */
	void PlayUntil(FGameFlow& Flow, EEra Era, int32 Round)
	{
		while (!Flow.IsGameOver() && (Flow.GetEra() != Era || Flow.GetRound() != Round))
		{
			PlayTurn(Flow);
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowNoBonusLapTest, "DynastyOfEras.Rules.GameFlow.BonusLap.NobodyJoinedEndsRound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowNoBonusLapTest::RunTest(const FString& Parameters)
{
	FGameFlow Flow = FGameFlow::Start(3, MakeEras(), 7, TrackPlaces).GetValue();
	TestFalse(TEXT("A regular turn is not a Bonus Lap turn"), Flow.IsBonusLapTurn());
	TestEqual(TEXT("With nobody joined the last Lap 2 turn ends the Round"), PlayRegularLaps(Flow), TOptional<ETurnEnd>(ETurnEnd::NextRound));
	TestEqual(TEXT("Round 2 follows"), Flow.GetRound(), 2);
	TestFalse(TEXT("No Bonus Lap turn follows"), Flow.IsBonusLapTurn());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowBonusLapOrderTest, "DynastyOfEras.Rules.GameFlow.BonusLap.JoinedPlayersInPlayOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowBonusLapOrderTest::RunTest(const FString& Parameters)
{
	FGameFlow Flow = FGameFlow::Start(4, MakeEras(), 7, TrackPlaces).GetValue();
	const TArray<int32> Order = Flow.GetRoundOrder();
	Flow.RollActionDice();

	// Joined out of play order, and one of them during Lap 1.
	TestTrue(TEXT("The fourth Player in play order joins the Bonus Lap"), Flow.JoinBonusLap(Order[3]));
	PlayTurn(Flow);
	TestTrue(TEXT("The second Player in play order joins on their turn"), Flow.JoinBonusLap(Order[1]));

	TOptional<ETurnEnd> End;
	for (int32 Turn = 1; Turn < ActionDicePerPlayer * Flow.NumPlayers(); ++Turn)
	{
		End = PlayTurn(Flow);
	}
	TestEqual(TEXT("The last Lap 2 turn enters the Bonus Lap"), End, TOptional<ETurnEnd>(ETurnEnd::BonusLap));
	TestEqual(TEXT("The Bonus Lap stays in Round 1"), Flow.GetRound(), 1);
	TestTrue(TEXT("The turn is a Bonus Lap turn"), Flow.IsBonusLapTurn());
	TestEqual(TEXT("The earlier joined Player in play order goes first"), Flow.GetActivePlayer(), Order[1]);

	Flow.RollBonusLapDie();
	TestEqual(TEXT("The first joined Player's turn passes to the next one"), Flow.EndTurn(Order[1], BothUsed),
		TOptional<ETurnEnd>(ETurnEnd::NextTurn));
	TestEqual(TEXT("Players who did not join are skipped"), Flow.GetActivePlayer(), Order[3]);
	TestTrue(TEXT("Still a Bonus Lap turn"), Flow.IsBonusLapTurn());

	Flow.RollBonusLapDie();
	TestEqual(TEXT("The last joined Player ends the Round"), Flow.EndTurn(Order[3], BothUsed), TOptional<ETurnEnd>(ETurnEnd::NextRound));
	TestEqual(TEXT("Round 2 follows"), Flow.GetRound(), 2);
	TestEqual(TEXT("Round 2 starts with the first Player in play order"), Flow.GetActivePlayer(), Order[0]);
	TestFalse(TEXT("Round 2 starts with a regular turn"), Flow.IsBonusLapTurn());
	TestEqual(TEXT("A choice lasts one Round: Round 2 has no Bonus Lap"), PlayRegularLaps(Flow), TOptional<ETurnEnd>(ETurnEnd::NextRound));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowBonusLapEraEndTest, "DynastyOfEras.Rules.GameFlow.BonusLap.EraAndGameEndAfterIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowBonusLapEraEndTest::RunTest(const FString& Parameters)
{
	FGameFlow Flow = FGameFlow::Start(2, MakeEras(), 7, TrackPlaces).GetValue();
	PlayUntil(Flow, EEra::Ancient, FGameFlow::RoundsPerEra);
	Flow.RollActionDice();
	const int32 Joined = Flow.GetRoundOrder()[0];
	Flow.JoinBonusLap(Joined);
	Flow.TakeMarketTile(1, TEXT("AncientTile"));

	TestEqual(TEXT("The Era's last Round enters its Bonus Lap"), PlayRegularLaps(Flow), TOptional<ETurnEnd>(ETurnEnd::BonusLap));
	TestEqual(TEXT("The Era has not ended yet"), Flow.GetEra(), EEra::Ancient);
	TestEqual(TEXT("The Era's Market is kept through the Bonus Lap"), Flow.GetMarketSector(1).Num(), 2);
	TestEqual(TEXT("It still holds the Era's tiles"), Flow.GetMarketSector(2)[0], FName(TEXT("AncientTile")));

	Flow.RollBonusLapDie();
	TestEqual(TEXT("The Bonus Lap's last turn ends the Era"), Flow.EndTurn(Joined, BothUsed), TOptional<ETurnEnd>(ETurnEnd::NextEra));
	TestEqual(TEXT("The next Era's Market is dealt then"), Flow.GetMarketSector(1)[0], FName(TEXT("ClassicalTile")));
	TestEqual(TEXT("The new Market fills the Sector"), Flow.GetMarketSector(1).Num(), 3);

	PlayUntil(Flow, EEra::Industrial, FGameFlow::RoundsPerEra);
	Flow.RollActionDice();
	const int32 LastJoined = Flow.GetRoundOrder()[1];
	Flow.JoinBonusLap(LastJoined);
	TestEqual(TEXT("The game's last Round enters its Bonus Lap"), PlayRegularLaps(Flow), TOptional<ETurnEnd>(ETurnEnd::BonusLap));
	TestFalse(TEXT("The game is not over during the Bonus Lap"), Flow.IsGameOver());
	TestEqual(TEXT("The joined Player is active"), Flow.GetActivePlayer(), LastJoined);
	TestEqual(TEXT("The last Market is kept through the Bonus Lap"), Flow.GetMarketSector(1).Num(), 3);

	Flow.RollBonusLapDie();
	TestEqual(TEXT("The Bonus Lap's last turn ends the game"), Flow.EndTurn(LastJoined, BothUsed), TOptional<ETurnEnd>(ETurnEnd::GameOver));
	TestTrue(TEXT("The game is over"), Flow.IsGameOver());
	TestFalse(TEXT("No Bonus Lap turn once the game is over"), Flow.IsBonusLapTurn());
	TestEqual(TEXT("The Market is discarded"), Flow.GetMarketSector(1).Num(), 0);
	return true;
}

namespace
{
	/** A 2-Player game in its first Bonus Lap, with the first Player in play order as the only Player who joined. */
	FGameFlow StartInBonusLap(int32 Seed)
	{
		FGameFlow Flow = FGameFlow::Start(2, MakeEras(), Seed, TrackPlaces).GetValue();
		Flow.RollActionDice();
		Flow.JoinBonusLap(Flow.GetRoundOrder()[0]);
		PlayRegularLaps(Flow);
		return Flow;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowBonusLapDieTest, "DynastyOfEras.Rules.GameFlow.BonusLap.DieRolledOncePerTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowBonusLapDieTest::RunTest(const FString& Parameters)
{
	FGameFlow Regular = FGameFlow::Start(2, MakeEras(), 7, TrackPlaces).GetValue();
	Regular.RollActionDice();
	TestFalse(TEXT("No Bonus Lap die outside the Bonus Lap"), Regular.RollBonusLapDie().IsSet());

	TArray<int32> Dice;
	for (int32 Seed = 0; Seed < 20; ++Seed)
	{
		FGameFlow Flow = StartInBonusLap(Seed);
		const TOptional<int32> Die = Flow.RollBonusLapDie();
		if (!TestTrue(TEXT("A Bonus Lap turn rolls a die"), Die.IsSet()))
		{
			return false;
		}
		TestTrue(TEXT("The die shows a face from 1 to 6"), Die.GetValue() >= ActionDieMin && Die.GetValue() <= ActionDieMax);
		TestTrue(TEXT("The same seed rolls the same die"), StartInBonusLap(Seed).RollBonusLapDie() == Die);
		Dice.Add(Die.GetValue());
	}
	TestTrue(TEXT("Different seeds roll different dice"), Dice.ContainsByPredicate([&Dice](int32 Value) { return Value != Dice[0]; }));

	// A second roll in the same turn is empty and leaves the stream as it was: the next Round rolls the same.
	FGameFlow Once = StartInBonusLap(7);
	FGameFlow Twice = StartInBonusLap(7);
	Once.RollBonusLapDie();
	Twice.RollBonusLapDie();
	TestFalse(TEXT("A second roll in the same turn is empty"), Twice.RollBonusLapDie().IsSet());
	Once.EndTurn(Once.GetActivePlayer(), BothUsed);
	Twice.EndTurn(Twice.GetActivePlayer(), BothUsed);
	const TArray<FActionDiceRoll> OnceRoll = Once.RollActionDice();
	const TArray<FActionDiceRoll> TwiceRoll = Twice.RollActionDice();
	bool bSame = OnceRoll.Num() == 2 && TwiceRoll.Num() == 2;
	for (int32 Index = 0; bSame && Index < OnceRoll.Num(); ++Index)
	{
		bSame = OnceRoll[Index][0] == TwiceRoll[Index][0] && OnceRoll[Index][1] == TwiceRoll[Index][1];
	}
	TestTrue(TEXT("The empty second roll does not touch the stream"), bSame);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowBonusLapTurnEndTest, "DynastyOfEras.Rules.GameFlow.BonusLap.TurnEndAndTimeout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowBonusLapTurnEndTest::RunTest(const FString& Parameters)
{
	FGameFlow Flow = StartInBonusLap(7);
	const int32 Joined = Flow.GetRoundOrder()[0];
	const int32 Other = Flow.GetRoundOrder()[1];

	TestFalse(TEXT("A Bonus Lap turn cannot end before its die is rolled"), Flow.EndTurn(Joined, BothUsed).IsSet());
	TestFalse(TEXT("A Bonus Lap turn has no timeout die before its die is rolled"), Flow.GetTimeoutDie(Die2Used).IsSet());
	Flow.RollBonusLapDie();

	// Action Die 2 is marked used when a Bonus Lap turn starts, so the new die sits in Action Die 1.
	TestEqual(TEXT("A timed-out Bonus Lap turn spends Action Die 1"), Flow.GetTimeoutDie(Die2Used), TOptional<int32>(1));
	TestFalse(TEXT("With both used, there is no Action Die to spend"), Flow.GetTimeoutDie(BothUsed).IsSet());
	TestFalse(TEXT("Action Die 2 free is not a legal Bonus Lap state"), Flow.GetTimeoutDie(Die1Used).IsSet());
	TestFalse(TEXT("No Action Die used is not a legal Bonus Lap state"), Flow.GetTimeoutDie(NoneUsed).IsSet());

	TestFalse(TEXT("Someone else cannot end the Bonus Lap turn"), Flow.EndTurn(Other, BothUsed).IsSet());
	TestFalse(TEXT("A Bonus Lap turn cannot end before its die is spent"), Flow.EndTurn(Joined, Die2Used).IsSet());
	TestFalse(TEXT("Nor with only Action Die 1 used"), Flow.EndTurn(Joined, Die1Used).IsSet());
	TestTrue(TEXT("Rejected turn ends change nothing"), Flow.IsBonusLapTurn() && Flow.GetActivePlayer() == Joined && Flow.GetRound() == 1);
	TestFalse(TEXT("Rejected turn ends keep the die rolled"), Flow.RollBonusLapDie().IsSet());
	TestEqual(TEXT("Rejected turn ends keep the timeout die"), Flow.GetTimeoutDie(Die2Used), TOptional<int32>(1));

	TestEqual(TEXT("With both used the Bonus Lap turn ends"), Flow.EndTurn(Joined, BothUsed), TOptional<ETurnEnd>(ETurnEnd::NextRound));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowJoinBonusLapTest, "DynastyOfEras.Rules.GameFlow.BonusLap.JoinRejectsBadChoices",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowJoinBonusLapTest::RunTest(const FString& Parameters)
{
	FGameFlow Flow = FGameFlow::Start(2, MakeEras(), 7, TrackPlaces).GetValue();
	Flow.RollActionDice();
	TestFalse(TEXT("Player -1 cannot join"), Flow.JoinBonusLap(-1));
	TestFalse(TEXT("A Player past the count cannot join"), Flow.JoinBonusLap(2));
	TestEqual(TEXT("Bad choices join nobody"), PlayRegularLaps(Flow), TOptional<ETurnEnd>(ETurnEnd::NextRound));

	Flow.RollActionDice();
	TestTrue(TEXT("A Player can join once a Round"), Flow.JoinBonusLap(0));
	TestFalse(TEXT("Joining twice in the same Round is rejected"), Flow.JoinBonusLap(0));
	TestEqual(TEXT("The Bonus Lap starts"), PlayRegularLaps(Flow), TOptional<ETurnEnd>(ETurnEnd::BonusLap));
	TestFalse(TEXT("Nobody joins during the Bonus Lap itself"), Flow.JoinBonusLap(1));
	Flow.RollBonusLapDie();
	TestEqual(TEXT("The late choice added no turn"), Flow.EndTurn(0, BothUsed), TOptional<ETurnEnd>(ETurnEnd::NextRound));

	PlayToEnd(Flow);
	TestFalse(TEXT("Nobody joins once the game is over"), Flow.JoinBonusLap(0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowAdvanceNextRoundTest, "DynastyOfEras.Rules.GameFlow.PlayOrderTrack.AdvanceTakesEffectNextRound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowAdvanceNextRoundTest::RunTest(const FString& Parameters)
{
	FGameFlow Flow = FGameFlow::Start(3, MakeEras(), 7, TrackPlaces).GetValue();
	const TArray<int32> Order = Flow.GetRoundOrder();
	Flow.RollActionDice();
	Flow.JoinBonusLap(Order[0]);
	Flow.JoinBonusLap(Order[2]);
	PlayTurn(Flow);

	// The last Player in play order advances in the middle of Lap 1.
	TestTrue(TEXT("The last Player in play order advances"), Flow.AdvanceOnPlayOrderTrack(Order[2]));
	TestEqual(TEXT("The track shows them one place ahead"), TArray<int32>(Flow.GetPlayOrderTrack().GetPlayersAt(1)), TArray<int32>({ Order[2] }));
	TestEqual(TEXT("This Round's order is unchanged"), Flow.GetRoundOrder(), Order);

	TArray<int32> Turns;
	for (int32 Turn = 1; Turn < ActionDicePerPlayer * Flow.NumPlayers(); ++Turn)
	{
		Turns.Add(Flow.GetActivePlayer());
		PlayTurn(Flow);
	}
	TestEqual(TEXT("The rest of Lap 1 and all of Lap 2 keep the Round's order"), Turns,
		TArray<int32>({ Order[1], Order[2], Order[0], Order[1], Order[2] }));

	TestTrue(TEXT("The Bonus Lap follows"), Flow.IsBonusLapTurn());
	TestEqual(TEXT("The Bonus Lap keeps the Round's order too"), Flow.GetActivePlayer(), Order[0]);
	PlayTurn(Flow);
	TestEqual(TEXT("Then the advanced Player"), Flow.GetActivePlayer(), Order[2]);
	TestEqual(TEXT("The Bonus Lap ends the Round"), PlayTurn(Flow), TOptional<ETurnEnd>(ETurnEnd::NextRound));

	TestEqual(TEXT("The next Round reads the track"), Flow.GetRoundOrder(), TArray<int32>({ Order[2], Order[0], Order[1] }));
	TestEqual(TEXT("The advanced Player starts it"), Flow.GetActivePlayer(), Order[2]);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowAdvanceRejectsTest, "DynastyOfEras.Rules.GameFlow.PlayOrderTrack.AdvanceRejectsBadPlayers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowAdvanceRejectsTest::RunTest(const FString& Parameters)
{
	FGameFlow Flow = FGameFlow::Start(2, MakeEras(), 7, TrackPlaces).GetValue();
	TestFalse(TEXT("Player -1 cannot advance"), Flow.AdvanceOnPlayOrderTrack(-1));
	TestFalse(TEXT("A Player past the count cannot advance"), Flow.AdvanceOnPlayOrderTrack(2));
	TestEqual(TEXT("Rejected advances leave everyone on the first place"), Flow.GetPlayOrderTrack().GetPlayersAt(0).Num(), 2);

	PlayToEnd(Flow);
	TestFalse(TEXT("Nobody advances once the game is over"), Flow.AdvanceOnPlayOrderTrack(0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowPendingFreeActionsTest, "DynastyOfEras.Rules.GameFlow.PendingActions.FreeActionsAreListedByKind",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowPendingFreeActionsTest::RunTest(const FString& Parameters)
{
	FGameFlow Flow = FGameFlow::Start(2, MakeEras(), 7, TrackPlaces).GetValue();
	const TArray<int32> Order = Flow.GetRoundOrder();
	Flow.RollActionDice();

	TestTrue(TEXT("A turn starts with no pending action"), Flow.GetPendingActions(Order[0]).IsEmpty());
	TestTrue(TEXT("Two Free Actions are granted"), Flow.GrantPendingAction(Order[0], { EPendingActionKind::FreeAction })
		&& Flow.GrantPendingAction(Order[0], { EPendingActionKind::FreeAction }));
	const TConstArrayView<FPendingAction> Pending = Flow.GetPendingActions(Order[0]);
	if (TestEqual(TEXT("Each Free Action is one pending action"), Pending.Num(), 2))
	{
		for (const FPendingAction& Action : Pending)
		{
			TestTrue(TEXT("It is a Free Action"), Action.Kind == EPendingActionKind::FreeAction);
			TestTrue(TEXT("A Free Action has no target condition"), Action.Targets.IsEmpty());
		}
	}
	TestTrue(TEXT("Another Player has no pending action"), Flow.GetPendingActions(Order[1]).IsEmpty());

	TestFalse(TEXT("Another Player is granted no pending action"), Flow.GrantPendingAction(Order[1], { EPendingActionKind::FreeAction }));
	TestTrue(TEXT("A Free Action is granted as a pending action"), Flow.GrantPendingAction(Order[0], { EPendingActionKind::FreeAction }));
	TestEqual(TEXT("It counts as a Free Action"), Flow.CountPendingActions(Order[0], EPendingActionKind::FreeAction), 3);

	TestFalse(TEXT("The turn waits for the pending actions"), Flow.EndTurn(Order[0], Die1Used).IsSet());
	for (int32 Spent = 0; Spent < 3; ++Spent)
	{
		TestTrue(TEXT("A Free Action is spent"), Flow.SpendPendingAction(Order[0], EPendingActionKind::FreeAction));
	}
	TestFalse(TEXT("No Free Action is left to spend"), Flow.SpendPendingAction(Order[0], EPendingActionKind::FreeAction));
	TestTrue(TEXT("Spending them empties the list"), Flow.GetPendingActions(Order[0]).IsEmpty());
	TestEqual(TEXT("The turn then ends"), Flow.EndTurn(Order[0], Die1Used), TOptional<ETurnEnd>(ETurnEnd::NextTurn));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGameFlowResolvePendingTest, "DynastyOfEras.Rules.GameFlow.PendingActions.AnyOneIsResolvedByItsPlace",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGameFlowResolvePendingTest::RunTest(const FString& Parameters)
{
	FGameFlow Flow = FGameFlow::Start(2, MakeEras(), 7, TrackPlaces).GetValue();
	const TArray<int32> Order = Flow.GetRoundOrder();
	Flow.RollActionDice();

	FPendingAction Acquire{ EPendingActionKind::LimitedAcquire };
	Acquire.Targets.Add(FTileCondition(TInPlaceType<ETileCategory>(), ETileCategory::Building));
	TestTrue(TEXT("A Free Action is granted"), Flow.GrantPendingAction(Order[0], { EPendingActionKind::FreeAction }));
	TestTrue(TEXT("A limited Acquire is granted after it"), Flow.GrantPendingAction(Order[0], Acquire));

	TestFalse(TEXT("Another Player resolves nothing"), Flow.ResolvePendingAction(Order[1], 0));
	TestFalse(TEXT("A place past the list resolves nothing"), Flow.ResolvePendingAction(Order[0], 2));
	TestTrue(TEXT("The second pending action is resolved first, as the Player chose"), Flow.ResolvePendingAction(Order[0], 1));
	const TConstArrayView<FPendingAction> Pending = Flow.GetPendingActions(Order[0]);
	if (TestEqual(TEXT("One pending action is left"), Pending.Num(), 1))
	{
		TestTrue(TEXT("It is the Free Action"), Pending[0].Kind == EPendingActionKind::FreeAction);
	}
	TestFalse(TEXT("The turn waits for it"), Flow.EndTurn(Order[0], Die1Used).IsSet());
	TestTrue(TEXT("It is resolved too"), Flow.ResolvePendingAction(Order[0], 0));
	TestEqual(TEXT("The turn then ends"), Flow.EndTurn(Order[0], Die1Used), TOptional<ETurnEnd>(ETurnEnd::NextTurn));
	return true;
}

#endif
