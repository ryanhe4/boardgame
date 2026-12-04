#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/Reverse.h"
#include "Components/StaticMeshComponent.h"
#include "DoECameraTestUtils.h"
#include "DoEGameTestWorld.h"
#include "Data/DoELeaderDefinition.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoEBoardView.h"
#include "Presentation/DoELeaderView.h"
#include "Presentation/DoEMarketBoard.h"
#include "Presentation/DoETerritoryBoard.h"
#include "Materials/MaterialInstanceDynamic.h"

using namespace DoE::Rules;
using DoE::Test::FDoEGameTestWorld;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETerritoryBoardShowsTerritoryTest, "DynastyOfEras.Presentation.TerritoryBoard.ShowsTerrainAndTiles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETerritoryBoardShowsTerritoryTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();

	ADoETerritoryBoard* Board = Test.World->SpawnActor<ADoETerritoryBoard>();
	Board->ShowTerritoryOf(Player);

	TestEqual(TEXT("Every hex of the Territory is drawn"), Board->GetNumHexesShown(), 37);
	TestEqual(TEXT("Only the Capital is drawn as a tile"), Board->GetNumTilesShown(), 1);
	TestTrue(TEXT("The Capital stands at the center"), Board->IsTileShownAt(0, 0));
	TestTrue(TEXT("The Capital shows no Tile Value"), Board->GetTileValueTextAt(0, 0).IsEmpty());

	Player->GetMutableTerritory()->PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
	Player->PublishPlayerMirrors();

	TestEqual(TEXT("A Built tile is drawn as soon as the Territory changes"), Board->GetNumTilesShown(), 2);
	TestTrue(TEXT("The Farm is drawn on its hex"), Board->IsTileShownAt(1, 0));
	TestEqual(TEXT("The Farm shows its Tile Value"), Board->GetTileValueTextAt(1, 0).ToString(), FString(TEXT("3")));
	TestFalse(TEXT("No tile is drawn on an empty hex"), Board->IsTileShownAt(0, 1));

	const FVector Center = Board->GetHexWorldLocation(0, 0);
	const FVector East = Board->GetHexWorldLocation(1, 0);
	const FVector SouthEast = Board->GetHexWorldLocation(0, 1);
	TestNearlyEqual(TEXT("Neighboring hexes are the same distance apart"), FVector::Dist(Center, East), FVector::Dist(Center, SouthEast), 0.01);
	TestNearlyEqual(TEXT("Neighbors of a neighbor are that distance apart too"), FVector::Dist(East, SouthEast), FVector::Dist(Center, East), 0.01);

	Board->SetActorLocation(FVector(1000.0, 0.0, 0.0));
	TestNearlyEqual(TEXT("Hex locations move with the board"), Board->GetHexWorldLocation(0, 0).X, 1000.0, 0.01);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETerritoryBoardShowsChopNumbersTest, "DynastyOfEras.Presentation.TerritoryBoard.ShowsForestAndChopNumbers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETerritoryBoardShowsChopNumbersTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const FHex Forest(2, -1);
	const FHex BuiltForest(1, 0);
	for (FDoEMapHex& Hex : Test.GameMode->TerritoryMap->Hexes)
	{
		if ((Hex.Q == Forest.Q && Hex.R == Forest.R) || (Hex.Q == BuiltForest.Q && Hex.R == BuiltForest.R))
		{
			Hex.Terrain = EDoETerrain::Forest;
		}
	}
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();

	ADoETerritoryBoard* Board = Test.World->SpawnActor<ADoETerritoryBoard>();
	Board->ShowTerritoryOf(Player);

	TestEqual(TEXT("Both Forest hexes are drawn as Forest"), Board->GetNumHexesShownOf(EDoETerrain::Forest), 2);
	const FDoEMeshLook* ForestLook = Board->TerrainLooks.Find(EDoETerrain::Forest);
	const FDoEMeshLook* PlainsLook = Board->TerrainLooks.Find(EDoETerrain::Plains);
	TestTrue(TEXT("Forest looks unlike Plains"), ForestLook && PlainsLook && !ForestLook->Tint.Equals(PlainsLook->Tint));

	const int32 Number = Player->GetTerritory()->GetChopNumber(Forest).Get(0);
	TestEqual(TEXT("A Forest hex shows its Chop number"), Board->GetChopNumberTextAt(Forest.Q, Forest.R).ToString(), FString::FromInt(Number));
	TestTrue(TEXT("A Plains hex shows no Chop number"), Board->GetChopNumberTextAt(0, 1).IsEmpty());

	Player->GetMutableTerritory()->PlaceTile(BuiltForest, FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
	Player->PublishPlayerMirrors();
	TestTrue(TEXT("A Forest hex under a tile shows the tile, not its Chop number"), Board->GetChopNumberTextAt(BuiltForest.Q, BuiltForest.R).IsEmpty());
	TestEqual(TEXT("The open Forest still shows its Chop number"), Board->GetChopNumberTextAt(Forest.Q, Forest.R).ToString(), FString::FromInt(Number));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETerritoryBoardShowsUpgradeMarksTest, "DynastyOfEras.Presentation.TerritoryBoard.HighlightsUpgradeMarks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETerritoryBoardShowsUpgradeMarksTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();

	ADoETerritoryBoard* Board = Test.World->SpawnActor<ADoETerritoryBoard>();
	Board->ShowTerritoryOf(Player);
	TestEqual(TEXT("A new Territory shows no Upgrade marks"), Board->GetNumUpgradeMarksShown(), 0);

	Player->GetMutableTerritory()->MarkUpgrade(FHex(1, 0));
	Player->GetMutableTerritory()->MarkUpgrade(FHex(0, 1));
	Player->PublishPlayerMirrors();
	TestEqual(TEXT("Both marks are highlighted as soon as the Territory changes"), Board->GetNumUpgradeMarksShown(), 2);
	TestTrue(TEXT("The marked hex is highlighted"), Board->IsUpgradeMarkShownAt(1, 0));
	TestFalse(TEXT("An unmarked hex is not"), Board->IsUpgradeMarkShownAt(-1, 0));

	Player->GetMutableTerritory()->PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
	Player->PublishPlayerMirrors();
	TestTrue(TEXT("The highlight stays under a tile Built on the mark"), Board->IsUpgradeMarkShownAt(1, 0));

	Board->ShowTerritoryOf(Test.Waiting());
	TestEqual(TEXT("Another Player's Territory shows its own marks only"), Board->GetNumUpgradeMarksShown(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETerritoryBoardSwitchPlayerTest,"DynastyOfEras.Presentation.TerritoryBoard.FollowsOnlyItsPlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETerritoryBoardSwitchPlayerTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Active = Test.Active();
	ADoEPlayerState* Waiting = Test.Waiting();

	ADoETerritoryBoard* Board = Test.World->SpawnActor<ADoETerritoryBoard>();
	Board->ShowTerritoryOf(Active);
	Board->ShowTerritoryOf(Waiting);
	TestTrue(TEXT("The board reports the Player it shows"), Board->GetShownPlayer() == Waiting);

	Active->GetMutableTerritory()->PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
	Active->PublishPlayerMirrors();
	TestFalse(TEXT("Another Player's Build is not drawn"), Board->IsTileShownAt(1, 0));

	Waiting->GetMutableTerritory()->PlaceTile(FHex(-1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 5));
	Waiting->PublishPlayerMirrors();
	TestTrue(TEXT("The shown Player's Build is drawn"), Board->IsTileShownAt(-1, 0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEMarketBoardShowsSectorsTest, "DynastyOfEras.Presentation.MarketBoard.ShowsEverySector",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEMarketBoardShowsSectorsTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ADoEMarketBoard* Board = Test.World->SpawnActor<ADoEMarketBoard>();
	Board->ShowMarketOf(Test.GameState);

	for (int32 Sector = 1; Sector <= 6; ++Sector)
	{
		TestEqual(FString::Printf(TEXT("Sector %d is drawn, empty, before the game starts"), Sector), Board->GetSectorTilesShown(Sector).Num(), 0);
	}

	Test.StartGame();
	for (int32 Sector = 1; Sector <= 6; ++Sector)
	{
		TestEqual(FString::Printf(TEXT("Sector %d shows the three Farms dealt to it"), Sector), Board->GetSectorTilesShown(Sector),
			TArray<FName>({ TEXT("Farm"), TEXT("Farm"), TEXT("Farm") }));
	}
	TestEqual(TEXT("Each Sector is labelled with its number"), Board->GetSectorLabelText(4).ToString(), FString(TEXT("4")));
	TestTrue(TEXT("Sectors sit apart from each other"),
		!Board->GetSectorWorldLocation(1).Equals(Board->GetSectorWorldLocation(2)));

	TArray<FDoEMarketSector> Market;
	Market.SetNum(6);
	Market[2].Tiles = { TEXT("Farm") };
	Test.GameState->SetMarket(Market);
	TestEqual(TEXT("An Acquired tile disappears from its Sector"), Board->GetSectorTilesShown(3), TArray<FName>({ TEXT("Farm") }));
	TestEqual(TEXT("An emptied Sector shows nothing"), Board->GetSectorTilesShown(1).Num(), 0);
	TestEqual(TEXT("There is no Sector 7"), Board->GetSectorTilesShown(7).Num(), 0);

	ADoEMarketBoard* LateBoard = Test.World->SpawnActor<ADoEMarketBoard>();
	LateBoard->ShowMarketOf(Test.GameState);
	TestEqual(TEXT("A board made later shows the Market as it is"), LateBoard->GetSectorTilesShown(3), TArray<FName>({ TEXT("Farm") }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEMarketBoardELayoutTest, "DynastyOfEras.Presentation.MarketBoard.SectorsStandInTheELayout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEMarketBoardELayoutTest::RunTest(const FString& Parameters)
{
	// Four Players: the most tiles a Sector holds (five).
	FDoEGameTestWorld Test(4);
	ADoEMarketBoard* Board = Test.World->SpawnActor<ADoEMarketBoard>();
	Board->SetActorLocation(FVector(1000.0, -500.0, 20.0));
	Test.StartGame();
	Board->ShowMarketOf(Test.GameState);

	// The E layout (#117 prototype), in Seat 0's board frame (X north, Y east), read like a page from the south: Sectors 1
	// and 2 in the far row, 3, the Black Market and 4 in the middle row, 5 and 6 in the near row.
	const FVector Expected[] = {
		FVector(390.0, -150.0, 0.0), FVector(390.0, 150.0, 0.0),
		FVector(0.0, -425.0, 0.0), FVector(0.0, 425.0, 0.0),
		FVector(-390.0, -150.0, 0.0), FVector(-390.0, 150.0, 0.0),
	};
	for (int32 Sector = 1; Sector <= 6; ++Sector)
	{
		const FVector Offset = Board->GetSectorWorldLocation(Sector) - Board->GetActorLocation();
		TestTrue(FString::Printf(TEXT("Sector %d stands at %s (was %s)"), Sector, *Expected[Sector - 1].ToString(), *Offset.ToString()),
			Offset.Equals(Expected[Sector - 1], 0.01));
	}
	TestTrue(TEXT("The Black Market stands in the middle"), Board->GetBlackMarketWorldLocation().Equals(Board->GetActorLocation(), 0.01));

	// No two Sectors' plates, numbers or tiles overlap, nor any of them the Black Market.
	for (int32 A = 1; A <= 6; ++A)
	{
		for (int32 B = A + 1; B <= 6; ++B)
		{
			TestFalse(FString::Printf(TEXT("Sectors %d and %d do not overlap"), A, B),
				Board->GetSectorWorldBounds(A).Intersect(Board->GetSectorWorldBounds(B)));
		}
		TestFalse(FString::Printf(TEXT("Sector %d does not overlap the Black Market"), A),
			Board->GetSectorWorldBounds(A).Intersect(Board->GetBlackMarketWorldBounds()));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEMarketBoardShowsBlackMarketTest, "DynastyOfEras.Presentation.MarketBoard.ShowsTheBlackMarket",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEMarketBoardShowsBlackMarketTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ADoEMarketBoard* Board = Test.World->SpawnActor<ADoEMarketBoard>();
	Board->ShowMarketOf(Test.GameState);
	TestEqual(TEXT("The Black Market is drawn, empty, before the game starts"), Board->GetBlackMarketTilesShown().Num(), 0);
	TestTrue(TEXT("Its price is shown"), Board->GetBlackMarketLabelText().ToString().Contains(TEXT("2 Gold")));

	Test.StartGame();
	TestEqual(TEXT("It shows the eight tiles dealt to it"), Board->GetBlackMarketTilesShown(), Test.GameState->GetBlackMarket());
	TestEqual(TEXT("Eight tiles"), Board->GetBlackMarketTilesShown().Num(), 8);

	// Eight tiles stand in a strip of four by two: two lines one behind the other (X), four side by side in each (Y).
	TSet<int32> Lines;
	TSet<int32> Columns;
	for (int32 Index = 0; Index < 8; ++Index)
	{
		const FVector Offset = Board->GetBlackMarketTileWorldLocation(Index) - Board->GetBlackMarketWorldLocation();
		Lines.Add(FMath::RoundToInt32(Offset.X));
		Columns.Add(FMath::RoundToInt32(Offset.Y));
		TestTrue(FString::Printf(TEXT("Black Market tile %d stands inside the strip"), Index),
			Board->GetBlackMarketWorldBounds().IsInsideXY(Board->GetBlackMarketTileWorldLocation(Index)));
	}
	TestEqual(TEXT("The tiles stand in two lines"), Lines.Num(), 2);
	TestEqual(TEXT("Four tiles side by side in each line"), Columns.Num(), 4);

	Test.GameState->SetBlackMarket({ TEXT("Shrine"), TEXT("Shrine") });
	TestEqual(TEXT("A change shows at once"), Board->GetBlackMarketTilesShown(), TArray<FName>({ TEXT("Shrine"), TEXT("Shrine") }));

	ADoEMarketBoard* LateBoard = Test.World->SpawnActor<ADoEMarketBoard>();
	LateBoard->ShowMarketOf(Test.GameState);
	TestEqual(TEXT("A board made later shows the Black Market as it is"), LateBoard->GetBlackMarketTilesShown().Num(), 2);
	return true;
}

namespace
{
	/** Ticks the view, its boards and their Leaders as a running game would, for Seconds in 30 fps frames. */
	void TickView(ADoEBoardView& View, float Seconds)
	{
		for (float Elapsed = 0.f; Elapsed < Seconds; Elapsed += 1.f / 30.f)
		{
			View.Tick(1.f / 30.f);
			for (ADoETerritoryBoard* Board : View.GetTerritoryBoards())
			{
				if (Board->IsActorTickEnabled())
				{
					Board->Tick(1.f / 30.f);
				}
				ADoELeaderView* Leader = Board->GetLeaderView();
				if (Leader && Leader->IsActorTickEnabled())
				{
					Leader->Tick(1.f / 30.f);
				}
			}
		}
	}

	double HorizontalDistance(const FVector& A, const FVector& B)
	{
		return FVector::Dist2D(A, B);
	}

	/** A board view seen by Viewer (null for none), ticked for Seconds so its boards are laid out and its camera settled. */
	ADoEBoardView* SpawnSettledView(FDoEGameTestWorld& Test, AActor* Viewer, float Seconds)
	{
		FActorSpawnParameters Spawn;
		Spawn.Owner = Viewer;
		ADoEBoardView* View = Test.World->SpawnActor<ADoEBoardView>(Spawn);
		TickView(*View, Seconds);
		return View;
	}

	/** The first entry of All that is not Excluded; null if there is none. */
	template <typename ElementType>
	ElementType FirstOtherThan(const TArray<ElementType>& All, const UObject* Excluded)
	{
		for (const ElementType& Entry : All)
		{
			if (Entry != Excluded)
			{
				return Entry;
			}
		}
		return nullptr;
	}

	/** The board camera the spec asks for (#147): how far it looks below the horizon, how far it stands from its focus, and its vertical field of view. */
	constexpr double SpecCameraPitchDegrees = 56.0;
	constexpr double SpecCameraDistance = 2306.2;
	constexpr double SpecVerticalFOVDegrees = 40.0;
}

namespace
{
	/** Where a Seat's Territory lies from the Market, as seen from above: the viewer's Seat south (-X), then clockwise. */
	struct FExpectedSide
	{
		int32 Seat;
		FVector Direction;
	};

	const FVector South(-1.0, 0.0, 0.0);
	const FVector West(0.0, -1.0, 0.0);
	const FVector North(1.0, 0.0, 0.0);
	const FVector East(0.0, 1.0, 0.0);

	/** A radius-3 Territory spans 7 hexes. */
	double TerritoryWidth(const ADoETerritoryBoard& Board)
	{
		return 7.0 * FMath::Sqrt(3.0) * Board.HexSize;
	}

	/** Whether the Leader faces its owner's side of the table: away from the Market, at the center. */
	bool FacesOwner(const ADoEBoardView& View, const ADoETerritoryBoard& Board)
	{
		const FVector Outwards = (Board.GetActorLocation() - View.GetMarketBoard()->GetActorLocation()).GetSafeNormal2D();
		return FVector::DotProduct(Board.GetLeaderView()->GetActorForwardVector(), Outwards) > 0.99;
	}

	ADoEPlayerController* ControllerInSeat(const FDoEGameTestWorld& Test, int32 Seat)
	{
		for (ADoEPlayerController* Controller : Test.Controllers)
		{
			if (FDoEGameTestWorld::PlayerOf(Controller)->GetSeat() == Seat)
			{
				return Controller;
			}
		}
		return nullptr;
	}

	/** No viewer: a board view with no PlayerController, as a spectator's or a test's. */
	constexpr int32 NoViewer = INDEX_NONE;

	/**
	 * The board as the Player in ViewerSeat sees it (or nobody, for NoViewer): each Seat in Expected has its Territory on
	 * that side of the Market.
	 */
	void TestSeatLayout(FAutomationTestBase& T, int32 NumPlayers, int32 ViewerSeat, const TArray<FExpectedSide>& Expected)
	{
		FDoEGameTestWorld Test(NumPlayers);
		Test.StartGame();
		ADoEPlayerController* Viewer = ViewerSeat == NoViewer ? nullptr : ControllerInSeat(Test, ViewerSeat);
		if (ViewerSeat != NoViewer && !T.TestNotNull(TEXT("The viewer's Seat is taken"), Viewer))
		{
			return;
		}
		ADoEBoardView* View = SpawnSettledView(Test, Viewer, 1.f);

		const FString Game = ViewerSeat == NoViewer ? FString::Printf(TEXT("%d Players, no viewer: "), NumPlayers)
			: FString::Printf(TEXT("%d Players, seen from Seat %d: "), NumPlayers, ViewerSeat);
		const FVector Market = View->GetMarketBoard()->GetActorLocation();
		T.TestTrue(Game + TEXT("The Market stands at the board's center"), Market.Equals(View->GetBoardCenter(), 0.01));

		const TArray<ADoETerritoryBoard*> Boards = View->GetTerritoryBoards();
		if (!T.TestEqual(Game + TEXT("One Territory is drawn per Player"), Boards.Num(), NumPlayers))
		{
			return;
		}
		const double Distance = FVector::Dist2D(Boards[0]->GetActorLocation(), Market);
		for (const FExpectedSide& Side : Expected)
		{
			ADoEPlayerController* Controller = ControllerInSeat(Test, Side.Seat);
			if (!T.TestNotNull(*(Game + FString::Printf(TEXT("Seat %d is taken"), Side.Seat)), Controller))
			{
				continue;
			}
			const ADoEPlayerState* Player = FDoEGameTestWorld::PlayerOf(Controller);
			const ADoETerritoryBoard* Board = View->GetTerritoryBoardOf(Player);
			const FVector Offset = Board->GetActorLocation() - Market;
			const FString Seat = Game + FString::Printf(TEXT("Seat %d: "), Side.Seat);
			T.TestTrue(Seat + TEXT("its Territory lies on its side of the Market"), Offset.GetSafeNormal2D().Equals(Side.Direction, 0.001));
			T.TestTrue(Seat + TEXT("the board view knows that side"), View->GetSeatDirectionOf(Player).Equals(Side.Direction, 0.001));
			T.TestNearlyEqual(*(Seat + TEXT("every Territory is as far from the Market")), Offset.Size2D(), Distance, 0.01);
			T.TestTrue(Seat + TEXT("its Territory clears the Market"), Offset.Size2D() > TerritoryWidth(*Board));
			T.TestTrue(Seat + TEXT("its Territory is turned to face the Market"),
				FVector::DotProduct(Board->GetActorForwardVector(), -Side.Direction) > 0.999);
			T.TestTrue(Seat + TEXT("its Leader faces its owner, away from the Market"), FacesOwner(*View, *Board));
		}
		for (int32 A = 0; A < Boards.Num(); ++A)
		{
			for (int32 B = A + 1; B < Boards.Num(); ++B)
			{
				T.TestTrue(Game + TEXT("Territories do not overlap"),
					HorizontalDistance(Boards[A]->GetActorLocation(), Boards[B]->GetActorLocation()) > TerritoryWidth(*Boards[A]));
			}
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewChosenOutlineTest, "DynastyOfEras.Presentation.BoardView.DrawsTheChosenTileOutline",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewChosenOutlineTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	FActorSpawnParameters Spawn;
	Spawn.Owner = Test.Controllers[0];
	ADoEBoardView* View = Test.World->SpawnActor<ADoEBoardView>(Spawn);
	if (!TestNotNull(TEXT("The board view has the outline material"), View->ChosenOutlineMaterial.Get()))
	{
		return false;
	}
	const UMaterialInstanceDynamic* Outline = View->GetChosenOutlineInstance();
	if (!TestNotNull(TEXT("Its camera draws the outline from the start"), Outline))
	{
		return false;
	}
	TestEqual(TEXT("made from that material"), Outline->Parent.Get(), View->ChosenOutlineMaterial.Get());
	float Thickness = 0.f;
	TestTrue(TEXT("with the view's thickness"), Outline->GetScalarParameterValue(TEXT("Thickness"), Thickness) && Thickness == View->ChosenOutlineThickness);
	FLinearColor Color;
	TestTrue(TEXT("and color"), Outline->GetVectorParameterValue(TEXT("OutlineColor"), Color) && Color == View->ChosenOutlineColor);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewShowsEveryTerritoryTest, "DynastyOfEras.Presentation.BoardView.ShowsEveryTerritoryAndTheMarket",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewShowsEveryTerritoryTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	FActorSpawnParameters Spawn;
	Spawn.Owner = Test.Controllers[0];
	ADoEBoardView* View = Test.World->SpawnActor<ADoEBoardView>(Spawn);

	TestEqual(TEXT("No Territory is drawn before the game starts"), View->GetTerritoryBoards().Num(), 0);
	TestNotNull(TEXT("The Market is drawn from the start"), View->GetMarketBoard());

	Test.StartGame();
	const TArray<ADoETerritoryBoard*> Boards = View->GetTerritoryBoards();
	if (!TestEqual(TEXT("One Territory is drawn per Player"), Boards.Num(), 4))
	{
		return false;
	}
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const ADoEPlayerState* Player = Boards[Index]->GetShownPlayer();
		TestTrue(FString::Printf(TEXT("Territory %d is the Player in Seat %d"), Index + 1, Index), Player && Player->GetSeat() == Index);
		TestTrue(TEXT("Each Player's Territory can be found"), View->GetTerritoryBoardOf(Player) == Boards[Index]);
		TestEqual(TEXT("Each Territory shows its 37 hexes"), Boards[Index]->GetNumHexesShown(), 37);
	}
	TestEqual(TEXT("The Market board shows the dealt Market"), View->GetMarketBoard()->GetSectorTilesShown(1).Num(),
		Test.GameState->GetMarketSector(1).Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewSeatsFourTest, "DynastyOfEras.Presentation.BoardView.FourSeatsSitClockwiseFromTheViewerInTheSouth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewSeatsFourTest::RunTest(const FString& Parameters)
{
	TestSeatLayout(*this, 4, 0, { { 0, South }, { 1, West }, { 2, North }, { 3, East } });
	TestSeatLayout(*this, 4, 1, { { 1, South }, { 2, West }, { 3, North }, { 0, East } });
	TestSeatLayout(*this, 4, 2, { { 2, South }, { 3, West }, { 0, North }, { 1, East } });
	TestSeatLayout(*this, 4, 3, { { 3, South }, { 0, West }, { 1, North }, { 2, East } });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewSeatsThreeTest, "DynastyOfEras.Presentation.BoardView.ThreeSeatsLeaveTheEastEmpty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewSeatsThreeTest::RunTest(const FString& Parameters)
{
	TestSeatLayout(*this, 3, 0, { { 0, South }, { 1, West }, { 2, North } });
	TestSeatLayout(*this, 3, 1, { { 1, South }, { 2, West }, { 0, North } });
	TestSeatLayout(*this, 3, 2, { { 2, South }, { 0, West }, { 1, North } });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewSeatsTwoTest, "DynastyOfEras.Presentation.BoardView.TwoSeatsFaceEachOther",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewSeatsTwoTest::RunTest(const FString& Parameters)
{
	TestSeatLayout(*this, 2, 0, { { 0, South }, { 1, North } });
	TestSeatLayout(*this, 2, 1, { { 1, South }, { 0, North } });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewSeatsNoViewerTest, "DynastyOfEras.Presentation.BoardView.WithoutAViewerSeatZeroSitsSouth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewSeatsNoViewerTest::RunTest(const FString& Parameters)
{
	TestSeatLayout(*this, 4, NoViewer, { { 0, South }, { 1, West }, { 2, North }, { 3, East } });
	TestSeatLayout(*this, 2, NoViewer, { { 0, South }, { 1, North } });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewLayoutIgnoresPlayOrderTest, "DynastyOfEras.Presentation.BoardView.LayoutStaysWhenPlayOrderChanges",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewLayoutIgnoresPlayOrderTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	Test.StartGame();
	ADoEBoardView* View = SpawnSettledView(Test, Test.Controllers[0], 1.f);

	TMap<const ADoEPlayerState*, FTransform> Before;
	for (const ADoETerritoryBoard* Board : View->GetTerritoryBoards())
	{
		Before.Add(Board->GetShownPlayer(), Board->GetActorTransform());
	}
	const FVector CameraBefore = View->GetCameraLocation();
	const FRotator CameraRotationBefore = View->GetCameraRotation();

	TArray<ADoEPlayerState*> Reversed = Test.GameState->GetPlayOrder();
	Algo::Reverse(Reversed);
	Test.GameState->SetPlayOrder(Reversed);
	TickView(*View, 1.f);

	for (const ADoETerritoryBoard* Board : View->GetTerritoryBoards())
	{
		const FTransform* Was = Before.Find(Board->GetShownPlayer());
		TestTrue(TEXT("Each Player's Territory stays where it was"), Was && Was->Equals(Board->GetActorTransform(), 0.01));
	}
	TestTrue(TEXT("The camera stays where it was"), View->GetCameraLocation().Equals(CameraBefore, 0.01));
	TestTrue(TEXT("The camera keeps its rotation"), View->GetCameraRotation().Equals(CameraRotationBefore, 0.01));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewCameraTest, "DynastyOfEras.Presentation.BoardView.CameraMovesToChosenTerritory",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewCameraTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	Test.StartGame();
	// I sit in Seat 2, yet my own board view, as every viewer's, puts me in the south.
	ADoEPlayerController* MyController = ControllerInSeat(Test, 2);
	ADoEPlayerState* Me = FDoEGameTestWorld::PlayerOf(MyController);
	ADoEPlayerState* Other = FDoEGameTestWorld::PlayerOf(ControllerInSeat(Test, 1));

	ADoEBoardView* View = SpawnSettledView(Test, MyController, 3.f);

	const FVector MyBoard = View->GetTerritoryBoardOf(Me)->GetActorLocation();
	const FVector OtherBoard = View->GetTerritoryBoardOf(Other)->GetActorLocation();
	const FVector Market = View->GetMarketBoard()->GetActorLocation();
	TestTrue(TEXT("The camera starts on my own Territory"), View->GetFocusedPlayer() == Me);
	TestTrue(TEXT("The camera is over my Territory"),
		HorizontalDistance(View->GetCameraLocation(), MyBoard) < HorizontalDistance(View->GetCameraLocation(), OtherBoard));
	TestTrue(TEXT("The camera looks down at the board"), View->GetCameraRotation().Pitch < -20.f);
	TestTrue(TEXT("My Territory lies south of the Market"), (MyBoard - Market).GetSafeNormal2D().Equals(South, 0.001));
	TestTrue(TEXT("The camera looks, unrotated, from my side towards the Market: north"),
		FVector::DotProduct(FRotator(0.f, View->GetCameraRotation().Yaw, 0.f).Vector(), North) > 0.999);
	TestTrue(TEXT("My Territory is nearer the camera than the Market, so it is at the bottom of the screen"),
		HorizontalDistance(View->GetCameraLocation(), MyBoard) < HorizontalDistance(View->GetCameraLocation(), Market));
	const FVector MyViewLocation = View->GetCameraLocation();
	const FRotator MyViewRotation = View->GetCameraRotation();

	View->FocusTerritory(Other);
	TestTrue(TEXT("The chosen Player is focused at once"), View->GetFocusedPlayer() == Other);
	TestTrue(TEXT("The camera does not jump"), View->GetCameraLocation().Equals(MyViewLocation, 1.0));

	TickView(*View, 1.f / 30.f);
	TestTrue(TEXT("The camera keeps its rotation while it moves"), View->GetCameraRotation().Equals(MyViewRotation, 0.01));

	TickView(*View, 3.f);
	TestTrue(TEXT("The camera slides across, unrotated, by as much as the two Territories lie apart"),
		(View->GetCameraLocation() - MyViewLocation).Equals(OtherBoard - MyBoard, 1.0));
	TestTrue(TEXT("The camera keeps its rotation over the chosen Territory"), View->GetCameraRotation().Equals(MyViewRotation, 0.01));
	TestTrue(TEXT("The Market stays at the center"), View->GetMarketBoard()->GetActorLocation().Equals(Market, 0.01));

	View->FocusTerritory(nullptr);
	TestTrue(TEXT("Focusing no Player keeps the current Territory"), View->GetFocusedPlayer() == Other);

	View->FocusTerritory(Me);
	TickView(*View, 3.f);
	TestTrue(TEXT("Back on my Territory the camera is where it started"), View->GetCameraLocation().Equals(MyViewLocation, 1.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewCameraFramesTerritoryTest, "DynastyOfEras.Presentation.BoardView.CameraFramesTheFocusedTerritory",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewCameraFramesTerritoryTest::RunTest(const FString& Parameters)
{
	using namespace DoE::Test::Camera;
	FDoEGameTestWorld Test(4);
	Test.StartGame();
	ADoEPlayerController* MyController = ControllerInSeat(Test, 2);
	ADoEPlayerState* Me = FDoEGameTestWorld::PlayerOf(MyController);
	ADoEPlayerState* Other = FDoEGameTestWorld::PlayerOf(ControllerInSeat(Test, 3));

	ADoEBoardView* View = SpawnSettledView(Test, MyController, 3.f);

	for (ADoEPlayerState* Focused : { Me, Other })
	{
		View->FocusTerritory(Focused);
		TickView(*View, 5.f);
		const ADoETerritoryBoard* Board = View->GetTerritoryBoardOf(Focused);
		// The Territory's center, on the board's surface.
		const FVector Center = Board->GetHexWorldLocation(0, 0);
		TestNearlyEqual(TEXT("The camera looks 56 degrees below the horizon"), (double)View->GetCameraRotation().Pitch, -SpecCameraPitchDegrees, 0.01);
		TestTrue(TEXT("The screen's center is the focused Territory's center"), ScreenCenterOnPlane(*View, Center.Z).Equals(Center, 1.0));
		TestNearlyEqual(TEXT("The camera stands 2306.2 from the Territory's center"), FVector::Dist(View->GetCameraLocation(), Center), SpecCameraDistance, 1.0);

		int32 HexesShown = 0;
		for (int32 Q = -3; Q <= 3; ++Q)
		{
			for (int32 R = -3; R <= 3; ++R)
			{
				if (FMath::Abs(Q + R) <= 3 && ScreenShows(*View, Board->GetHexWorldLocation(Q, R), 1920, 1080, 0.95))
				{
					++HexesShown;
				}
			}
		}
		TestEqual(TEXT("All 37 hexes of the Territory are on a 16:9 screen"), HexesShown, 37);
	}

	// The same height of the board on any screen: a wider one shows more to the sides.
	TestNearlyEqual(TEXT("The vertical field of view is 40 degrees on 16:9"), VerticalFOVDegrees(*View, 1920, 1080), SpecVerticalFOVDegrees, 0.01);
	TestNearlyEqual(TEXT("The vertical field of view is 40 degrees on 16:10"), VerticalFOVDegrees(*View, 1920, 1200), SpecVerticalFOVDegrees, 0.01);
	TestNearlyEqual(TEXT("The vertical field of view is 40 degrees on 21:9"), VerticalFOVDegrees(*View, 3440, 1440), SpecVerticalFOVDegrees, 0.01);
	TestNearlyEqual(TEXT("The vertical field of view is 40 degrees on 4:3"), VerticalFOVDegrees(*View, 1024, 768), SpecVerticalFOVDegrees, 0.01);
	return true;
}

namespace
{
	/**
	 * A four-Player game seen by the active Player (Me), whose board view has settled on their own Territory, with Me's
	 * local action composer to drive. The Golden Age, if rolled, is already taken as Gold.
	 */
	struct FMarketFocusGame
	{
		FDoEGameTestWorld Test{ 4 };
		ADoEPlayerState* Me = nullptr;
		ADoEPlayerController* MyController = nullptr;
		UDoEActionComposer* Composer = nullptr;
		ADoEBoardView* View = nullptr;

		explicit FMarketFocusGame(TFunctionRef<void(FDoEGameTestWorld&)> BeforeStart = [](FDoEGameTestWorld&) {})
		{
			BeforeStart(Test);
			Test.StartGame();
			Me = Test.Active();
			FDoEGameTestWorld::ClaimGoldenAge(Me, EDoEGoldenAgeChoice::Gold);
			MyController = Test.ControllerOf(Me);
			Composer = FDoEGameTestWorld::LocalComposerOf(MyController);
			View = SpawnSettledView(Test, MyController, 3.f);
		}

		/** The focused Territory's center, on the board's surface. */
		FVector TerritoryCenterOf(const ADoEPlayerState* Player) const { return View->GetTerritoryBoardOf(Player)->GetHexWorldLocation(0, 0); }

		/**
		 * The Market's center on its surface, found from what the Market board draws: the middle of its six Market Sectors,
		 * on the top of the plate drawn there (the Black Market's).
		 */
		FVector MarketCenter() const
		{
			const ADoEMarketBoard& Market = *View->GetMarketBoard();
			FVector Middle = FVector::ZeroVector;
			for (int32 Sector = 1; Sector <= 6; ++Sector)
			{
				Middle += Market.GetSectorWorldLocation(Sector) / 6.0;
			}
			double Top = -UE_BIG_NUMBER;
			Market.ForEachComponent<UStaticMeshComponent>(false, [&Middle, &Top](const UStaticMeshComponent* Mesh)
			{
				const FBox Box = Mesh->Bounds.GetBox();
				if (Box.Min.X <= Middle.X && Middle.X <= Box.Max.X && Box.Min.Y <= Middle.Y && Middle.Y <= Box.Max.Y)
				{
					Top = FMath::Max(Top, Box.Max.Z);
				}
			});
			return FVector(Middle.X, Middle.Y, Top);
		}

		/** Whether, after the camera has had time to settle, Point is at the screen's center. */
		bool SettlesOn(const FVector& Point) const
		{
			TickView(*View, 5.f);
			return DoE::Test::Camera::ScreenCenterOnPlane(*View, Point.Z).Equals(Point, 1.0);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewAcquireFocusesMarketTest, "DynastyOfEras.Presentation.BoardView.MarketFocus.AcquireFocusesTheMarket",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewAcquireFocusesMarketTest::RunTest(const FString& Parameters)
{
	FMarketFocusGame Game;
	const FRotator Rotation = Game.View->GetCameraRotation();
	Game.Composer->ChooseDie(1);
	TestTrue(TEXT("Choosing a die alone keeps my Territory in view"), Game.SettlesOn(Game.TerritoryCenterOf(Game.Me)));
	TestTrue(TEXT("Acquire is chosen"), Game.Composer->ChooseAction(EDoEComposedAction::Acquire));
	TestTrue(TEXT("The Market's center comes to the screen's center"), Game.SettlesOn(Game.MarketCenter()));
	TestTrue(TEXT("The camera keeps its rotation over the Market"), Game.View->GetCameraRotation().Equals(Rotation, 0.01));
	TestNearlyEqual(TEXT("and its distance"), FVector::Dist(Game.View->GetCameraLocation(), Game.MarketCenter()), SpecCameraDistance, 1.0);
	TestTrue(TEXT("Focusing the Market leaves the focused Player as it was"), Game.View->GetFocusedPlayer() == Game.Me);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewMarketFocusOnMarketSurfaceTest, "DynastyOfEras.Presentation.BoardView.MarketFocus.LooksAtTheMarketsOwnSurface",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewMarketFocusOnMarketSurfaceTest::RunTest(const FString& Parameters)
{
	// The Market stands higher than the Territories, as a raised board would.
	FMarketFocusGame Game;
	Game.View->GetMarketBoard()->AddActorWorldOffset(FVector(0.0, 0.0, 200.0));
	Game.Composer->ChooseDie(1);
	TestTrue(TEXT("Acquire is chosen"), Game.Composer->ChooseAction(EDoEComposedAction::Acquire));
	TestTrue(TEXT("The center of the Market's own surface comes to the screen's center"), Game.SettlesOn(Game.MarketCenter()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewShipSectorFocusesMarketTest, "DynastyOfEras.Presentation.BoardView.MarketFocus.ShipFocusesTheMarketForItsStorehouseSector",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewShipSectorFocusesMarketTest::RunTest(const FString& Parameters)
{
	// A Ship, allowed on River only, and a River hex next to the Capital to Build it on.
	const FIntPoint RiverHex(1, 0);
	FName ShipId;
	FMarketFocusGame Game([&RiverHex, &ShipId](FDoEGameTestWorld& Test)
	{
		UDoETileDefinition* Ship = Test.AddTile(TEXT("Ship"), EDoETileCategory::Ship);
		Ship->AllowedTerrain = { EDoETerrain::River };
		ShipId = Ship->GetTileId();
		for (FDoEMapHex& Hex : Test.GameMode->TerritoryMap->Hexes)
		{
			if (Hex.Q == RiverHex.X && Hex.R == RiverHex.Y)
			{
				Hex.Terrain = EDoETerrain::River;
			}
		}
	});
	Game.Me->GetMutableHoldingArea().Add(ShipId, Game.Me->GetRuleModifiers().HoldingAreaSlots);
	Game.Me->PublishPlayerMirrors();
	const FRotator Rotation = Game.View->GetCameraRotation();

	Game.Composer->ChooseDie(1);
	Game.Composer->ChooseAction(EDoEComposedAction::Build);
	TestTrue(TEXT("The Ship is chosen to Build"), Game.Composer->ChooseHoldingAreaSlot(1));
	TestTrue(TEXT("While its hex is still to choose, my Territory stays in view"), Game.SettlesOn(Game.TerritoryCenterOf(Game.Me)));

	TestTrue(TEXT("The River hex is chosen"), Game.Composer->ChooseHex(RiverHex.X, RiverHex.Y));
	TestTrue(TEXT("With the Storehouse Sector next, the Market's center comes to the screen's center"), Game.SettlesOn(Game.MarketCenter()));
	TestTrue(TEXT("The camera keeps its rotation"), Game.View->GetCameraRotation().Equals(Rotation, 0.01));

	TestTrue(TEXT("A Storehouse Sector is chosen"), Game.Composer->ChooseStorehouseSector(Game.Test.GameState->GetProgress().StorehousePlacedSector));
	TestTrue(TEXT("The Market stays in view until the Build is confirmed"), Game.SettlesOn(Game.MarketCenter()));

	Game.Composer->Back();
	Game.Composer->Back();
	TestFalse(TEXT("Stepping back past the hex"), Game.Composer->HasChosenHex());
	TestTrue(TEXT("puts my Territory back in view"), Game.SettlesOn(Game.TerritoryCenterOf(Game.Me)));
	TestTrue(TEXT("unrotated"), Game.View->GetCameraRotation().Equals(Rotation, 0.01));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewMarketFocusReturnsTest, "DynastyOfEras.Presentation.BoardView.MarketFocus.ReturnsToTheTerritoryAfterTheStep",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewMarketFocusReturnsTest::RunTest(const FString& Parameters)
{
	FMarketFocusGame Game;
	const FRotator Rotation = Game.View->GetCameraRotation();

	// Cancel.
	Game.Composer->ChooseDie(1);
	Game.Composer->ChooseAction(EDoEComposedAction::Acquire);
	TestTrue(TEXT("Acquire puts the Market in view"), Game.SettlesOn(Game.MarketCenter()));
	Game.Composer->Cancel();
	TestTrue(TEXT("Cancelling returns to my Territory"), Game.SettlesOn(Game.TerritoryCenterOf(Game.Me)));

	// Switching to another action.
	Game.Composer->ChooseDie(1);
	Game.Composer->ChooseAction(EDoEComposedAction::Acquire);
	TestTrue(TEXT("Acquire puts the Market in view again"), Game.SettlesOn(Game.MarketCenter()));
	TestTrue(TEXT("Grow is chosen instead"), Game.Composer->ChooseAction(EDoEComposedAction::Grow));
	TestTrue(TEXT("Switching to another action returns to my Territory"), Game.SettlesOn(Game.TerritoryCenterOf(Game.Me)));

	// Confirming: the request goes through, which ends the step.
	Game.Composer->ChooseAction(EDoEComposedAction::Acquire);
	const int32 Sector = Game.Composer->GetActionValue();
	const TArray<FName> Tiles = Game.Test.GameState->GetMarketSector(Sector);
	if (TestTrue(TEXT("The die's Market Sector has a tile"), !Tiles.IsEmpty()))
	{
		TestTrue(TEXT("Its tile is chosen"), Game.Composer->ChooseMarketTile(Sector, Tiles[0]));
		TestTrue(TEXT("The Market stays in view while the tile is chosen"), Game.SettlesOn(Game.MarketCenter()));
		TestTrue(TEXT("The Acquire is confirmed"), Game.Composer->Confirm());
		TestEqual(TEXT("It went through"), Game.Composer->GetChosenAction(), EDoEComposedAction::None);
		TestTrue(TEXT("Confirming returns to my Territory"), Game.SettlesOn(Game.TerritoryCenterOf(Game.Me)));
	}
	TestTrue(TEXT("The camera never rotated"), Game.View->GetCameraRotation().Equals(Rotation, 0.01));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewMarketFocusKeepsChosenTerritoryTest, "DynastyOfEras.Presentation.BoardView.MarketFocus.ReturnsToATerritoryChosenByHand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewMarketFocusKeepsChosenTerritoryTest::RunTest(const FString& Parameters)
{
	FMarketFocusGame Game;
	ADoEPlayerState* Other = Cast<ADoEPlayerState>(FirstOtherThan(Game.Test.GameState->PlayerArray, Game.Me));
	Game.View->FocusTerritory(Other);
	TestTrue(TEXT("Another Player's Territory is in view"), Game.SettlesOn(Game.TerritoryCenterOf(Other)));

	Game.Composer->ChooseDie(1);
	Game.Composer->ChooseAction(EDoEComposedAction::Acquire);
	TestTrue(TEXT("Acquire puts the Market in view"), Game.SettlesOn(Game.MarketCenter()));
	TestTrue(TEXT("The other Player stays focused"), Game.View->GetFocusedPlayer() == Other);
	Game.Composer->Cancel();
	TestTrue(TEXT("Afterwards the camera returns to the Territory I chose, not mine"), Game.SettlesOn(Game.TerritoryCenterOf(Other)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewMarketFocusIgnoresOthersTest, "DynastyOfEras.Presentation.BoardView.MarketFocus.IgnoresAnotherControllersComposer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewMarketFocusIgnoresOthersTest::RunTest(const FString& Parameters)
{
	// The active Player Acquires on their own machine; this view belongs to someone else, watching.
	FMarketFocusGame Game;
	ADoEPlayerController* Watcher = FirstOtherThan(Game.Test.Controllers, Game.MyController);
	FDoEGameTestWorld::LocalComposerOf(Watcher);
	ADoEBoardView* WatcherView = SpawnSettledView(Game.Test, Watcher, 3.f);
	const FVector Before = WatcherView->GetCameraLocation();
	const FRotator RotationBefore = WatcherView->GetCameraRotation();

	Game.Composer->ChooseDie(1);
	TestTrue(TEXT("The active Player chooses Acquire"), Game.Composer->ChooseAction(EDoEComposedAction::Acquire));
	TickView(*WatcherView, 5.f);
	TestTrue(TEXT("The watcher's camera stays where it was"), WatcherView->GetCameraLocation().Equals(Before, 0.01));
	TestTrue(TEXT("and keeps its rotation"), WatcherView->GetCameraRotation().Equals(RotationBefore, 0.01));
	TestTrue(TEXT("while the active Player's own camera goes to the Market"), Game.SettlesOn(Game.MarketCenter()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewLeaderStandsOnLeaderHexTest, "DynastyOfEras.Presentation.BoardView.LeaderStandsOnTheLeaderHex",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewLeaderStandsOnLeaderHexTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	Test.StartGame();
	ADoEBoardView* View = SpawnSettledView(Test, Test.Controllers[0], 1.f);

	for (ADoETerritoryBoard* Board : View->GetTerritoryBoards())
	{
		const ADoELeaderView* Leader = Board->GetLeaderView();
		if (!TestNotNull(TEXT("Each Territory has a Leader"), Leader))
		{
			return false;
		}
		TestTrue(TEXT("The Leader is the Territory's own Player's"), Leader->GetShownPlayer() == Board->GetShownPlayer());
		TestTrue(TEXT("The Leader shows the game's Leader look"), Leader->GetLeaderDefinition() == Test.GameMode->LeaderDefinition);
		TestTrue(TEXT("The Leader starts on the Capital"), Leader->GetLeaderHex() == FIntPoint(0, 0));
		TestTrue(TEXT("The Leader stands over the Capital"),
			HorizontalDistance(Leader->GetActorLocation(), Board->GetHexWorldLocation(0, 0)) < 1.0);
		TestTrue(TEXT("The Leader stands on top of the Capital tile"), Leader->GetActorLocation().Z > Board->GetHexWorldLocation(0, 0).Z);
	}

	// Build a Farm east of the Capital: the Leader moves onto it.
	ADoEPlayerState* Builder = FDoEGameTestWorld::PlayerOf(Test.Controllers[1]);
	Builder->GetMutableTerritory()->PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
	Builder->GetMutableTerritory()->MoveLeader(FHex(1, 0));
	Builder->PublishPlayerMirrors();
	TickView(*View, 1.f);

	const ADoETerritoryBoard* BuilderBoard = View->GetTerritoryBoardOf(Builder);
	const ADoELeaderView* Leader = BuilderBoard->GetLeaderView();
	TestTrue(TEXT("The Leader stands on the new Leader hex"), Leader->GetLeaderHex() == FIntPoint(1, 0));
	TestTrue(TEXT("The Leader stands over the Farm"),
		HorizontalDistance(Leader->GetActorLocation(), BuilderBoard->GetHexWorldLocation(1, 0)) < 1.0);
	const ADoELeaderView* OtherLeader = View->GetTerritoryBoardOf(FDoEGameTestWorld::PlayerOf(Test.Controllers[2]))->GetLeaderView();
	TestTrue(TEXT("Another Player's Leader stays on their Capital"), OtherLeader->GetLeaderHex() == FIntPoint(0, 0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELeaderViewWithoutLookTest, "DynastyOfEras.Presentation.BoardView.LeaderWithoutLook",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELeaderViewWithoutLookTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->LeaderDefinition = nullptr;
	Test.StartGame();
	ADoETerritoryBoard* Board = Test.World->SpawnActor<ADoETerritoryBoard>();
	Board->ShowTerritoryOf(Test.Active());

	const ADoELeaderView* Leader = Board->GetLeaderView();
	if (TestNotNull(TEXT("A Leader is shown even with no Leader look set"), Leader))
	{
		TestTrue(TEXT("It still stands on the Capital"), Leader->GetLeaderHex() == FIntPoint(0, 0));

		// As on a client that gets the play order before the Leader look.
		UDoELeaderDefinition* Look = NewObject<UDoELeaderDefinition>(Test.GameMode);
		Test.GameState->SetLeaderDefinition(Look);
		TestTrue(TEXT("A Leader look that arrives later is put on the Leader already shown"), Leader->GetLeaderDefinition() == Look);
	}
	Board->ShowTerritoryOf(nullptr);
	TestTrue(TEXT("A cleared board shows no Player's Leader"), Board->GetLeaderView() == nullptr || Board->GetLeaderView()->IsHidden());
	return true;
}

namespace
{
	/** Moves Player's Leader to (Q, R), Building a Farm there as a Build would, and publishes it. */
	void BuildAndMoveLeader(ADoEPlayerState& Player, int32 Q, int32 R)
	{
		Player.GetMutableTerritory()->PlaceTile(FHex(Q, R), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
		Player.GetMutableTerritory()->MoveLeader(FHex(Q, R));
		Player.PublishPlayerMirrors();
	}

	/** How far the Leader is, across the board, from the center of hex (Q, R). */
	double LeaderDistanceTo(const ADoETerritoryBoard& Board, int32 Q, int32 R)
	{
		return HorizontalDistance(Board.GetLeaderView()->GetActorLocation(), Board.GetHexWorldLocation(Q, R));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewLeaderWalksTest, "DynastyOfEras.Presentation.BoardView.LeaderWalksAlongTheHexes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewLeaderWalksTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	Test.StartGame();
	ADoEBoardView* View = SpawnSettledView(Test, Test.Controllers[0], 1.f);

	ADoEPlayerState* Builder = FDoEGameTestWorld::PlayerOf(Test.Controllers[1]);
	const ADoETerritoryBoard* Board = View->GetTerritoryBoardOf(Builder);
	const ADoELeaderView* Leader = Board->GetLeaderView();
	TestTrue(TEXT("A Leader standing still faces its owner"), FacesOwner(*View, *Board));

	// Three hexes away, off the straight line's hexes' centers: the line of hexes runs (1, 0), (2, -1), (3, -1).
	BuildAndMoveLeader(*Builder, 3, -1);
	TestTrue(TEXT("Right after the Build the Leader is still on the Capital"), LeaderDistanceTo(*Board, 0, 0) < 1.0);
	TestTrue(TEXT("The Leader already reports its new Leader hex"), Leader->GetLeaderHex() == FIntPoint(3, -1));

	double ClosestToFirst = TNumericLimits<double>::Max();
	double ClosestToSecond = TNumericLimits<double>::Max();
	for (int32 Frame = 0; Frame < 15; ++Frame)
	{
		TickView(*View, 1.f / 30.f);
		ClosestToFirst = FMath::Min(ClosestToFirst, LeaderDistanceTo(*Board, 1, 0));
		ClosestToSecond = FMath::Min(ClosestToSecond, LeaderDistanceTo(*Board, 2, -1));
		if (Frame == 7)
		{
			const FVector Heading = (Board->GetHexWorldLocation(1, 0) - Board->GetHexWorldLocation(0, 0)).GetSafeNormal2D();
			TestTrue(TEXT("A walking Leader faces where it walks"), FVector::DotProduct(Leader->GetActorForwardVector(), Heading) > 0.9);
		}
	}
	TestTrue(TEXT("Half a second in, the Leader has reached the first hex on the way"), ClosestToFirst < 1.0);
	TestTrue(TEXT("It has not reached the destination yet"), LeaderDistanceTo(*Board, 3, -1) > Board->HexSize);

	for (int32 Frame = 0; Frame < 45; ++Frame)
	{
		TickView(*View, 1.f / 30.f);
		ClosestToSecond = FMath::Min(ClosestToSecond, LeaderDistanceTo(*Board, 2, -1));
	}
	TestTrue(TEXT("The Leader walked through the center of the second hex on the way"), ClosestToSecond < 1.0);
	TestTrue(TEXT("About half a second a hex: after two seconds the Leader stands on the new hex"), LeaderDistanceTo(*Board, 3, -1) < 1.0);
	TestTrue(TEXT("It stands on top of the Farm"), Leader->GetActorLocation().Z > Board->GetHexWorldLocation(3, -1).Z);

	TickView(*View, 2.f);
	TestTrue(TEXT("Having stopped, the Leader turns back to face its owner"), FacesOwner(*View, *Board));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewLeaderReroutesTest, "DynastyOfEras.Presentation.BoardView.LeaderReroutesMidWalk",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewLeaderReroutesTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	Test.StartGame();
	ADoEBoardView* View = SpawnSettledView(Test, Test.Controllers[0], 1.f);

	ADoEPlayerState* Builder = FDoEGameTestWorld::PlayerOf(Test.Controllers[1]);
	const ADoETerritoryBoard* Board = View->GetTerritoryBoardOf(Builder);
	BuildAndMoveLeader(*Builder, 3, 0);
	TickView(*View, 0.6f);

	// A Free Action Builds again while the Leader is on its way.
	BuildAndMoveLeader(*Builder, -2, 2);
	double ClosestToOld = TNumericLimits<double>::Max();
	for (int32 Frame = 0; Frame < 120; ++Frame)
	{
		TickView(*View, 1.f / 30.f);
		ClosestToOld = FMath::Min(ClosestToOld, LeaderDistanceTo(*Board, 3, 0));
	}
	TestTrue(TEXT("The Leader ends on the latest Leader hex"), LeaderDistanceTo(*Board, -2, 2) < 1.0);
	TestTrue(TEXT("It turned back from where it was, not from the old destination"), ClosestToOld > Board->HexSize);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewLeaderSnapsTest, "DynastyOfEras.Presentation.BoardView.LeaderStandsWithoutWalkingWhenShownAnew",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewLeaderSnapsTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	Test.StartGame();
	ADoEPlayerState* Mover = FDoEGameTestWorld::PlayerOf(Test.Controllers[1]);
	ADoEPlayerState* Stayer = FDoEGameTestWorld::PlayerOf(Test.Controllers[2]);
	BuildAndMoveLeader(*Mover, 2, 0);

	// As on a client that joins, or rejoins, after the Build.
	FActorSpawnParameters Spawn;
	Spawn.Owner = Test.Controllers[0];
	ADoEBoardView* View = Test.World->SpawnActor<ADoEBoardView>(Spawn);
	ADoETerritoryBoard* Board = View->GetTerritoryBoardOf(Mover);
	TestTrue(TEXT("A board made after the Build stands the Leader on its Leader hex at once"), LeaderDistanceTo(*Board, 2, 0) < 1.0);
	TestTrue(TEXT("It faces its owner from the start"), FacesOwner(*View, *Board));
	TestFalse(TEXT("It has nowhere to walk"), Board->GetLeaderView()->IsActorTickEnabled() && Board->GetLeaderView()->IsWalking());

	ADoETerritoryBoard* OtherBoard = View->GetTerritoryBoardOf(Stayer);
	OtherBoard->ShowTerritoryOf(Mover);
	TestTrue(TEXT("A board switched to another Player stands that Player's Leader on their hex at once"), LeaderDistanceTo(*OtherBoard, 2, 0) < 1.0);
	OtherBoard->ShowTerritoryOf(Stayer);
	TestTrue(TEXT("And back again, at once"), LeaderDistanceTo(*OtherBoard, 0, 0) < 1.0);
	TestFalse(TEXT("Switching Players starts no walk"), OtherBoard->GetLeaderView()->IsWalking());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewLeaderSnapsOnLateTerritoryTest, "DynastyOfEras.Presentation.BoardView.LeaderStandsWithoutWalkingWhenTerritoryArrivesLate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewLeaderSnapsOnLateTerritoryTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	// As on a client that joins after a Build, whose board shows a Player before their Territory arrives.
	ADoEPlayerState* Player = FDoEGameTestWorld::PlayerOf(Test.AddController());
	ADoETerritoryBoard* Board = Test.World->SpawnActor<ADoETerritoryBoard>();
	Board->ShowTerritoryOf(Player);
	if (!TestNotNull(TEXT("The Player's Leader is shown"), Board->GetLeaderView()))
	{
		return false;
	}

	// The Territory arrives in one go, its Leader already off the Capital: the board hears of it once, as from OnRep.
	const FDoEOnPlayerHoldingsChanged Listeners = Player->OnTerritoryChanged;
	Player->OnTerritoryChanged.Clear();
	Player->InitTerritory(Test.GameMode->TerritoryMap->ToTerritoryMap().GetValue());
	BuildAndMoveLeader(*Player, 2, 0);
	Player->OnTerritoryChanged = Listeners;
	Player->OnTerritoryChanged.Broadcast(Player);

	TestTrue(TEXT("The Leader reports its Leader hex"), Board->GetLeaderView()->GetLeaderHex() == FIntPoint(2, 0));
	TestTrue(TEXT("It stands on its Leader hex at once"), LeaderDistanceTo(*Board, 2, 0) < 1.0);
	TestFalse(TEXT("It does not walk there from the Capital"), Board->GetLeaderView()->IsWalking());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewLeaderWearsPlayerColorTest, "DynastyOfEras.Presentation.BoardView.LeaderWearsPlayerColor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewLeaderWearsPlayerColorTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	// A material parameter to tint, on a Leader look with no mesh (as in a clone without the third-party assets).
	Test.GameMode->LeaderDefinition->TintParameter = TEXT("PlayerColor");
	Test.StartGame();
	ADoEBoardView* View = SpawnSettledView(Test, Test.Controllers[0], 1.f);

	// The test palette: red, green, blue, yellow (FDoEGameTestWorld), by Seat.
	const FLinearColor Palette[] = { FLinearColor::Red, FLinearColor::Green, FLinearColor::Blue, FLinearColor::Yellow };
	const TArray<ADoEPlayerState*>& PlayOrder = Test.GameState->GetPlayOrder();
	for (int32 Seat = 0; Seat < PlayOrder.Num(); ++Seat)
	{
		const ADoETerritoryBoard* Board = View->GetTerritoryBoardOf(PlayOrder[Seat]);
		const ADoELeaderView* Leader = Board ? Board->GetLeaderView() : nullptr;
		if (TestNotNull(FString::Printf(TEXT("The Player in Seat %d has a Leader"), Seat), Leader))
		{
			TestEqual(FString::Printf(TEXT("The Leader of Seat %d wears that Seat's Player Color"), Seat), Leader->GetPlayerColor(), Palette[Seat]);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELeaderViewLatePlayerColorTest, "DynastyOfEras.Presentation.BoardView.LeaderTakesPlayerColorThatArrivesLater",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELeaderViewLatePlayerColorTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->LeaderDefinition->TintParameter = TEXT("PlayerColor");
	Test.StartGame();
	// As on a client whose board shows a Player before their Seat arrives: a Player who has no Seat yet.
	ADoEPlayerState* Player = FDoEGameTestWorld::PlayerOf(Test.AddController());
	ADoETerritoryBoard* Board = Test.World->SpawnActor<ADoETerritoryBoard>();
	Board->ShowTerritoryOf(Player);
	const ADoELeaderView* Leader = Board->GetLeaderView();
	if (!TestNotNull(TEXT("The Player's Leader is shown"), Leader))
	{
		return false;
	}
	TestEqual(TEXT("With no Seat yet the Leader wears white"), Leader->GetPlayerColor(), FLinearColor::White);

	Player->AssignSeat(3, FLinearColor::Yellow);
	TestEqual(TEXT("The Player Color that arrives later is put on the Leader already shown"), Leader->GetPlayerColor(), FLinearColor::Yellow);
	return true;
}
#endif
