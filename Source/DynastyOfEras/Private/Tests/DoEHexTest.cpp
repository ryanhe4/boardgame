#include "Misc/AutomationTest.h"
#include "Rules/DoEHex.h"

#if WITH_DEV_AUTOMATION_TESTS

using DoE::Rules::FHex;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEHexDistanceTest, "DynastyOfEras.Rules.Hex.Distance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEHexDistanceTest::RunTest(const FString& Parameters)
{
	const FHex Origin(0, 0);
	TestEqual(TEXT("Distance to self is 0"), FHex::Distance(Origin, Origin), 0);
	TestEqual(TEXT("Distance to a neighbor is 1"), FHex::Distance(Origin, FHex(1, -1)), 1);
	TestEqual(TEXT("Straight line along q"), FHex::Distance(Origin, FHex(3, 0)), 3);
	// (2,1) has s = -3: two steps along q plus one along r.
	TestEqual(TEXT("Bent path"), FHex::Distance(Origin, FHex(2, 1)), 3);
	TestEqual(TEXT("Opposite corners of a radius-3 hexagon"), FHex::Distance(FHex(-3, 0), FHex(3, 0)), 6);
	TestEqual(TEXT("Distance is symmetric"), FHex::Distance(FHex(1, 2), FHex(-2, 0)), FHex::Distance(FHex(-2, 0), FHex(1, 2)));
	TestEqual(TEXT("Mixed signs"), FHex::Distance(FHex(1, 2), FHex(-2, 0)), 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEHexNeighborsTest, "DynastyOfEras.Rules.Hex.Neighbors",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEHexNeighborsTest::RunTest(const FString& Parameters)
{
	const FHex Center(2, -1);
	const TArray<FHex> Neighbors = Center.Neighbors();

	TestEqual(TEXT("A hex has six neighbors"), Neighbors.Num(), 6);

	const TArray<FHex> Expected = { FHex(3, -2), FHex(3, -1), FHex(2, 0), FHex(1, 0), FHex(1, -1), FHex(2, -2) };
	for (const FHex& Hex : Expected)
	{
		TestTrue(FString::Printf(TEXT("(%d,%d) is a neighbor"), Hex.Q, Hex.R), Neighbors.Contains(Hex));
	}

	TestTrue(TEXT("Adjacent hexes are adjacent"), FHex::AreAdjacent(Center, FHex(2, 0)));
	TestFalse(TEXT("A hex is not adjacent to itself"), FHex::AreAdjacent(Center, Center));
	TestFalse(TEXT("Hexes two apart are not adjacent"), FHex::AreAdjacent(Center, FHex(4, -1)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEHexLineTest, "DynastyOfEras.Rules.Hex.Line",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEHexLineTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("A point inside a hex rounds to it"), FHex::Round(1.2, -0.1) == FHex(1, 0));
	// Rounding each coordinate alone would give (0, 0), whose S of 0 is far from -0.85.
	TestTrue(TEXT("A point between hexes rounds as a cube coordinate"), FHex::Round(0.45, 0.4) == FHex(1, 0));

	TestEqual(TEXT("No hexes on the line to the same hex"), FHex::Line(FHex(1, 1), FHex(1, 1)).Num(), 0);
	TestTrue(TEXT("A straight line runs through each hex on the way"),
		FHex::Line(FHex(0, 0), FHex(3, 0)) == TArray<FHex>({ FHex(1, 0), FHex(2, 0), FHex(3, 0) }));
	// Off the axes: (3, -1) is reached through (1, 0) and (2, -1).
	TestTrue(TEXT("A line off the axes steps from neighbor to neighbor"),
		FHex::Line(FHex(0, 0), FHex(3, -1)) == TArray<FHex>({ FHex(1, 0), FHex(2, -1), FHex(3, -1) }));
	return true;
}

#endif
