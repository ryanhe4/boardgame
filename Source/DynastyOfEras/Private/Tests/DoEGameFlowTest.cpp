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

#endif
