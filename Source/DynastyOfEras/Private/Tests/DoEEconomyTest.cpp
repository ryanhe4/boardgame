#include "Misc/AutomationTest.h"
#include "Rules/DoEEconomy.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace DoE::Rules;

namespace
{
	/** A radius-3 Territory of Plains with only the Capital on it. */
	FTerritory MakeEconomyTerritory()
	{
		FTerritoryMap Map;
		for (int32 Q = -3; Q <= 3; ++Q)
		{
			for (int32 R = -3; R <= 3; ++R)
			{
				if (FMath::Abs(Q + R) <= 3)
				{
					Map.Terrain.Add(FHex(Q, R), ETerrain::Plains);
				}
			}
		}
		return FTerritory::CreateInitial(Map).GetValue();
	}

	FTileSpec MakeProducer(FName TileId, const FResources& Production, ETileCategory Category = ETileCategory::Development)
	{
		FTileSpec Spec;
		Spec.TileId = TileId;
		Spec.Category = Category;
		Spec.AllowedTerrain = { ETerrain::Plains };
		Spec.Production = Production;
		return Spec;
	}

	/** Tile rules by tile id, standing in for the tile definitions; usable as an FTileSpecLookup. */
	struct FProducerSpecs
	{
		TMap<FName, FTileSpec> Specs;

		void Add(const FTileSpec& Spec) { Specs.Add(Spec.TileId, Spec); }

		TOptional<FTileSpec> operator()(FName TileId) const
		{
			const FTileSpec* Found = Specs.Find(TileId);
			return Found ? *Found : TOptional<FTileSpec>();
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEEconomyProductionTest, "DynastyOfEras.Rules.Economy.Production.PlacedDevelopmentsProduce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEEconomyProductionTest::RunTest(const FString& Parameters)
{
	FProducerSpecs Lookup;
	Lookup.Add(MakeProducer(TEXT("Farm"), FResources{ 0, 2, 0, 0 }));
	Lookup.Add(MakeProducer(TEXT("Mine"), FResources{ 1, 0, 1, 0 }));
	Lookup.Add(MakeProducer(TEXT("Market"), FResources{ 5, 0, 0, 0 }, ETileCategory::Building));
	Lookup.Add(MakeProducer(TEXT("Statue"), FResources{ 0, 0, 0, 5 }, ETileCategory::Wonder));

	FTerritory Territory = MakeEconomyTerritory();
	TestTrue(TEXT("A Territory with only the Capital produces nothing"), TerritoryProduction(Territory, Lookup) == FResources());

	Territory.PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 2));
	Territory.PlaceTile(FHex(-1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
	Territory.PlaceTile(FHex(0, 1), FPlacedTile(TEXT("Mine"), ETileCategory::Development, 4));
	// Two Farms (2 Food each) and a Mine (1 Gold, 1 Material).
	TestTrue(TEXT("Every placed Development's Production adds up"), TerritoryProduction(Territory, Lookup) == FResources{ 1, 4, 1, 0 });

	Territory.PlaceTile(FHex(1, -1), FPlacedTile(TEXT("Market"), ETileCategory::Building, 5));
	Territory.PlaceTile(FHex(-1, 1), FPlacedTile(TEXT("Statue"), ETileCategory::Wonder, 6));
	TestTrue(TEXT("Only Developments produce, whatever other tiles list"), TerritoryProduction(Territory, Lookup) == FResources{ 1, 4, 1, 0 });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEEconomyStartingStockTest, "DynastyOfEras.Rules.Economy.StartingStock.ByPlayOrderWithRandomGoods",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEEconomyStartingStockTest::RunTest(const FString& Parameters)
{
	bool bGoodsVary = false;
	FPlayerStock FirstSeedStock;
	for (int32 Seed = 1; Seed <= 20; ++Seed)
	{
		for (int32 Position = 0; Position < 4; ++Position)
		{
			FRandomStream Random(Seed);
			const FPlayerStock Stock = StartingStock(Position, Random);
			TestEqual(TEXT("Every Player starts with the starting Gold"), Stock.Resources.Gold, StartingGold);
			TestEqual(TEXT("Later Players start with more Population: 1, 2, 3, 4"), Stock.Population, Position + 1);
			TestEqual(TEXT("Every Player starts with the starting goods"), Stock.Resources.Food + Stock.Resources.Materials + Stock.Resources.Luxuries,
				StartingGoods);
			TestEqual(TEXT("Nobody starts with Victory Points"), Stock.VictoryPoints, 0);

			FRandomStream Again(Seed);
			TestTrue(TEXT("The same seed draws the same goods"), StartingStock(Position, Again) == Stock);
		}
		FRandomStream Random(Seed);
		const FPlayerStock Stock = StartingStock(0, Random);
		if (Seed == 1)
		{
			FirstSeedStock = Stock;
		}
		bGoodsVary |= !(Stock == FirstSeedStock);
	}
	TestTrue(TEXT("The goods are drawn at random"), bGoodsVary);
	return true;
}

#endif
