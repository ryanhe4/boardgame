#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Presentation/DoEMarketBoard.h"

using DoE::Test::FDoEGameTestWorld;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEMarketBoardHighlightTest, "DynastyOfEras.Presentation.MarketBoard.HighlightsTheGivenSectors",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEMarketBoardHighlightTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEMarketBoard* Board = Test.World->SpawnActor<ADoEMarketBoard>();
	Board->ShowMarketOf(Test.GameState);

	for (int32 Sector = 1; Sector <= 6; ++Sector)
	{
		TestFalse(FString::Printf(TEXT("Sector %d starts unhighlighted"), Sector), Board->IsSectorHighlighted(Sector));
	}
	Board->SetHighlightedSectors({ 3 });
	TestTrue(TEXT("The given Sector is highlighted"), Board->IsSectorHighlighted(3));
	TestFalse(TEXT("Another is not"), Board->IsSectorHighlighted(4));
	TestEqual(TEXT("The board reports what it highlights"), Board->GetHighlightedSectors(), TArray<int32>{ 3 });

	Board->SetHighlightedSectors({ 2, 3, 4 });
	TestTrue(TEXT("Several Sectors can be highlighted"), Board->IsSectorHighlighted(2) && Board->IsSectorHighlighted(4));
	Board->SetHighlightedSectors({});
	TestFalse(TEXT("An empty list clears the highlight"), Board->IsSectorHighlighted(3));
	TestFalse(TEXT("There is no Sector 7 to highlight"), Board->IsSectorHighlighted(7));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEMarketBoardTilePickTest, "DynastyOfEras.Presentation.MarketBoard.ReportsAPickedTile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEMarketBoardTilePickTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEMarketBoard* Board = Test.World->SpawnActor<ADoEMarketBoard>();
	Board->ShowMarketOf(Test.GameState);
	int32 PickedSector = 0;
	FName PickedTile;
	Board->OnMarketTilePicked.AddLambda([&PickedSector, &PickedTile](int32 Sector, FName TileId)
	{
		PickedSector = Sector;
		PickedTile = TileId;
	});

	Board->PickSectorTile(5, 1);
	TestEqual(TEXT("The picked tile's Sector is reported"), PickedSector, 5);
	TestEqual(TEXT("And its tile id"), PickedTile, FName(TEXT("Farm")));

	PickedSector = 0;
	Board->PickSectorTile(5, 3);
	TestEqual(TEXT("A tile the Sector does not show is not reported"), PickedSector, 0);
	return true;
}

#endif
