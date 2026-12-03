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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEMarketBoardChosenTileTest, "DynastyOfEras.Presentation.MarketBoard.OutlinesTheChosenTile",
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
	const auto FarmBox = [Board, FarmIndex]()
	{
		TInlineComponentArray<UStaticMeshComponent*> Meshes(Board);
		int32 Index = FarmIndex;
		for (const UStaticMeshComponent* Mesh : Meshes)
		{
			int32 Sector = 0;
			FName TileId;
			if (Board->FindTileOfComponent(Mesh, Sector, TileId) && Sector == 5 && Index-- == 0)
			{
				return Mesh->Bounds.GetBox();
			}
		}
		return FBox(ForceInit);
	};
	const auto OutlineShown = [Board]()
	{
		const UStaticMeshComponent* Outline = Board->GetChosenTileOutline();
		return Outline && Outline->IsVisible();
	};
	TestEqual(TEXT("No tile is outlined at first"), Board->GetChosenTileIndex(5), INDEX_NONE);
	TestFalse(TEXT("and no outline is drawn"), OutlineShown());

	Board->SetChosenTile(5, TEXT("Farm"));
	TestEqual(TEXT("The chosen tile is outlined"), Board->GetChosenTileIndex(5), FarmIndex);
	if (TestTrue(TEXT("The outline is drawn"), OutlineShown()))
	{
		const FBox Tile = FarmBox();
		const FBox Outline = Board->GetChosenTileOutline()->Bounds.GetBox();
		const double Thickness = Board->ChosenOutlineThickness;
		TestEqual(TEXT("It stands out ChosenOutlineThickness beyond the tile's sides"), Outline.Max.X - Tile.Max.X, Thickness, 0.01);
		TestEqual(TEXT("on every side"), Tile.Min.Y - Outline.Min.Y, Thickness, 0.01);
		TestTrue(TEXT("Its top is just below the tile's, so the tile's top shows"), Outline.Max.Z < Tile.Max.Z && Outline.Max.Z > Tile.Max.Z - 2.0);
		TestEqual(TEXT("It stands on the plate with the tile"), Outline.Min.Z, Tile.Min.Z, 0.01);
		TestEqual(TEXT("It takes no clicks, which go to the tile"), Board->GetChosenTileOutline()->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
	}

	Board->SetChosenTile(5, TEXT("NoSuchTile"));
	TestEqual(TEXT("A tile the Sector does not show is not outlined"), Board->GetChosenTileIndex(5), INDEX_NONE);
	TestFalse(TEXT("and the outline is hidden"), OutlineShown());

	Board->SetChosenTile(5, TEXT("Farm"));
	Board->SetChosenTile(0, NAME_None);
	TestEqual(TEXT("No Sector clears the choice"), Board->GetChosenTileIndex(5), INDEX_NONE);
	TestFalse(TEXT("and hides the outline"), OutlineShown());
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

#endif
