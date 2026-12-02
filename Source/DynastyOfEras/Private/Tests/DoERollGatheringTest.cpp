#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "DoETestGameEventRecorder.h"
#include "Camera/CameraComponent.h"
#include "Engine/LocalPlayer.h"
#include "GAS/DoEActionEffects.h"
#include "Presentation/DoEActionDiceWidget.h"
#include "Presentation/DoEBoardView.h"
#include "Presentation/DoELeaderView.h"
#include "Presentation/DoEMarketBoard.h"
#include "Presentation/DoERollGatheringDie.h"
#include "Presentation/DoETerritoryBoard.h"

using DoE::Test::FDoEGameTestWorld;

// Named, so its helpers do not clash with other test files' in a unity build.
namespace DoE::Test::RollGatheringScene
{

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

	/**
	 * Whether Point shows through the board view's camera, clear of the screen's edges, on a screen as narrow as 4:3. The
	 * camera's field of view is the width of a 16:9 screen, and a narrower screen keeps its height (MaintainYFOV).
	 */
	bool CameraShows(const ADoEBoardView& View, const FVector& Point)
	{
		const UCameraComponent* Camera = View.FindComponentByClass<UCameraComponent>();
		const FVector Local = View.GetCameraRotation().UnrotateVector(Point - View.GetCameraLocation());
		const double HalfHeight = FMath::Tan(FMath::DegreesToRadians(Camera->FieldOfView * 0.5)) * 9.0 / 16.0 * 0.95;
		const double HalfWidth = HalfHeight * 4.0 / 3.0;
		return Local.X > 0.0 && FMath::Abs(Local.Y / Local.X) < HalfWidth && FMath::Abs(Local.Z / Local.X) < HalfHeight;
	}

	/**
	 * About how many pixels tall something Size units tall at Point shows on a 1080-line screen through the board view's
	 * camera (the field of view is a 16:9 screen's width).
	 */
	double PixelsTall(const ADoEBoardView& View, const FVector& Point, double Size)
	{
		const UCameraComponent* Camera = View.FindComponentByClass<UCameraComponent>();
		const double Depth = View.GetCameraRotation().UnrotateVector(Point - View.GetCameraLocation()).X;
		const double HalfHeight = FMath::Tan(FMath::DegreesToRadians(Camera->FieldOfView * 0.5)) * 9.0 / 16.0;
		return Depth > 0.0 ? Size / Depth / (2.0 * HalfHeight) * 1080.0 : 0.0;
	}

	/** About how tall a Leader stands. */
	constexpr double LeaderHeight = 120.0;

	/** The smallest a die and a Leader may show in the Roll Gathering, on a 1080-line screen, to read clearly. */
	constexpr double MinDiePixels = 50.0;
	constexpr double MinLeaderPixels = 80.0;

	/** About how far a Leader reaches out from where it stands, seen from above. */
	constexpr double LeaderRadius = 30.0;

	/** Whether a circle of Radius around Location, seen from above, reaches onto Board's tiles or hexes. */
	bool StandsOn(const AActor& Board, const FVector& Location, double Radius)
	{
		const FBox Box = Board.GetComponentsBoundingBox(true);
		return FBox2D(FVector2D(Box.Min), FVector2D(Box.Max)).ExpandBy(Radius).IsInside(FVector2D(Location));
	}

	/** Whether a circle of Radius around Location, seen from above, reaches onto the Market or any Territory. */
	bool StandsOnAnyBoard(const ADoEBoardView& View, const FVector& Location, double Radius)
	{
		bool bOnBoard = StandsOn(*View.GetMarketBoard(), Location, Radius);
		for (const ADoETerritoryBoard* Board : View.GetTerritoryBoards())
		{
			bOnBoard |= StandsOn(*Board, Location, Radius);
		}
		return bOnBoard;
	}

	/** The height of the table the boards stand on. */
	double TableHeight(const ADoEBoardView& View)
	{
		return View.GetBoardCenter().Z;
	}

	struct FExpectedSide
	{
		int32 Seat;
		FVector Direction;
	};

	/** The Roll Gathering as the Player in ViewerSeat sees it: each Seat in Expected gathers on that side of the Market. */
	void TestLeadersGather(FAutomationTestBase& T, int32 NumPlayers, int32 ViewerSeat, const TArray<FExpectedSide>& Expected)
	{
		FDoEGameTestWorld Test(NumPlayers);
		// One view per Player, made before the game starts so each plays the first Round's scene; Seats come with the start.
		TArray<ADoEBoardView*> Views;
		for (ADoEPlayerController* Controller : Test.Controllers)
		{
			Views.Add(SpawnViewFor(Test, Controller));
		}
		const FString Game = FString::Printf(TEXT("%d Players, seen from Seat %d: "), NumPlayers, ViewerSeat);
		T.TestFalse(*(Game + TEXT("No Roll Gathering plays before the game starts")), Views[0]->IsRollGatheringPlaying());

		Test.GameMode->StartDynastyGame();
		ADoEBoardView* const* Found = Views.FindByPredicate([&Test, ViewerSeat](const ADoEBoardView* Each)
			{ return Each->GetOwner() == Test.ControllerOf(PlayerInSeat(Test, ViewerSeat)); });
		if (!T.TestNotNull(*(Game + TEXT("The viewer's Seat is taken")), Found))
		{
			return;
		}
		ADoEBoardView* View = *Found;
		T.TestTrue(*(Game + TEXT("The first Round's progress starts the Roll Gathering")), View->IsRollGatheringPlaying());

		TickScene(*View, View->GetRollGatheringSeconds() * 0.5f);
		const FVector Center = View->GetBoardCenter();
		T.TestTrue(*(Game + TEXT("The gathering's middle is the middle of the table, on it")), View->GetRollGatheringPoint().Equals(Center, 1.0));
		T.TestTrue(*(Game + TEXT("The camera shows it")), CameraShows(*View, Center));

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
			const FVector Location = Leader->GetActorLocation();
			const FVector Offset = Location - Center;
			T.TestTrue(*(Seat + TEXT("its Leader stands on its Seat's side of the Market")), Offset.GetSafeNormal2D().Equals(Side.Direction, 0.001));
			const double TerritoryAhead = FVector::DotProduct(View->GetTerritoryBoardOf(Player)->GetActorLocation() - Center, Side.Direction);
			T.TestTrue(*(Seat + TEXT("between the Market and its Territory")), FVector::DotProduct(Offset, Side.Direction) < TerritoryAhead);
			T.TestFalse(*(Seat + TEXT("on the table, off the Market and every Territory")), StandsOnAnyBoard(*View, Location, LeaderRadius));
			T.TestNearlyEqual(*(Seat + TEXT("on the table's floor")), Location.Z, TableHeight(*View), 1.0);
			T.TestTrue(*(Seat + TEXT("where its gathering spot is")), Location.Equals(View->GetRollGatheringSpotOf(Player), 0.1));
			T.TestTrue(*(Seat + TEXT("facing its Seat's direction")), FVector::DotProduct(Leader->GetActorForwardVector(), Side.Direction) > 0.99);
			T.TestTrue(*(Seat + TEXT("in the camera")), CameraShows(*View, Location));
			T.TestFalse(*(Seat + TEXT("not walking")), Leader->IsWalking());
			LeaderSpots.Add(Location);
		}
		for (int32 A = 0; A < LeaderSpots.Num(); ++A)
		{
			for (int32 B = A + 1; B < LeaderSpots.Num(); ++B)
			{
				T.TestTrue(*(Game + TEXT("Leaders do not stand on each other")), FVector::Dist2D(LeaderSpots[A], LeaderSpots[B]) > 200.0);
			}
		}
	}
	/**
	 * A GameState as a client's net driver makes it: not the authority. Its initial state is applied with
	 * ReceiveProgress before FinishJoining, as the net driver applies the GameState's first bunch before PostNetInit.
	 */
	ADoEGameState* SpawnClientGameState(const FDoEGameTestWorld& Test)
	{
		ADoEGameState* Client = Test.World->SpawnActorDeferred<ADoEGameState>(ADoEGameState::StaticClass(), FTransform::Identity);
		Client->SwapRoles();
		Client->FinishSpawning(FTransform::Identity);
		return Client;
	}

	/** Replicates Progress into Client as the net driver does: sets the property, then calls its RepNotify. */
	void ReceiveProgress(ADoEGameState& Client, const FDoEGameProgress& Progress)
	{
		const FStructProperty* Property = FindFProperty<FStructProperty>(ADoEGameState::StaticClass(), TEXT("Progress"));
		FDoEGameProgress Old = Client.GetProgress();
		Property->CopyCompleteValue(Property->ContainerPtrToValuePtr<void>(&Client), &Progress);
		Client.ProcessEvent(Client.FindFunctionChecked(TEXT("OnRep_Progress")), &Old);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERollGatheringFourTest, "DynastyOfEras.Presentation.BoardView.RollGathering.FourLeadersGatherBySeat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERollGatheringFourTest::RunTest(const FString& Parameters)
{
	TestLeadersGather(*this, 4, 0, { { 0, South }, { 1, West }, { 2, North }, { 3, East } });
	TestLeadersGather(*this, 4, 2, { { 2, South }, { 3, West }, { 0, North }, { 1, East } });
	TestLeadersGather(*this, 4, 3, { { 3, South }, { 0, West }, { 1, North }, { 2, East } });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERollGatheringThreeTest, "DynastyOfEras.Presentation.BoardView.RollGathering.ThreeLeadersLeaveTheEastEmpty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERollGatheringThreeTest::RunTest(const FString& Parameters)
{
	TestLeadersGather(*this, 3, 0, { { 0, South }, { 1, West }, { 2, North } });
	TestLeadersGather(*this, 3, 1, { { 1, South }, { 2, West }, { 0, North } });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERollGatheringTwoTest, "DynastyOfEras.Presentation.BoardView.RollGathering.TwoLeadersFaceAway",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERollGatheringTwoTest::RunTest(const FString& Parameters)
{
	TestLeadersGather(*this, 2, 0, { { 0, South }, { 1, North } });
	TestLeadersGather(*this, 2, 1, { { 1, South }, { 0, North } });
	return true;
}

namespace
{
	/** The height of the lowest corner of Die. */
	double LowestPointOf(const ADoERollGatheringDie& Die)
	{
		const FQuat Rotation = Die.GetActorQuat();
		const double Reach = FMath::Abs(Rotation.GetAxisX().Z) + FMath::Abs(Rotation.GetAxisY().Z) + FMath::Abs(Rotation.GetAxisZ().Z);
		return Die.GetActorLocation().Z - Die.DieSize * 0.5 * Reach;
	}

	/** Seconds from the scene's start until its dice have come to rest. */
	float SecondsUntilDiceLand(const FDoERollGatheringSettings& S)
	{
		return S.TeleportOutSeconds + S.ArriveSeconds + S.DiceAppearSeconds + S.StrikeSeconds + S.RollSeconds;
	}

	void SetDice(ADoEPlayerState* Player, int32 Die1, int32 Die2)
	{
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, Die1);
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 2, Die2);
	}

	/** Moves Player's Leader to (Q, R), Building a Farm there as a Build would, and publishes it. */
	void BuildAndMoveLeader(ADoEPlayerState& Player, int32 Q, int32 R)
	{
		Player.GetMutableTerritory()->PlaceTile(DoE::Rules::FHex(Q, R), DoE::Rules::FPlacedTile(TEXT("Farm"), DoE::Rules::ETileCategory::Development, 3));
		Player.GetMutableTerritory()->MoveLeader(DoE::Rules::FHex(Q, R));
		Player.PublishTerritoryAndHoldingArea();
	}

	double LeaderDistanceTo(const ADoEBoardView& View, const ADoEPlayerState* Player, int32 Q, int32 R)
	{
		const ADoETerritoryBoard* Board = View.GetTerritoryBoardOf(Player);
		return FVector::Dist2D(Board->GetLeaderView()->GetActorLocation(), Board->GetHexWorldLocation(Q, R));
	}

	/** Whether Player's Leader faces its owner's side of the table: away from the Market. */
	bool FacesOwner(const ADoEBoardView& View, const ADoEPlayerState* Player)
	{
		const ADoETerritoryBoard* Board = View.GetTerritoryBoardOf(Player);
		const FVector Outwards = (Board->GetActorLocation() - View.GetMarketBoard()->GetActorLocation()).GetSafeNormal2D();
		return FVector::DotProduct(Board->GetLeaderView()->GetActorForwardVector(), Outwards) > 0.99;
	}

	/** Plays the scene to its end, as long as it is playing (at most a minute). */
	void TickToSceneEnd(ADoEBoardView& View)
	{
		for (int32 Frame = 0; Frame < 1800 && View.IsRollGatheringPlaying(); ++Frame)
		{
			TickScene(View, FrameSeconds);
		}
	}

	/** Makes Controller the controller of a local player, as on the machine of the human it belongs to, and puts up the Action Dice panel for it. */
	UDoEActionDiceWidget* MakeDiceWidgetFor(ADoEPlayerController* Controller)
	{
		ULocalPlayer* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
		Controller->Player = LocalPlayer;
		LocalPlayer->PlayerController = Controller;
		return CreateWidget<UDoEActionDiceWidget>(Controller, UDoEActionDiceWidget::StaticClass());
	}

	/** Times out turns until the progress reaches Round (at most a few hundred turns). */
	void PlayToRound(const FDoEGameTestWorld& Test, int32 Round)
	{
		for (int32 Turn = 0; Turn < 300 && Test.GameState->GetProgress().Round != Round; ++Turn)
		{
			Test.TimeOutActive();
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERollGatheringDiceTest, "DynastyOfEras.Presentation.BoardView.RollGathering.DiceLandOnTheActionDieValues",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERollGatheringDiceTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	ADoEBoardView* View = SpawnViewFor(Test, Test.Controllers[0]);
	Test.GameMode->StartDynastyGame();

	// Every pip from 1 to 6, and a pair (a Golden Age).
	const TArray<TPair<int32, int32>> Values = { { 1, 2 }, { 3, 4 }, { 5, 6 }, { 6, 6 } };
	for (int32 Seat = 0; Seat < 4; ++Seat)
	{
		SetDice(PlayerInSeat(Test, Seat), Values[Seat].Key, Values[Seat].Value);
	}

	const FDoERollGatheringSettings& Settings = View->RollGathering;
	const float RollStart = SecondsUntilDiceLand(Settings) - Settings.RollSeconds;
	// Just before the strike sends them rolling: the dice wait where they appeared.
	TickScene(*View, RollStart - FrameSeconds);
	TArray<ADoERollGatheringDie*> AllDice;
	for (int32 Seat = 0; Seat < 4; ++Seat)
	{
		AllDice.Append(View->GetRollGatheringDiceOf(PlayerInSeat(Test, Seat)));
	}
	// The roll, frame by frame: fast at first, and never through the table.
	TArray<FVector> Starts;
	for (const ADoERollGatheringDie* Die : AllDice)
	{
		Starts.Add(Die->GetActorLocation());
	}
	// How far each die gets from where it waited, within the first tenth of the roll.
	TArray<double> Farthest;
	Farthest.SetNumZeroed(AllDice.Num());
	for (float Rolled = -FrameSeconds; Rolled < Settings.RollSeconds * 0.1f; Rolled += FrameSeconds)
	{
		TickScene(*View, FrameSeconds);
		for (int32 Index = 0; Index < AllDice.Num(); ++Index)
		{
			Farthest[Index] = FMath::Max(Farthest[Index], FVector::Dist(AllDice[Index]->GetActorLocation(), Starts[Index]));
		}
	}
	for (int32 Index = 0; Index < AllDice.Num(); ++Index)
	{
		TestTrue(FString::Printf(TEXT("The dice set off fast (die %d got %.0f away)"), Index, Farthest[Index]), Farthest[Index] > AllDice[Index]->DieSize * 0.5);
	}
	double Lowest = TNumericLimits<double>::Max();
	double Closest = TNumericLimits<double>::Max();
	for (float Rolled = Settings.RollSeconds * 0.1f; Rolled < Settings.RollSeconds; Rolled += FrameSeconds)
	{
		TickScene(*View, FrameSeconds);
		for (const ADoERollGatheringDie* Die : AllDice)
		{
			Lowest = FMath::Min(Lowest, LowestPointOf(*Die) - TableHeight(*View));
		}
		// A Player's two dice, Action Die 1's and 2's, side by side.
		for (int32 Index = 0; Index + 1 < AllDice.Num(); Index += 2)
		{
			Closest = FMath::Min(Closest, FVector::Dist(AllDice[Index]->GetActorLocation(), AllDice[Index + 1]->GetActorLocation()) / AllDice[Index]->DieSize);
		}
	}
	TestTrue(FString::Printf(TEXT("No die sinks into the table as it rolls (lowest %.2f)"), Lowest), Lowest > -0.5);
	// Further apart than a die's diagonal, so they cannot run into each other however they are turned.
	TestTrue(FString::Printf(TEXT("A Player's two dice never run into each other as they roll (closest %.2f sizes)"), Closest), Closest > UE_SQRT_2);

	TickScene(*View, Settings.HoldSeconds * 0.3f);
	TArray<FVector> Landings;
	TArray<FVector> Before;
	for (int32 Seat = 0; Seat < 4; ++Seat)
	{
		const ADoEPlayerState* Player = PlayerInSeat(Test, Seat);
		const TArray<ADoERollGatheringDie*> Dice = View->GetRollGatheringDiceOf(Player);
		const FString Who = FString::Printf(TEXT("Seat %d: "), Seat);
		if (!TestEqual(*(Who + TEXT("each Player rolls two dice")), Dice.Num(), 2))
		{
			continue;
		}
		const FVector Leader = LeaderOf(*View, Player)->GetActorLocation();
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const ADoERollGatheringDie* Die = Dice[Index];
			const FVector Location = Die->GetActorLocation();
			TestFalse(*(Who + TEXT("the landed dice are shown")), Die->IsHidden());
			const FVector TowardsTerritory = (View->GetTerritoryBoardOf(Player)->GetActorLocation() - Leader).GetSafeNormal2D();
			const double Ahead = FVector::DotProduct(Location - Leader, TowardsTerritory);
			TestTrue(*(Who + TEXT("the dice lie in front of their Leader, towards its Territory")), Ahead > LeaderRadius + Die->DieSize * 0.5);
			TestNearlyEqual(*(Who + TEXT("the dice lie on the table's floor")), LowestPointOf(*Die), TableHeight(*View), 0.5);
			TestFalse(*(Who + TEXT("off the Market and every Territory")), StandsOnAnyBoard(*View, Location, Die->DieSize * UE_HALF_SQRT_2));
			TestTrue(*(Who + TEXT("in the camera")), CameraShows(*View, Location));
			Landings.Add(Location);
		}
		TestEqual(*(Who + TEXT("Action Die 1's die shows its value")), Dice[0]->GetTopValue(), Values[Seat].Key);
		TestEqual(*(Who + TEXT("Action Die 2's die shows its value")), Dice[1]->GetTopValue(), Values[Seat].Value);
	}
	const double DieSize = View->GetRollGatheringDiceOf(PlayerInSeat(Test, 0))[0]->DieSize;
	for (int32 A = 0; A < Landings.Num(); ++A)
	{
		for (int32 B = A + 1; B < Landings.Num(); ++B)
		{
			// Further apart than a die's diagonal, so they cannot overlap however they are turned.
			TestTrue(TEXT("No two dice overlap where they land"), FVector::Dist(Landings[A], Landings[B]) > DieSize * UE_SQRT_2);
		}
	}

	TickScene(*View, Settings.HoldSeconds * 0.4f);
	for (int32 Seat = 0; Seat < 4; ++Seat)
	{
		for (const ADoERollGatheringDie* Die : View->GetRollGatheringDiceOf(PlayerInSeat(Test, Seat)))
		{
			TestTrue(TEXT("Landed dice lie still while their values are shown"), Die->GetActorLocation().Equals(Landings[Before.Num()], 0.01));
			Before.Add(Die->GetActorLocation());
		}
	}

	TickToSceneEnd(*View);
	TestFalse(TEXT("The scene ends"), View->IsRollGatheringPlaying());
	for (int32 Seat = 0; Seat < 4; ++Seat)
	{
		const TArray<ADoERollGatheringDie*> Dice = View->GetRollGatheringDiceOf(PlayerInSeat(Test, Seat));
		if (Dice.Num() == 2)
		{
			TestTrue(TEXT("The dice are gone once the scene ends"), Dice[0]->IsHidden() && Dice[1]->IsHidden());
			TestEqual(TEXT("After the scene Action Die 1's die still shows its value"), Dice[0]->GetTopValue(), Values[Seat].Key);
			TestEqual(TEXT("After the scene Action Die 2's die still shows its value"), Dice[1]->GetTopValue(), Values[Seat].Value);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERollGatheringDieTipsOverTest, "DynastyOfEras.Presentation.RollGatheringDie.TipsOverOntoItsValueWithoutRocking",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERollGatheringDieTipsOverTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ADoERollGatheringDie* Die = Test.World->SpawnActor<ADoERollGatheringDie>();
	for (int32 Value = 1; Value <= 6; ++Value)
	{
		const FString Rolls = FString::Printf(TEXT("Rolling a %d: "), Value);
		Die->SetValue(Value);
		Die->SetRollPath(FVector(0.0, 0.0, 0.0), FVector(200.0, 50.0, 0.0));
		Die->SetRollAlpha(1.f);
		const FQuat Rest = Die->GetActorQuat();
		TestEqual(*(Rolls + TEXT("it comes to rest with its value up")), Die->GetTopValue(), Value);

		// Once it comes within a quarter turn of lying still for the last time, it only ever turns on towards its face: no
		// rocking on an edge, no rocking back up after it lands.
		TArray<double> Angles;
		for (int32 Step = 0; Step <= 300; ++Step)
		{
			Die->SetRollAlpha(Step / 300.f);
			Angles.Add(FMath::RadiansToDegrees(Die->GetActorQuat().AngularDistance(Rest)));
		}
		int32 Close = Angles.Num() - 1;
		while (Close > 0 && Angles[Close - 1] < 90.0)
		{
			--Close;
		}
		bool bTurnedBack = false;
		for (int32 Step = Close + 1; Step < Angles.Num(); ++Step)
		{
			bTurnedBack |= Angles[Step] > Angles[Step - 1] + 0.01;
		}
		TestFalse(*(Rolls + TEXT("it never turns back once it is close to lying on its face")), bTurnedBack);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERollGatheringFramingTest, "DynastyOfEras.Presentation.BoardView.RollGathering.EverySeatSeesEveryLeaderAndDie",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERollGatheringFramingTest::RunTest(const FString& Parameters)
{
	// Each Player's own board view, turned from their Seat.
	FDoEGameTestWorld Test(4);
	TArray<ADoEBoardView*> Views;
	for (ADoEPlayerController* Controller : Test.Controllers)
	{
		Views.Add(SpawnViewFor(Test, Controller));
	}
	Test.GameMode->StartDynastyGame();
	const FDoERollGatheringSettings& Settings = Views[0]->RollGathering;
	const float Landed = SecondsUntilDiceLand(Settings) + Settings.HoldSeconds * 0.3f;
	for (float Elapsed = 0.f; Elapsed < Landed; Elapsed += FrameSeconds)
	{
		for (ADoEBoardView* View : Views)
		{
			TickScene(*View, FrameSeconds);
		}
	}
	for (const ADoEBoardView* View : Views)
	{
		const FString Viewer = FString::Printf(TEXT("Seat %d's view: "), View->GetOwner<ADoEPlayerController>()->GetPlayerState<ADoEPlayerState>()->GetSeat());
		for (int32 Seat = 0; Seat < 4; ++Seat)
		{
			const ADoEPlayerState* Player = PlayerInSeat(Test, Seat);
			const FVector Leader = LeaderOf(*View, Player)->GetActorLocation();
			TestTrue(*(Viewer + FString::Printf(TEXT("shows Seat %d's Leader, feet and head"), Seat)),
				CameraShows(*View, Leader) && CameraShows(*View, Leader + FVector(0.0, 0.0, 120.0)));
			TestTrue(*(Viewer + FString::Printf(TEXT("shows Seat %d's Leader at least %.0f px tall at 1080p (%.0f)"), Seat, MinLeaderPixels,
				PixelsTall(*View, Leader, LeaderHeight))), PixelsTall(*View, Leader, LeaderHeight) >= MinLeaderPixels);
			for (const ADoERollGatheringDie* Die : View->GetRollGatheringDiceOf(Player))
			{
				TestTrue(*(Viewer + FString::Printf(TEXT("shows Seat %d's dice"), Seat)), CameraShows(*View, Die->GetActorLocation()));
				TestTrue(*(Viewer + FString::Printf(TEXT("shows Seat %d's dice at least %.0f px across at 1080p (%.0f)"), Seat, MinDiePixels,
					PixelsTall(*View, Die->GetActorLocation(), Die->DieSize))), PixelsTall(*View, Die->GetActorLocation(), Die->DieSize) >= MinDiePixels);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERollGatheringReturnTest, "DynastyOfEras.Presentation.BoardView.RollGathering.LeadersAndCameraGoBackWhenItEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERollGatheringReturnTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ADoEBoardView* View = SpawnViewFor(Test, Test.Controllers[0]);
	UDoETestRollGatheringRecorder* Recorder = NewObject<UDoETestRollGatheringRecorder>();
	Recorder->Listen(View);
	ADoEPlayerState* Mover = FDoEGameTestWorld::PlayerOf(Test.Controllers[1]);
	ADoEPlayerState* Stayer = FDoEGameTestWorld::PlayerOf(Test.Controllers[0]);

	Test.GameMode->StartDynastyGame();
	TestEqual(TEXT("The scene start is announced once"), Recorder->Started, 1);
	TickScene(*View, View->GetRollGatheringSeconds() * 0.4f);

	// A Free Action Builds and moves the Leader while it is away at the gathering.
	BuildAndMoveLeader(*Mover, 2, 0);
	TickScene(*View, 0.5f);
	const ADoELeaderView* MoverLeader = LeaderOf(*View, Mover);
	TestFalse(TEXT("A Leader at the gathering does not walk to its new hex"), MoverLeader->IsWalking());
	TestTrue(TEXT("It stays at the gathering"), MoverLeader->GetActorLocation().Equals(View->GetRollGatheringSpotOf(Mover), 0.1));
	TestEqual(TEXT("The end is not announced before the scene ends"), Recorder->Ended, 0);

	TickToSceneEnd(*View);
	TestFalse(TEXT("The scene ends"), View->IsRollGatheringPlaying());
	TestEqual(TEXT("The end is announced once"), Recorder->Ended, 1);
	TestTrue(TEXT("The moved Leader is back on its latest Leader hex"), LeaderDistanceTo(*View, Mover, 2, 0) < 1.0);
	TestTrue(TEXT("The other Leader is back on its Capital"), LeaderDistanceTo(*View, Stayer, 0, 0) < 1.0);
	TestTrue(TEXT("The Leaders face their owners again"), FacesOwner(*View, Mover) && FacesOwner(*View, Stayer));
	TestFalse(TEXT("The Leaders stand still"), MoverLeader->IsWalking());

	// The camera as a board view that never played the scene has it: on the viewer's own Territory.
	ADoEBoardView* Reference = SpawnViewFor(Test, Test.Controllers[0]);
	TickScene(*View, 3.f);
	TickScene(*Reference, 3.f);
	TestTrue(TEXT("The camera is back where the viewer was looking"), View->GetCameraLocation().Equals(Reference->GetCameraLocation(), 1.0));
	TestTrue(TEXT("The camera has its turn back"), View->GetCameraRotation().Equals(Reference->GetCameraRotation(), 0.1));
	TestEqual(TEXT("The end is announced only once"), Recorder->Ended, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERollGatheringOnlyNewRoundsTest, "DynastyOfEras.Presentation.BoardView.RollGathering.PlaysOnlyForANewRound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERollGatheringOnlyNewRoundsTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ADoEBoardView* View = SpawnViewFor(Test, Test.Controllers[0]);
	UDoETestRollGatheringRecorder* Recorder = NewObject<UDoETestRollGatheringRecorder>();
	Recorder->Listen(View);

	Test.StartGame();
	TestTrue(TEXT("The first Round plays the scene, even once its first turn has started"), View->IsRollGatheringPlaying());
	TickToSceneEnd(*View);

	Test.TimeOutActive();
	TickScene(*View, 0.1f);
	TestFalse(TEXT("A new turn does not play the scene"), View->IsRollGatheringPlaying());

	for (int32 Turn = 0; Turn < 10 && Test.GameState->GetProgress().Lap != 2; ++Turn)
	{
		Test.TimeOutActive();
	}
	TestEqual(TEXT("Lap 2 has started"), Test.GameState->GetProgress().Lap, 2);
	TickScene(*View, 0.1f);
	TestFalse(TEXT("Lap 2 does not play the scene"), View->IsRollGatheringPlaying());
	TestEqual(TEXT("Only the first Round started a scene so far"), Recorder->Started, 1);

	PlayToRound(Test, 2);
	TestTrue(TEXT("The next Round's progress arrives with nobody active"), Test.Active() == nullptr);
	TestTrue(TEXT("The next Round plays the scene again"), View->IsRollGatheringPlaying());
	TestEqual(TEXT("A second scene started"), Recorder->Started, 2);

	// As on a client that joins, or rejoins, while the next Round's scene plays on the others' screens.
	ADoEBoardView* Late = SpawnViewFor(Test, Test.Controllers[1]);
	TickScene(*Late, View->GetRollGatheringSeconds() * 0.5f);
	TestFalse(TEXT("A board view made in the middle of a game plays no scene"), Late->IsRollGatheringPlaying());
	const ADoEPlayerState* Player = FDoEGameTestWorld::PlayerOf(Test.Controllers[1]);
	TestFalse(TEXT("Its Leaders stay on their hexes"), LeaderOf(*Late, Player)->IsHeldForRollGathering());
	TestTrue(TEXT("Its Leaders stand on their Leader hexes"), LeaderDistanceTo(*Late, Player, 0, 0) < 1.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERollGatheringDicePanelTest, "DynastyOfEras.Presentation.BoardView.RollGathering.DicePanelShowsWhenItEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERollGatheringDicePanelTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ADoEBoardView* View = SpawnViewFor(Test, Test.Controllers[0]);
	UDoEActionDiceWidget* Panel = MakeDiceWidgetFor(Test.Controllers[0]);
	Panel->FollowRollGathering(View);
	TestTrue(TEXT("The panel shows before any Round is rolled"), Panel->AreActionDiceShown());

	Test.GameMode->StartDynastyGame();
	TestFalse(TEXT("The panel hides as the scene starts"), Panel->AreActionDiceShown());
	TickScene(*View, View->GetRollGatheringSeconds() - 0.2f);
	TestFalse(TEXT("The panel stays hidden while the scene plays"), Panel->AreActionDiceShown());
	TickToSceneEnd(*View);
	TestTrue(TEXT("The panel shows once the scene ends"), Panel->AreActionDiceShown());

	PlayToRound(Test, 2);
	TestTrue(TEXT("The next Round's scene plays"), View->IsRollGatheringPlaying());
	// As on a client that joins while the scene plays on the others' screens.
	ADoEBoardView* LateView = SpawnViewFor(Test, Test.Controllers[1]);
	UDoEActionDiceWidget* LatePanel = MakeDiceWidgetFor(Test.Controllers[1]);
	LatePanel->FollowRollGathering(LateView);
	TickScene(*LateView, 0.5f);
	TestTrue(TEXT("A late joiner's panel shows at once"), LatePanel->AreActionDiceShown());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERoundRolledNotOnJoiningTest, "DynastyOfEras.Game.GameState.RoundRolledNotForTheProgressFoundOnJoining",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERoundRolledNotOnJoiningTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->StartDynastyGame();
	const FDoEGameProgress Rolled = Test.GameState->GetProgress();
	if (!TestTrue(TEXT("The game's first Round is rolled and nobody is active yet"), Rolled.Phase == EDoEGamePhase::InProgress
		&& Rolled.Era == EDoEEra::Ancient && Rolled.Round == 1 && !Rolled.ActivePlayer))
	{
		return false;
	}
	FDoEGameProgress SecondRound = Rolled;
	SecondRound.Round = Rolled.Round + 1;
	FDoEGameProgress ThirdRound = Rolled;
	ThirdRound.Round = Rolled.Round + 2;

	// Rejoins while a later Round's Roll Gathering plays on the others' screens: its first bunch already holds that Round.
	ADoEGameState* Late = SpawnClientGameState(Test);
	UDoETestGameEventRecorder* LateEvents = NewObject<UDoETestGameEventRecorder>();
	LateEvents->Listen(Late);
	ReceiveProgress(*Late, SecondRound);
	TestEqual(TEXT("The progress a client finds on joining rolls no Round"), LateEvents->RoundsRolled, 0);
	Late->PostNetInit();
	ReceiveProgress(*Late, ThirdRound);
	TestEqual(TEXT("A Round rolled after it joined does"), LateEvents->RoundsRolled, 1);

	// Joins as the game starts: the last Player's login starts it, so every client's first bunch can hold the first Round.
	ADoEGameState* Starting = SpawnClientGameState(Test);
	UDoETestGameEventRecorder* StartingEvents = NewObject<UDoETestGameEventRecorder>();
	StartingEvents->Listen(Starting);
	ReceiveProgress(*Starting, Rolled);
	TestEqual(TEXT("The game's first Round, found on joining, is rolled"), StartingEvents->RoundsRolled, 1);

	// Joined before the game started: its first bunch held no progress, so the game's start arrives after it joined.
	ADoEGameState* Early = SpawnClientGameState(Test);
	UDoETestGameEventRecorder* EarlyEvents = NewObject<UDoETestGameEventRecorder>();
	EarlyEvents->Listen(Early);
	Early->PostNetInit();
	ReceiveProgress(*Early, Rolled);
	TestEqual(TEXT("The game's first Round, received after joining, is rolled"), EarlyEvents->RoundsRolled, 1);
	return true;
}

} // namespace DoE::Test::RollGatheringScene

#endif
