#include "Misc/AutomationTest.h"
#include "Rules/DoEActions.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace DoE::Rules;

namespace
{
	/**
	 * A radius-3 Territory of Plains with only the Capital on it, and Forests: (1, 0) next to the Capital with Chop
	 * number 4, (3, 0) next to no tile with Chop number 2, and (0, 1) next to the Capital given no number.
	 */
	FTerritory MakeForestTerritory()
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
		Map.Terrain[FHex(1, 0)] = ETerrain::Forest;
		Map.Terrain[FHex(3, 0)] = ETerrain::Forest;
		Map.Terrain[FHex(0, 1)] = ETerrain::Forest;
		Map.ChopNumbers.Add(FHex(1, 0), 4);
		Map.ChopNumbers.Add(FHex(3, 0), 2);
		return FTerritory::CreateInitial(Map).GetValue();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEChopRulesOrderTest, "DynastyOfEras.Rules.Actions.Chop.JudgedHexForestNeighborThenNumber",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEChopRulesOrderTest::RunTest(const FString& Parameters)
{
	const FTerritory Territory = MakeForestTerritory();

	TestEqual(TEXT("A Forest next to the Capital with its Chop number is Chopped"), CheckChop(Territory, FHex(1, 0), 4), EActionRejection::None);
	TestEqual(TEXT("A hex off the Territory: refused first"), CheckChop(Territory, FHex(4, 0), 4), EActionRejection::HexOffTerritory);
	TestEqual(TEXT("A Plains hex next to the Capital: not Forest"), CheckChop(Territory, FHex(-1, 0), 4), EActionRejection::NotForest);
	TestEqual(TEXT("The Capital's hex is not Forest either"), CheckChop(Territory, FHex(0, 0), 4), EActionRejection::NotForest);
	TestEqual(TEXT("A Forest next to no tile: refused before its number is judged"), CheckChop(Territory, FHex(3, 0), 4),
		EActionRejection::ForestNotNextToTile);
	TestEqual(TEXT("A Forest next to no tile, even with its number"), CheckChop(Territory, FHex(3, 0), 2), EActionRejection::ForestNotNextToTile);
	TestEqual(TEXT("One off the Chop number does not Chop"), CheckChop(Territory, FHex(1, 0), 3), EActionRejection::ChopNumberMismatch);
	TestEqual(TEXT("Six and one are not the same number"), CheckChop(Territory, FHex(1, 0), 5), EActionRejection::ChopNumberMismatch);
	TestEqual(TEXT("A Forest given no number matches no die"), CheckChop(Territory, FHex(0, 1), 1), EActionRejection::ChopNumberMismatch);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEChopRulesNeighborTileTest, "DynastyOfEras.Rules.Actions.Chop.AnyOwnTileMakesAForestReachable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEChopRulesNeighborTileTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = MakeForestTerritory();
	// A Farm at (2, 0) touches the Forest at (3, 0).
	Territory.PlaceTile(FHex(2, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 6));

	TestEqual(TEXT("A Forest next to a Farm is Chopped with its number, whatever the Farm's Tile Value"), CheckChop(Territory, FHex(3, 0), 2),
		EActionRejection::None);

	// A tile Built on a Forest stands on it: the hex is not cleared under it.
	Territory.PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Lumberyard"), ETileCategory::Development, 4));
	TestEqual(TEXT("A Forest a tile stands on is not Chopped"), CheckChop(Territory, FHex(1, 0), 4), EActionRejection::HexOccupied);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEChopRulesApplyTest, "DynastyOfEras.Rules.Actions.Chop.TurnsForestIntoPlainsForMaterials",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEChopRulesApplyTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = MakeForestTerritory();

	FPlayerStock TwoMaterials;
	TwoMaterials.Resources.Materials = 2;
	TestTrue(TEXT("A Chop gains 2 Materials and nothing else"), ChopGain() == TwoMaterials);

	TestTrue(TEXT("Chopping the Forest goes through"), Territory.ChopForest(FHex(1, 0)));
	TestEqual(TEXT("The hex is Plains"), Territory.GetTerrain(FHex(1, 0)), TOptional<ETerrain>(ETerrain::Plains));
	TestFalse(TEXT("and has no Chop number"), Territory.GetChopNumber(FHex(1, 0)).IsSet());
	TestEqual(TEXT("The other Forests keep theirs"), Territory.GetChopNumber(FHex(3, 0)), TOptional<int32>(2));
	TestEqual(TEXT("A Chopped hex is no Forest to Chop again"), CheckChop(Territory, FHex(1, 0), 4), EActionRejection::NotForest);
	TestEqual(TEXT("No tile is placed"), Territory.GetTile(FHex(1, 0)), static_cast<const FPlacedTile*>(nullptr));
	TestEqual(TEXT("The Leader stays on the Capital"), Territory.GetLeaderHex(), FTerritory::Center());

	TestFalse(TEXT("A Plains hex cannot be Chopped"), Territory.ChopForest(FHex(-1, 0)));
	TestFalse(TEXT("nor a hex off the Territory"), Territory.ChopForest(FHex(4, 0)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEChopRulesQueryTest, "DynastyOfEras.Rules.Actions.Chop.QueryChoppableHexes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEChopRulesQueryTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = MakeForestTerritory();
	TestTrue(TEXT("With a 4, only the Forest next to the Capital"), FindChoppableHexes(Territory, 4) == TArray<FHex>{ FHex(1, 0) });
	TestTrue(TEXT("With a 2, none: that Forest touches no tile"), FindChoppableHexes(Territory, 2).IsEmpty());

	Territory.PlaceTile(FHex(2, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 6));
	TestTrue(TEXT("A Farm next to it makes it choppable with a 2"), FindChoppableHexes(Territory, 2) == TArray<FHex>{ FHex(3, 0) });
	return true;
}

#endif
