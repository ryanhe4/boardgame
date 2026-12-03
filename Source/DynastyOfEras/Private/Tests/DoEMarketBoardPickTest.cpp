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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEMarketBoardChosenTileTest, "DynastyOfEras.Presentation.MarketBoard.MarksTheChosenTileForItsOutline",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEMarketBoardChosenTileTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEMarketBoard* Board = Test.World->SpawnActor<ADoEMarketBoard>();
	Board->ShowMarketOf(Test.GameState);
	const int32 FarmIndex = Board->GetSectorTilesShown(5).IndexOfByKey(FName(TEXT("Farm")));
	if (!TestTrue(TEXT("Sector 5 shows a Farm"), FarmIndex != INDEX_NONE))
	{
		return false;
	}
	/** The Sector tile meshes drawn into the Custom Stencil for the outline, as "Sector:Index". */
	const auto Marked = [Board]()
	{
		TArray<FString> Result;
		TInlineComponentArray<UStaticMeshComponent*> Meshes(Board);
		TMap<int32, int32> SeenInSector;
		for (const UStaticMeshComponent* Mesh : Meshes)
		{
			int32 Sector = 0;
			FName TileId;
			if (Board->FindTileOfComponent(Mesh, Sector, TileId))
			{
				const int32 Index = SeenInSector.FindOrAdd(Sector)++;
				if (Mesh->bRenderCustomDepth && Mesh->CustomDepthStencilValue == ADoEMarketBoard::ChosenTileStencil)
				{
					Result.Add(FString::Printf(TEXT("%d:%d"), Sector, Index));
				}
			}
		}
		return Result;
	};
	TestEqual(TEXT("No tile is outlined at first"), Board->GetChosenTileIndex(5), INDEX_NONE);
	TestEqual(TEXT("and none is in the stencil"), Marked().Num(), 0);

	Board->SetChosenTile(5, TEXT("Farm"));
	TestEqual(TEXT("The chosen tile is outlined"), Board->GetChosenTileIndex(5), FarmIndex);
	TestEqual(TEXT("It alone is drawn into the stencil the outline reads"), Marked(), TArray<FString>{ FString::Printf(TEXT("5:%d"), FarmIndex) });

	Board->SetChosenTile(5, TEXT("NoSuchTile"));
	TestEqual(TEXT("A tile the Sector does not show is not outlined"), Board->GetChosenTileIndex(5), INDEX_NONE);
	TestEqual(TEXT("and the one before leaves the stencil"), Marked().Num(), 0);

	Board->SetChosenTile(5, TEXT("Farm"));
	Board->SetChosenTile(0, NAME_None);
	TestEqual(TEXT("No Sector clears the choice"), Board->GetChosenTileIndex(5), INDEX_NONE);
	TestEqual(TEXT("and the stencil"), Marked().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEMarketBoardTileOfComponentTest, "DynastyOfEras.Presentation.MarketBoard.FindsTheTileOfAClickedComponent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEMarketBoardTileOfComponentTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEMarketBoard* Board = Test.World->SpawnActor<ADoEMarketBoard>();
	Board->ShowMarketOf(Test.GameState);

	int32 TilesShown = 0;
	for (int32 Sector = 1; Sector <= 6; ++Sector)
	{
		TilesShown += Board->GetSectorTilesShown(Sector).Num();
	}
	TInlineComponentArray<UStaticMeshComponent*> Meshes(Board);
	int32 TilesFound = 0;
	bool bFoundFarmInSector5 = false;
	for (const UStaticMeshComponent* Mesh : Meshes)
	{
		int32 Sector = 0;
		FName TileId;
		if (Board->FindTileOfComponent(Mesh, Sector, TileId))
		{
			++TilesFound;
			TestTrue(TEXT("The tile is one its Sector shows"), Board->GetSectorTilesShown(Sector).Contains(TileId));
			bFoundFarmInSector5 |= Sector == 5 && TileId == FName(TEXT("Farm"));
		}
	}
	TestTrue(TEXT("The board draws some Sector tiles"), TilesShown > 0);
	TestEqual(TEXT("Every drawn Sector tile, and nothing else, is found"), TilesFound, TilesShown);
	TestTrue(TEXT("Sector 5's Farm is found by its mesh"), bFoundFarmInSector5);

	int32 Sector = 0;
	FName TileId;
	TestFalse(TEXT("No component is no tile"), Board->FindTileOfComponent(nullptr, Sector, TileId));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEMarketBoardBlackMarketTileOfComponentTest, "DynastyOfEras.Presentation.MarketBoard.FindsTheBlackMarketTileOfAClickedComponent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEMarketBoardBlackMarketTileOfComponentTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEMarketBoard* Board = Test.World->SpawnActor<ADoEMarketBoard>();
	Board->ShowMarketOf(Test.GameState);

	TMap<FName, int32> Found;
	TInlineComponentArray<UStaticMeshComponent*> Meshes(Board);
	for (UStaticMeshComponent* Mesh : Meshes)
	{
		FName TileId;
		if (Board->FindBlackMarketTileOfComponent(Mesh, TileId))
		{
			++Found.FindOrAdd(TileId);
			int32 Sector = 0;
			FName SectorTile;
			TestFalse(TEXT("A Black Market tile is no Market Sector tile"), Board->FindTileOfComponent(Mesh, Sector, SectorTile));
		}
	}
	TMap<FName, int32> Shown;
	for (const FName TileId : Test.GameState->GetBlackMarket())
	{
		++Shown.FindOrAdd(TileId);
	}
	TestEqual(TEXT("Every Black Market tile drawn, and nothing else, is found"), Found.Num(), Shown.Num());
	for (const TPair<FName, int32>& Tile : Shown)
	{
		TestEqual(FString::Printf(TEXT("Each %s is found"), *Tile.Key.ToString()), Found.FindRef(Tile.Key), Tile.Value);
	}
	FName TileId;
	TestFalse(TEXT("No component is no tile"), Board->FindBlackMarketTileOfComponent(nullptr, TileId));
	return true;
}

#endif
