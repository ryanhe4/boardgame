#include "Misc/AutomationTest.h"
#include "Rules/DoEGreatPeople.h"
#include "DoERulesTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace DoE::Rules;

namespace
{
	/** A radius-3 Territory of Plains, except a Mountain at (0, 2), with a Farm of Tile Value 3 at (0, 1) and (1, 0). */
	FTerritory MakePassiveTerritory()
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
		Map.Terrain[FHex(0, 2)] = ETerrain::Mountain;
		FTerritory Territory = FTerritory::CreateInitial(Map).GetValue();
		Territory.PlaceTile(FHex(0, 1), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
		Territory.PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
		return Territory;
	}

	FTileSpec MakePassiveTile(FName TileId, ETileCategory Category)
	{
		FTileSpec Spec;
		Spec.TileId = TileId;
		Spec.Category = Category;
		Spec.AllowedTerrain = { ETerrain::Plains };
		return Spec;
	}

	template <typename KindType>
	FGreatPersonPassive MakeGreatPersonPassive(KindType Kind = KindType())
	{
		FGreatPersonPassive Passive;
		Passive.Kind.Set<KindType>(Kind);
		return Passive;
	}

	FActionDiceRoll MakePassiveRoll(int32 Die1, int32 Die2)
	{
		FActionDiceRoll Roll;
		Roll[0] = Die1;
		Roll[1] = Die2;
		return Roll;
	}

	const FRuleModifiers NoPassives = PantheonRuleModifiers({});
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonPassiveNoneTest, "DynastyOfEras.Rules.GreatPeople.Passive.EmptyPantheonKeepsNormalRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonPassiveNoneTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Settlements stay three apart"), NoPassives.MinSettlementDistance, 3);
	TestEqual(TEXT("The Holding Area keeps three slots"), NoPassives.HoldingAreaSlots, 3);
	TestEqual(TEXT("Acquire keeps to the die's Sector"), NoPassives.AcquireSectorReach, 0);
	TestEqual(TEXT("A Golden Age needs equal dice"), NoPassives.GoldenAgeReach, 0);
	TestTrue(TEXT("No Terrain exception"), NoPassives.TerrainExceptions.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonPassiveMarketSectorTest, "DynastyOfEras.Rules.GreatPeople.Passive.AcquireFromNeighboringSector",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonPassiveMarketSectorTest::RunTest(const FString& Parameters)
{
	const FRuleModifiers Kept = PantheonRuleModifiers({ MakeGreatPersonPassive<FAcquireFromNeighboringSector>() });
	const TArray<FName> Tiles = { TEXT("Mine") };
	const FHoldingArea Empty;

	TestEqual(TEXT("Without it, Sector 3 is refused for a 4"),
		CheckAcquire({ 3, TEXT("Mine") }, 4, Tiles, Empty, NoPassives), EActionRejection::SectorDoesNotMatchDie);
	TestEqual(TEXT("With it, Sector 3 is allowed for a 4"), CheckAcquire({ 3, TEXT("Mine") }, 4, Tiles, Empty, Kept), EActionRejection::None);
	TestEqual(TEXT("With it, Sector 6 is allowed for a 1"), CheckAcquire({ 6, TEXT("Mine") }, 1, Tiles, Empty, Kept), EActionRejection::None);
	TestEqual(TEXT("With it, Sector 1 is allowed for a 6"), CheckAcquire({ 1, TEXT("Mine") }, 6, Tiles, Empty, Kept), EActionRejection::None);
	TestEqual(TEXT("With it, Sector 2 is still refused for a 4"),
		CheckAcquire({ 2, TEXT("Mine") }, 4, Tiles, Empty, Kept), EActionRejection::SectorDoesNotMatchDie);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonPassiveHoldingAreaTest, "DynastyOfEras.Rules.GreatPeople.Passive.ExtraHoldingAreaSlot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonPassiveHoldingAreaTest::RunTest(const FString& Parameters)
{
	const FRuleModifiers Kept = PantheonRuleModifiers({ MakeGreatPersonPassive<FExtraHoldingAreaSlot>() });
	const TArray<FName> Sector2 = { TEXT("Port") };
	FHoldingArea Holding;
	Holding.Add(TEXT("Farm"), 3);
	Holding.Add(TEXT("Mine"), 3);
	Holding.Add(TEXT("Temple"), 3);

	TestEqual(TEXT("Without it, a fourth tile is refused"),
		CheckAcquire({ 2, TEXT("Port") }, 2, Sector2, Holding, NoPassives), EActionRejection::HoldingAreaFull);
	TestEqual(TEXT("With it, a fourth tile is allowed"), CheckAcquire({ 2, TEXT("Port") }, 2, Sector2, Holding, Kept), EActionRejection::None);
	TestEqual(TEXT("It goes into slot 4"), ApplyAcquire({ 2, TEXT("Port") }, Holding, Kept), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonPassiveTerrainTest, "DynastyOfEras.Rules.GreatPeople.Passive.TerrainException",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonPassiveTerrainTest::RunTest(const FString& Parameters)
{
	const FTerritory Territory = MakePassiveTerritory();
	const FHex Mountain(0, 2);
	const FTileSpec Mine = MakePassiveTile(TEXT("Mine"), ETileCategory::Development);
	const FTileSpec Library = MakePassiveTile(TEXT("Library"), ETileCategory::Building);
	const FRuleModifiers Kept = PantheonRuleModifiers({ MakeGreatPersonPassive(FTerrainException{ ETileCategory::Development, ETerrain::Mountain }) });

	TestEqual(TEXT("Without it, a Development on a Mountain is refused"),
		CheckBuildPlacement(Territory, Mountain, Mine, 3, NoPassives, DoE::Test::NoTileSpec), EActionRejection::TerrainNotAllowed);
	TestEqual(TEXT("With it, a Development on a Mountain is allowed"),
		CheckBuildPlacement(Territory, Mountain, Mine, 3, Kept, DoE::Test::NoTileSpec), EActionRejection::None);
	TestEqual(TEXT("With it, another category on a Mountain is still refused"),
		CheckBuildPlacement(Territory, Mountain, Library, 3, Kept, DoE::Test::NoTileSpec), EActionRejection::TerrainNotAllowed);
	TestTrue(TEXT("The buildable hexes agree: with it, the Mountain is one"), FindBuildableHexes(Territory, Mine, 3, Kept, DoE::Test::NoTileSpec).Contains(Mountain));
	TestFalse(TEXT("Without it, it is not"), FindBuildableHexes(Territory, Mine, 3, NoPassives, DoE::Test::NoTileSpec).Contains(Mountain));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonPassiveGoldenAgeTest, "DynastyOfEras.Rules.GreatPeople.Passive.GoldenAgeOnNeighboringDice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonPassiveGoldenAgeTest::RunTest(const FString& Parameters)
{
	const FRuleModifiers Kept = PantheonRuleModifiers({ MakeGreatPersonPassive<FGoldenAgeOnNeighboringDice>() });

	TestFalse(TEXT("Without it, a 2 and a 3 are no Golden Age"), IsGoldenAge(MakePassiveRoll(2, 3), NoPassives));
	TestTrue(TEXT("With it, a 2 and a 3 are a Golden Age"), IsGoldenAge(MakePassiveRoll(2, 3), Kept));
	TestFalse(TEXT("Without it, a 6 and a 1 are no Golden Age"), IsGoldenAge(MakePassiveRoll(6, 1), NoPassives));
	TestTrue(TEXT("With it, a 6 and a 1 are a Golden Age"), IsGoldenAge(MakePassiveRoll(6, 1), Kept));
	TestFalse(TEXT("With it, a 2 and a 4 are still no Golden Age"), IsGoldenAge(MakePassiveRoll(2, 4), Kept));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonPassiveSettlementTest, "DynastyOfEras.Rules.GreatPeople.Passive.SettlementsTwoApart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonPassiveSettlementTest::RunTest(const FString& Parameters)
{
	const FTerritory Territory = MakePassiveTerritory();
	const FTileSpec Town = MakePassiveTile(TEXT("Town"), ETileCategory::Settlement);
	const FRuleModifiers Kept = PantheonRuleModifiers({ MakeGreatPersonPassive<FSettlementsTwoApart>() });
	// (2, -1) is two hexes from the Capital and touches the Farm at (1, 0).
	const FHex TwoAway(2, -1);

	TestEqual(TEXT("Without it, a Settlement two hexes from the Capital is refused"),
		CheckBuildPlacement(Territory, TwoAway, Town, 3, NoPassives, DoE::Test::NoTileSpec), EActionRejection::SettlementTooClose);
	TestEqual(TEXT("With it, it is allowed"), CheckBuildPlacement(Territory, TwoAway, Town, 3, Kept, DoE::Test::NoTileSpec), EActionRejection::None);
	TestEqual(TEXT("With it, a Settlement next to the Capital is still refused"),
		CheckBuildPlacement(Territory, FHex(1, -1), Town, 3, Kept, DoE::Test::NoTileSpec), EActionRejection::SettlementTooClose);
	TestTrue(TEXT("The buildable hexes agree: with it, the hex is one"), FindBuildableHexes(Territory, Town, 3, Kept, DoE::Test::NoTileSpec).Contains(TwoAway));
	TestFalse(TEXT("Without it, it is not"), FindBuildableHexes(Territory, Town, 3, NoPassives, DoE::Test::NoTileSpec).Contains(TwoAway));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonPassiveTwoKeptTest, "DynastyOfEras.Rules.GreatPeople.Passive.TwoKeptBothApply",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonPassiveTwoKeptTest::RunTest(const FString& Parameters)
{
	const FRuleModifiers Kept = PantheonRuleModifiers({ MakeGreatPersonPassive<FExtraHoldingAreaSlot>(),
		MakeGreatPersonPassive(FTerrainException{ ETileCategory::Building, ETerrain::Hills }) });
	TestEqual(TEXT("The first one's exception applies"), Kept.HoldingAreaSlots, 4);
	TestTrue(TEXT("And so does the second's"),
		Kept.TerrainExceptions == TArray<FTerrainException>{ FTerrainException{ ETileCategory::Building, ETerrain::Hills } });
	return true;
}

#endif
