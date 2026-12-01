#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Data/DoELeaderDefinition.h"
#include "Presentation/DoEBoardView.h"
#include "Presentation/DoELeaderView.h"
#include "Presentation/DoEMarketBoard.h"
#include "Presentation/DoETerritoryBoard.h"

using namespace DoE::Rules;
using DoE::Test::FDoEGameTestWorld;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETerritoryBoardShowsTerritoryTest, "DynastyOfEras.Presentation.TerritoryBoard.ShowsTerrainAndTiles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETerritoryBoardShowsTerritoryTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Player = Test.Active();

	ADoETerritoryBoard* Board = Test.World->SpawnActor<ADoETerritoryBoard>();
	Board->ShowTerritoryOf(Player);

	TestEqual(TEXT("Every hex of the Territory is drawn"), Board->GetNumHexesShown(), 37);
	TestEqual(TEXT("Only the Capital is drawn as a tile"), Board->GetNumTilesShown(), 1);
	TestTrue(TEXT("The Capital stands at the center"), Board->IsTileShownAt(0, 0));
	TestTrue(TEXT("The Capital shows no Tile Value"), Board->GetTileValueTextAt(0, 0).IsEmpty());

	Player->GetMutableTerritory()->PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
	Player->PublishTerritoryAndHoldingArea();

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETerritoryBoardShowsUpgradeMarksTest, "DynastyOfEras.Presentation.TerritoryBoard.HighlightsUpgradeMarks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETerritoryBoardShowsUpgradeMarksTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Player = Test.Active();

	ADoETerritoryBoard* Board = Test.World->SpawnActor<ADoETerritoryBoard>();
	Board->ShowTerritoryOf(Player);
	TestEqual(TEXT("A new Territory shows no Upgrade marks"), Board->GetNumUpgradeMarksShown(), 0);

	Player->GetMutableTerritory()->MarkUpgrade(FHex(1, 0));
	Player->GetMutableTerritory()->MarkUpgrade(FHex(0, 1));
	Player->PublishTerritoryAndHoldingArea();
	TestEqual(TEXT("Both marks are highlighted as soon as the Territory changes"), Board->GetNumUpgradeMarksShown(), 2);
	TestTrue(TEXT("The marked hex is highlighted"), Board->IsUpgradeMarkShownAt(1, 0));
	TestFalse(TEXT("An unmarked hex is not"), Board->IsUpgradeMarkShownAt(-1, 0));

	Player->GetMutableTerritory()->PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
	Player->PublishTerritoryAndHoldingArea();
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
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Active = Test.Active();
	ADoEPlayerState* Waiting = Test.Waiting();

	ADoETerritoryBoard* Board = Test.World->SpawnActor<ADoETerritoryBoard>();
	Board->ShowTerritoryOf(Active);
	Board->ShowTerritoryOf(Waiting);
	TestTrue(TEXT("The board reports the Player it shows"), Board->GetShownPlayer() == Waiting);

	Active->GetMutableTerritory()->PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
	Active->PublishTerritoryAndHoldingArea();
	TestFalse(TEXT("Another Player's Build is not drawn"), Board->IsTileShownAt(1, 0));

	Waiting->GetMutableTerritory()->PlaceTile(FHex(-1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 5));
	Waiting->PublishTerritoryAndHoldingArea();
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

	Test.GameMode->StartDynastyGame();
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

namespace
{
	/** Ticks the view as a running game would, for Seconds in 30 fps frames. */
	void TickView(ADoEBoardView& View, float Seconds)
	{
		for (float Elapsed = 0.f; Elapsed < Seconds; Elapsed += 1.f / 30.f)
		{
			View.Tick(1.f / 30.f);
		}
	}

	double HorizontalDistance(const FVector& A, const FVector& B)
	{
		return FVector::Dist2D(A, B);
	}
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

	Test.GameMode->StartDynastyGame();
	const TArray<ADoEPlayerState*>& PlayOrder = Test.GameState->GetPlayOrder();
	const TArray<ADoETerritoryBoard*> Boards = View->GetTerritoryBoards();
	if (!TestEqual(TEXT("One Territory is drawn per Player"), Boards.Num(), 4))
	{
		return false;
	}
	for (int32 Index = 0; Index < 4; ++Index)
	{
		TestTrue(FString::Printf(TEXT("Territory %d is the Player %d in play order"), Index + 1, Index + 1), Boards[Index]->GetShownPlayer() == PlayOrder[Index]);
		TestTrue(TEXT("Each Player's Territory can be found"), View->GetTerritoryBoardOf(PlayOrder[Index]) == Boards[Index]);
		TestEqual(TEXT("Each Territory shows its 37 hexes"), Boards[Index]->GetNumHexesShown(), 37);
	}
	// A radius-3 Territory spans 7 hexes; the outer hexes of two neighbors must not touch.
	const double TerritoryWidth = 7.0 * FMath::Sqrt(3.0) * Boards[0]->HexSize;
	for (int32 A = 0; A < 4; ++A)
	{
		for (int32 B = A + 1; B < 4; ++B)
		{
			TestTrue(TEXT("Territories do not overlap"),
				HorizontalDistance(Boards[A]->GetActorLocation(), Boards[B]->GetActorLocation()) > TerritoryWidth);
		}
	}
	TestEqual(TEXT("The Market board shows the dealt Market"), View->GetMarketBoard()->GetSectorTilesShown(1).Num(),
		Test.GameState->GetMarketSector(1).Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewCameraTest, "DynastyOfEras.Presentation.BoardView.CameraMovesToChosenTerritory",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewCameraTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Me = FDoEGameTestWorld::PlayerOf(Test.Controllers[0]);
	ADoEPlayerState* Other = FDoEGameTestWorld::PlayerOf(Test.Controllers[2]);

	FActorSpawnParameters Spawn;
	Spawn.Owner = Test.Controllers[0];
	ADoEBoardView* View = Test.World->SpawnActor<ADoEBoardView>(Spawn);
	TickView(*View, 3.f);

	const FVector MyBoard = View->GetTerritoryBoardOf(Me)->GetActorLocation();
	const FVector OtherBoard = View->GetTerritoryBoardOf(Other)->GetActorLocation();
	TestTrue(TEXT("The camera starts on my own Territory"), View->GetFocusedPlayer() == Me);
	TestTrue(TEXT("The camera is over my Territory"),
		HorizontalDistance(View->GetCameraLocation(), MyBoard) < HorizontalDistance(View->GetCameraLocation(), OtherBoard));
	const FVector MyViewLocation = View->GetCameraLocation();
	TestTrue(TEXT("The camera looks down at the board"), View->GetCameraRotation().Pitch < -20.f);

	View->FocusTerritory(Other);
	TestTrue(TEXT("The chosen Player is focused at once"), View->GetFocusedPlayer() == Other);
	TestTrue(TEXT("The camera does not jump: it is still near my Territory"),
		HorizontalDistance(View->GetCameraLocation(), MyBoard) < HorizontalDistance(View->GetCameraLocation(), OtherBoard));

	TickView(*View, 3.f);
	TestNearlyEqual(TEXT("The camera ends over the chosen Territory as it was over mine"),
		HorizontalDistance(View->GetCameraLocation(), OtherBoard), HorizontalDistance(MyViewLocation, MyBoard), 1.0);
	TestTrue(TEXT("The camera has left my Territory"),
		HorizontalDistance(View->GetCameraLocation(), OtherBoard) < HorizontalDistance(View->GetCameraLocation(), MyBoard));
	TestNearlyEqual(TEXT("The Market stays in view: it follows the chosen Territory across"),
		View->GetMarketBoard()->GetActorLocation().Y, OtherBoard.Y, 1.0);

	View->FocusTerritory(nullptr);
	TestTrue(TEXT("Focusing no Player keeps the current Territory"), View->GetFocusedPlayer() == Other);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewLeaderStandsOnLeaderHexTest, "DynastyOfEras.Presentation.BoardView.LeaderStandsOnTheLeaderHex",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewLeaderStandsOnLeaderHexTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	Test.GameMode->StartDynastyGame();
	FActorSpawnParameters Spawn;
	Spawn.Owner = Test.Controllers[0];
	ADoEBoardView* View = Test.World->SpawnActor<ADoEBoardView>(Spawn);
	TickView(*View, 1.f);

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
	Builder->PublishTerritoryAndHoldingArea();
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
	Test.GameMode->StartDynastyGame();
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewLeaderWearsPlayerColorTest, "DynastyOfEras.Presentation.BoardView.LeaderWearsPlayerColor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewLeaderWearsPlayerColorTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	// A material parameter to tint, on a Leader look with no mesh (as in a clone without the third-party assets).
	Test.GameMode->LeaderDefinition->TintParameter = TEXT("PlayerColor");
	Test.GameMode->StartDynastyGame();
	FActorSpawnParameters Spawn;
	Spawn.Owner = Test.Controllers[0];
	ADoEBoardView* View = Test.World->SpawnActor<ADoEBoardView>(Spawn);
	TickView(*View, 1.f);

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
	Test.GameMode->StartDynastyGame();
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
