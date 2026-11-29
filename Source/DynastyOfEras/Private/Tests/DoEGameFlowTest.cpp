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
		TArray<int32> AllSeats;
		for (int32 Seat = 0; Seat < NumPlayers; ++Seat)
		{
			AllSeats.Add(Seat);
		}
		TestEqual(TEXT("The play order holds every seat once"), SortedOrder, AllSeats);
		TestEqual(TEXT("The first in play order starts"), Flow.GetActiveSeat(), Flow.GetPlayOrder()[0]);

		for (int32 Seat = 0; Seat < NumPlayers; ++Seat)
		{
			for (int32 Die = 1; Die <= 2; ++Die)
			{
				const TOptional<int32> Value = Flow.GetDieValue(Seat, Die);
				TestTrue(TEXT("Every Player has rolled both Action Dice"), Value.IsSet() && *Value >= 1 && *Value <= 6);
				TestFalse(TEXT("No Action Die is used yet"), Flow.IsDieUsed(Seat, Die));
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
	TestEqual(TEXT("A rejected die changes nothing"), Flow.GetActiveSeat(), Order[0]);

	// Lap 1: each Player in play order uses one die.
	TestTrue(TEXT("The first Player uses die 1"), Flow.UseDie(Order[0], 1));
	TestTrue(TEXT("Die 1 is used"), Flow.IsDieUsed(Order[0], 1));
	TestEqual(TEXT("The turn passes to the next Player"), Flow.GetActiveSeat(), Order[1]);
	TestTrue(TEXT("The second Player uses die 2"), Flow.UseDie(Order[1], 2));
	TestTrue(TEXT("The third Player uses die 1"), Flow.UseDie(Order[2], 1));

	// Lap 2: the same order again, each with the remaining die.
	TestEqual(TEXT("Lap 2 follows lap 1"), Flow.GetLap(), 2);
	TestEqual(TEXT("Lap 2 starts with the same Player"), Flow.GetActiveSeat(), Order[0]);
	TestFalse(TEXT("A used die cannot be used again"), Flow.UseDie(Order[0], 1));
	TestTrue(TEXT("The first Player uses the remaining die"), Flow.UseDie(Order[0], 2));
	TestTrue(TEXT("The second Player uses the remaining die"), Flow.UseDie(Order[1], 1));
	TestEqual(TEXT("Still round 1 before the last turn"), Flow.GetRound(), 1);
	TestTrue(TEXT("The third Player uses the remaining die"), Flow.UseDie(Order[2], 2));

	// Every die used: the round ends and the next one begins with a fresh roll.
	TestEqual(TEXT("Round 2 follows"), Flow.GetRound(), 2);
	TestEqual(TEXT("Round 2 starts on lap 1"), Flow.GetLap(), 1);
	TestEqual(TEXT("Still the Ancient Era"), Flow.GetEra(), EEra::Ancient);
	TestEqual(TEXT("The same Player starts every round of an Era"), Flow.GetActiveSeat(), Order[0]);
	for (int32 Seat = 0; Seat < 3; ++Seat)
	{
		TestFalse(TEXT("A new round frees die 1"), Flow.IsDieUsed(Seat, 1));
		TestFalse(TEXT("A new round frees die 2"), Flow.IsDieUsed(Seat, 2));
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
							|| Flow.GetActiveSeat() != Expected || !Flow.UseDie(Expected, Lap))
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
		TestEqual(TEXT("Nobody is active after the game"), Flow.GetActiveSeat(), INDEX_NONE);
		TestFalse(TEXT("No die can be used after the game"), Flow.UseDie(Order[0], 1));
	}
	return true;
}

#endif
