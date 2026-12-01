#include "Misc/AutomationTest.h"
#include "Rules/DoEActions.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace DoE::Rules;

namespace
{
	/** A radius-3 Territory of Plains, except a Mountain at (3, -1), with only the Capital on it. */
	FTerritory MakeMarkTerritory()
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
		Map.Terrain[FHex(3, -1)] = ETerrain::Mountain;
		return FTerritory::CreateInitial(Map).GetValue();
	}

	FTileSpec MakeMarkTile(FName TileId, ETileCategory Category, ETerrain Terrain = ETerrain::Plains)
	{
		FTileSpec Spec;
		Spec.TileId = TileId;
		Spec.Category = Category;
		Spec.AllowedTerrain = { Terrain };
		return Spec;
	}

	/** The game's tiles: a Farm and a Wonder, both only on Plains. */
	TArray<FTileSpec> MarkPlainsTiles()
	{
		return { MakeMarkTile(TEXT("Farm"), ETileCategory::Development), MakeMarkTile(TEXT("Pyramid"), ETileCategory::Wonder) };
	}

	/** The marks as a set, to compare without order. */
	TSet<FHex> MarkSet(const TArray<FHex>& Hexes)
	{
		return TSet<FHex>(Hexes);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEUpgradeMarkCandidatesTest, "DynastyOfEras.Rules.UpgradeMarks.CandidatesAreEmptyNeighborsSomeTileAllows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEUpgradeMarkCandidatesTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = MakeMarkTerritory();
	// A Wonder on the edge at (3, 0). Its neighbors (4, -1), (4, 0) and (3, 1) are off the Territory; (2, 0) holds a
	// Farm; (3, -1) is a Mountain no Plains tile allows. Only (2, 1) is left.
	Territory.PlaceTile(FHex(3, 0), FPlacedTile(TEXT("Pyramid"), ETileCategory::Wonder, 2));
	Territory.PlaceTile(FHex(2, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 2));

	TestTrue(TEXT("Occupied, off-Territory and unbuildable-Terrain neighbors are no candidates"),
		MarkSet(FindUpgradeMarkCandidates(Territory, FHex(3, 0), MarkPlainsTiles())).Array() == TArray<FHex>{ FHex(2, 1) });

	TArray<FHex> WithMine = FindUpgradeMarkCandidates(Territory, FHex(3, 0),
		{ MakeMarkTile(TEXT("Farm"), ETileCategory::Development), MakeMarkTile(TEXT("Mine"), ETileCategory::Development, ETerrain::Mountain) });
	TestTrue(TEXT("A Terrain some tile allows is a candidate, whatever the Market holds"),
		MarkSet(WithMine).Num() == 2 && WithMine.Contains(FHex(3, -1)) && WithMine.Contains(FHex(2, 1)));

	TArray<FHex> WithMountainPerson = FindUpgradeMarkCandidates(Territory, FHex(3, 0),
		{ MakeMarkTile(TEXT("Farm"), ETileCategory::Development), MakeMarkTile(TEXT("Sage"), ETileCategory::GreatPerson, ETerrain::Mountain) });
	TestFalse(TEXT("A Great Person is never Built, so its Terrain does not count"), WithMountainPerson.Contains(FHex(3, -1)));

	FTerritory Center = MakeMarkTerritory();
	Center.PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Pyramid"), ETileCategory::Wonder, 2));
	TestEqual(TEXT("Settlement distance does not matter: every empty neighbor but the Capital's hex"),
		MarkSet(FindUpgradeMarkCandidates(Center, FHex(1, 0), MarkPlainsTiles())).Num(), 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEUpgradeMarkPlaceTest, "DynastyOfEras.Rules.UpgradeMarks.MarksNumMarksCandidatesBySeed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEUpgradeMarkPlaceTest::RunTest(const FString& Parameters)
{
	const FHex Wonder(1, 0);
	const TSet<FHex> Candidates = { FHex(2, -1), FHex(2, 0), FHex(1, 1), FHex(0, 1), FHex(1, -1) };
	TSet<FHex> FirstSeedMarks;
	bool bMarksVary = false;
	for (int32 Seed = 1; Seed <= 20; ++Seed)
	{
		FTerritory Territory = MakeMarkTerritory();
		Territory.PlaceTile(Wonder, FPlacedTile(TEXT("Pyramid"), ETileCategory::Wonder, 2));
		FRandomStream Random(Seed);
		const TArray<FHex> Marked = PlaceUpgradeMarks(Territory, Wonder, 2, MarkPlainsTiles(), Random);

		const TSet<FHex> Marks = MarkSet(Marked);
		if (!TestEqual(TEXT("Two different hexes are marked"), Marks.Num(), 2))
		{
			return false;
		}
		TestTrue(TEXT("Only candidates are marked"), Marks.Difference(Candidates).IsEmpty());
		TestTrue(TEXT("The Territory holds exactly the returned marks"),
			Territory.GetUpgradeMarks().Num() == 2 && Territory.GetUpgradeMarks().Includes(Marks));

		FTerritory Again = MakeMarkTerritory();
		Again.PlaceTile(Wonder, FPlacedTile(TEXT("Pyramid"), ETileCategory::Wonder, 2));
		FRandomStream SameSeed(Seed);
		TestTrue(TEXT("The same seed marks the same hexes"), MarkSet(PlaceUpgradeMarks(Again, Wonder, 2, MarkPlainsTiles(), SameSeed)).Includes(Marks));

		if (Seed == 1)
		{
			FirstSeedMarks = Marks;
		}
		bMarksVary |= !FirstSeedMarks.Includes(Marks);
	}
	TestTrue(TEXT("Different seeds mark different hexes"), bMarksVary);

	FTerritory Edge = MakeMarkTerritory();
	Edge.PlaceTile(FHex(3, 0), FPlacedTile(TEXT("Pyramid"), ETileCategory::Wonder, 2));
	Edge.PlaceTile(FHex(2, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 2));
	FRandomStream Random(1);
	const TArray<FHex> Few = PlaceUpgradeMarks(Edge, FHex(3, 0), 2, MarkPlainsTiles(), Random);
	TestTrue(TEXT("With fewer candidates than marks, every candidate is marked"), Few == TArray<FHex>{ FHex(2, 1) });
	TestTrue(TEXT("The Territory shows the one mark"), Edge.HasUpgradeMark(FHex(2, 1)) && Edge.GetUpgradeMarks().Num() == 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEUpgradeMarkBuildTest, "DynastyOfEras.Rules.UpgradeMarks.TileOnMarkedHexIsUpgraded",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEUpgradeMarkBuildTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = MakeMarkTerritory();
	TestFalse(TEXT("An off-Territory hex cannot be marked"), Territory.MarkUpgrade(FHex(4, 0)));
	TestTrue(TEXT("A Territory hex can be marked"), Territory.MarkUpgrade(FHex(1, 0)));
	TestFalse(TEXT("A marked hex cannot be marked again"), Territory.MarkUpgrade(FHex(1, 0)));
	Territory.MarkUpgrade(FHex(-1, 0));
	Territory.MarkUpgrade(FHex(0, 3));

	const TPair<FHex, FPlacedTile> Builds[] = {
		{ FHex(1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3) },
		{ FHex(-1, 0), FPlacedTile(TEXT("Library"), ETileCategory::Building, 3) },
		{ FHex(0, 3), FPlacedTile(TEXT("Village"), ETileCategory::Settlement, 3) },
	};
	for (const TPair<FHex, FPlacedTile>& Build : Builds)
	{
		Territory.PlaceTile(Build.Key, Build.Value);
		const FPlacedTile* Placed = Territory.GetTile(Build.Key);
		TestTrue(FString::Printf(TEXT("%s on a marked hex is placed upgraded"), *Build.Value.TileId.ToString()), Placed && Placed->bUpgraded);
		TestTrue(FString::Printf(TEXT("The mark stays under %s"), *Build.Value.TileId.ToString()), Territory.HasUpgradeMark(Build.Key));
	}

	Territory.PlaceTile(FHex(0, 1), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
	TestFalse(TEXT("A tile on an unmarked hex is not upgraded"), Territory.GetTile(FHex(0, 1))->bUpgraded);
	TestFalse(TEXT("An unmarked hex has no mark"), Territory.HasUpgradeMark(FHex(0, 1)));
	return true;
}

#endif
