#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Presentation/DoEBoardView.h"
#include "Presentation/DoELeaderView.h"
#include "Presentation/DoEMarketBoard.h"
#include "Presentation/DoETerritoryBoard.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	const FVector South(-1.0, 0.0, 0.0);
	const FVector West(0.0, -1.0, 0.0);
	const FVector North(1.0, 0.0, 0.0);
	const FVector East(0.0, 1.0, 0.0);

	constexpr float FrameSeconds = 1.f / 30.f;

	/** Ticks the view, its boards and their Leaders as a running game would, for Seconds in 30 fps frames. */
	void TickScene(ADoEBoardView& View, float Seconds)
	{
		for (float Elapsed = 0.f; Elapsed < Seconds; Elapsed += FrameSeconds)
		{
			View.Tick(FrameSeconds);
			for (ADoETerritoryBoard* Board : View.GetTerritoryBoards())
			{
				if (Board->IsActorTickEnabled())
				{
					Board->Tick(FrameSeconds);
				}
				ADoELeaderView* Leader = Board->GetLeaderView();
				if (Leader && Leader->IsActorTickEnabled())
				{
					Leader->Tick(FrameSeconds);
				}
			}
		}
	}

	ADoEBoardView* SpawnViewFor(const FDoEGameTestWorld& Test, ADoEPlayerController* Viewer)
	{
		FActorSpawnParameters Spawn;
		Spawn.Owner = Viewer;
		return Test.World->SpawnActor<ADoEBoardView>(Spawn);
	}

	ADoEPlayerState* PlayerInSeat(const FDoEGameTestWorld& Test, int32 Seat)
	{
		for (ADoEPlayerController* Controller : Test.Controllers)
		{
			if (FDoEGameTestWorld::PlayerOf(Controller)->GetSeat() == Seat)
			{
				return FDoEGameTestWorld::PlayerOf(Controller);
			}
		}
		return nullptr;
	}

	ADoELeaderView* LeaderOf(const ADoEBoardView& View, const ADoEPlayerState* Player)
	{
		const ADoETerritoryBoard* Board = View.GetTerritoryBoardOf(Player);
		return Board ? Board->GetLeaderView() : nullptr;
	}

	/** Whether the camera looks straight at Point. */
	bool CameraLooksAt(const ADoEBoardView& View, const FVector& Point)
	{
		const FVector ToPoint = (Point - View.GetCameraLocation()).GetSafeNormal();
		return FVector::DotProduct(View.GetCameraRotation().Vector(), ToPoint) > 0.995;
	}

	struct FExpectedSide
	{
		int32 Seat;
		FVector Direction;
	};

	void TestLeadersGather(FAutomationTestBase& T, int32 NumPlayers, const TArray<FExpectedSide>& Expected)
	{
		FDoEGameTestWorld Test(NumPlayers);
		ADoEBoardView* View = SpawnViewFor(Test, Test.Controllers[0]);
		TickScene(*View, 0.5f);
		const FString Game = FString::Printf(TEXT("%d Players: "), NumPlayers);
		T.TestFalse(*(Game + TEXT("No Roll Gathering plays before the game starts")), View->IsRollGatheringPlaying());

		Test.GameMode->StartDynastyGame();
		T.TestTrue(*(Game + TEXT("The first Round's progress starts the Roll Gathering")), View->IsRollGatheringPlaying());

		TickScene(*View, View->GetRollGatheringSeconds() * 0.5f);
		const FVector Point = View->GetRollGatheringPoint();
		const FVector Market = View->GetMarketBoard()->GetActorLocation();
		T.TestTrue(*(Game + TEXT("By default the Leaders gather over the Market")), FVector::Dist2D(Point, Market) < 1.0 && Point.Z > Market.Z);
		T.TestTrue(*(Game + TEXT("Every Player's camera looks at the gathering")), CameraLooksAt(*View, Point));

		TArray<FVector> LeaderSpots;
		for (const FExpectedSide& Side : Expected)
		{
			const ADoEPlayerState* Player = PlayerInSeat(Test, Side.Seat);
			const ADoELeaderView* Leader = LeaderOf(*View, Player);
			const FString Seat = Game + FString::Printf(TEXT("Seat %d: "), Side.Seat);
			if (!T.TestNotNull(*(Seat + TEXT("has a Leader")), Leader))
			{
				continue;
			}
			const FVector Offset = Leader->GetActorLocation() - Point;
			T.TestTrue(*(Seat + TEXT("its Leader stands on its Seat's side of the gathering")), Offset.GetSafeNormal2D().Equals(Side.Direction, 0.001));
			T.TestNearlyEqual(*(Seat + TEXT("at the set distance from the gathering point")), Offset.Size2D(),
				static_cast<double>(View->RollGathering.LeaderDistance), 1.0);
			T.TestNearlyEqual(*(Seat + TEXT("at the gathering's height")), Leader->GetActorLocation().Z, Point.Z, 1.0);
			T.TestTrue(*(Seat + TEXT("facing its Seat's direction")), FVector::DotProduct(Leader->GetActorForwardVector(), Side.Direction) > 0.99);
			T.TestFalse(*(Seat + TEXT("not walking")), Leader->IsWalking());
			LeaderSpots.Add(Leader->GetActorLocation());
		}
		for (int32 A = 0; A < LeaderSpots.Num(); ++A)
		{
			for (int32 B = A + 1; B < LeaderSpots.Num(); ++B)
			{
				T.TestTrue(*(Game + TEXT("Leaders do not stand on each other")), FVector::Dist2D(LeaderSpots[A], LeaderSpots[B]) > 200.0);
			}
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERollGatheringFourTest, "DynastyOfEras.Presentation.BoardView.RollGathering.FourLeadersGatherBySeat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERollGatheringFourTest::RunTest(const FString& Parameters)
{
	TestLeadersGather(*this, 4, { { 0, South }, { 1, West }, { 2, North }, { 3, East } });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERollGatheringThreeTest, "DynastyOfEras.Presentation.BoardView.RollGathering.ThreeLeadersLeaveTheEastEmpty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERollGatheringThreeTest::RunTest(const FString& Parameters)
{
	TestLeadersGather(*this, 3, { { 0, South }, { 1, West }, { 2, North } });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERollGatheringTwoTest, "DynastyOfEras.Presentation.BoardView.RollGathering.TwoLeadersFaceAway",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERollGatheringTwoTest::RunTest(const FString& Parameters)
{
	TestLeadersGather(*this, 2, { { 0, South }, { 1, North } });
	return true;
}

#endif
