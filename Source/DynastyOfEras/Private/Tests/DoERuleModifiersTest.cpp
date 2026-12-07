#include "Misc/AutomationTest.h"
#include "Rules/DoEActions.h"
#include "DoERulesTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace DoE::Rules;

namespace
{
	/** A radius-3 Territory of Plains, except a Mountain at (0, 2), with only the Capital on it. */
	FTerritory MakeModifiersTerritory()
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
		return FTerritory::CreateInitial(Map).GetValue();
	}

	FTileSpec MakeModifiersTile(FName TileId, ETileCategory Category = ETileCategory::Development)
	{
		FTileSpec Spec;
		Spec.TileId = TileId;
		Spec.Category = Category;
		Spec.AllowedTerrain = { ETerrain::Plains };
		return Spec;
	}

	FActionDiceRoll MakeModifiersRoll(int32 Die1, int32 Die2)
	{
		FActionDiceRoll Roll;
		Roll[0] = Die1;
		Roll[1] = Die2;
		return Roll;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERuleModifiersSettlementTest, "DynastyOfEras.Rules.Actions.RuleModifiers.SettlementDistance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERuleModifiersSettlementTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = MakeModifiersTerritory();
	Territory.PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
	const FTileSpec Town = MakeModifiersTile(TEXT("Town"), ETileCategory::Settlement);
	FRuleModifiers TwoApart;
	TwoApart.MinSettlementDistance = 2;

	TestEqual(TEXT("By default a Settlement two hexes from the Capital is too close"),
		CheckBuildPlacement(Territory, FHex(2, -1), Town, 3, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::SettlementTooClose);
	TestEqual(TEXT("With distance 2, a Settlement two hexes from the Capital is allowed"),
		CheckBuildPlacement(Territory, FHex(2, -1), Town, 3, TwoApart, DoE::Test::NoTileSpec), EActionRejection::None);
	TestEqual(TEXT("With distance 2, a Settlement next to the Capital is still too close"),
		CheckBuildPlacement(Territory, FHex(1, -1), Town, 3, TwoApart, DoE::Test::NoTileSpec), EActionRejection::SettlementTooClose);
	TestTrue(TEXT("The buildable hexes follow the distance"), FindBuildableHexes(Territory, Town, 3, TwoApart, DoE::Test::NoTileSpec).Contains(FHex(2, -1)));
	TestFalse(TEXT("The default buildable hexes do not"), FindBuildableHexes(Territory, Town, 3, FRuleModifiers(), DoE::Test::NoTileSpec).Contains(FHex(2, -1)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERuleModifiersHoldingAreaTest, "DynastyOfEras.Rules.Actions.RuleModifiers.HoldingAreaSlots",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERuleModifiersHoldingAreaTest::RunTest(const FString& Parameters)
{
	const TArray<FName> Sector2 = { TEXT("Port"), TEXT("Quarry") };
	FRuleModifiers FourSlots;
	FourSlots.HoldingAreaSlots = 4;
	FHoldingArea Holding;
	Holding.Add(TEXT("Farm"), FourSlots.HoldingAreaSlots);
	Holding.Add(TEXT("Mine"), FourSlots.HoldingAreaSlots);
	Holding.Add(TEXT("Temple"), FourSlots.HoldingAreaSlots);

	TestEqual(TEXT("By default three tiles fill the Holding Area"),
		CheckAcquire({ 2, TEXT("Port") }, 2, Sector2, Holding, FRuleModifiers()), EActionRejection::HoldingAreaFull);
	TestEqual(TEXT("With four slots, a fourth tile needs no discard"),
		CheckAcquire({ 2, TEXT("Port") }, 2, Sector2, Holding, FourSlots), EActionRejection::None);
	TestEqual(TEXT("The fourth tile goes into slot 4"), ApplyAcquire({ 2, TEXT("Port") }, Holding, FourSlots), 4);
	TestEqual(TEXT("Slot 4 holds it"), Holding.GetSlot(4), FName(TEXT("Port")));

	TestEqual(TEXT("Four tiles fill four slots"),
		CheckAcquire({ 2, TEXT("Quarry") }, 2, Sector2, Holding, FourSlots), EActionRejection::HoldingAreaFull);
	TestEqual(TEXT("Slot 4 may be discarded"),
		CheckAcquire({ 2, TEXT("Quarry"), 4 }, 2, Sector2, Holding, FourSlots), EActionRejection::None);
	TestEqual(TEXT("There is no slot 5"),
		CheckAcquire({ 2, TEXT("Quarry"), 5 }, 2, Sector2, Holding, FourSlots), EActionRejection::InvalidDiscardSlot);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERuleModifiersAcquireTest, "DynastyOfEras.Rules.Actions.RuleModifiers.AcquireSectorReach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERuleModifiersAcquireTest::RunTest(const FString& Parameters)
{
	const TArray<FName> Tiles = { TEXT("Mine") };
	const FHoldingArea Empty;
	FRuleModifiers OneAway;
	OneAway.AcquireSectorReach = 1;

	TestEqual(TEXT("By default Sector 5 does not match a 4"),
		CheckAcquire({ 5, TEXT("Mine") }, 4, Tiles, Empty, FRuleModifiers()), EActionRejection::SectorDoesNotMatchDie);
	TestEqual(TEXT("With reach 1, Sector 5 matches a 4"), CheckAcquire({ 5, TEXT("Mine") }, 4, Tiles, Empty, OneAway), EActionRejection::None);
	TestEqual(TEXT("With reach 1, Sector 3 matches a 4"), CheckAcquire({ 3, TEXT("Mine") }, 4, Tiles, Empty, OneAway), EActionRejection::None);
	TestEqual(TEXT("With reach 1, Sector 6 does not match a 4"),
		CheckAcquire({ 6, TEXT("Mine") }, 4, Tiles, Empty, OneAway), EActionRejection::SectorDoesNotMatchDie);
	TestEqual(TEXT("With reach 1, Sector 1 matches a 6"), CheckAcquire({ 1, TEXT("Mine") }, 6, Tiles, Empty, OneAway), EActionRejection::None);
	TestEqual(TEXT("With reach 1, Sector 6 matches a 1"), CheckAcquire({ 6, TEXT("Mine") }, 1, Tiles, Empty, OneAway), EActionRejection::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERuleModifiersGoldenAgeTest, "DynastyOfEras.Rules.Actions.RuleModifiers.GoldenAgeReach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERuleModifiersGoldenAgeTest::RunTest(const FString& Parameters)
{
	FRuleModifiers OneApart;
	OneApart.GoldenAgeReach = 1;

	TestFalse(TEXT("By default a 4 and a 5 are not a Golden Age"), IsGoldenAge(MakeModifiersRoll(4, 5), FRuleModifiers()));
	TestTrue(TEXT("With reach 1, a 4 and a 5 are a Golden Age"), IsGoldenAge(MakeModifiersRoll(4, 5), OneApart));
	TestTrue(TEXT("With reach 1, a 6 and a 1 are a Golden Age"), IsGoldenAge(MakeModifiersRoll(6, 1), OneApart));
	TestTrue(TEXT("With reach 1, equal dice are still a Golden Age"), IsGoldenAge(MakeModifiersRoll(2, 2), OneApart));
	TestFalse(TEXT("With reach 1, a 4 and a 6 are not a Golden Age"), IsGoldenAge(MakeModifiersRoll(4, 6), OneApart));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERuleModifiersTerrainTest, "DynastyOfEras.Rules.Actions.RuleModifiers.TerrainExceptions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERuleModifiersTerrainTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = MakeModifiersTerritory();
	// The Mountain at (0, 2) touches this Farm.
	Territory.PlaceTile(FHex(0, 1), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
	const FHex Mountain(0, 2);
	const FTileSpec Mine = MakeModifiersTile(TEXT("Mine"));
	const FTileSpec Library = MakeModifiersTile(TEXT("Library"), ETileCategory::Building);
	FRuleModifiers DevelopmentsOnMountains;
	DevelopmentsOnMountains.TerrainExceptions.Add({ ETileCategory::Development, ETerrain::Mountain });
	FRuleModifiers DevelopmentsOnHills;
	DevelopmentsOnHills.TerrainExceptions.Add({ ETileCategory::Development, ETerrain::Hills });

	TestEqual(TEXT("By default a Development may not go on a Mountain"),
		CheckBuildPlacement(Territory, Mountain, Mine, 3, FRuleModifiers(), DoE::Test::NoTileSpec), EActionRejection::TerrainNotAllowed);
	TestEqual(TEXT("The exception lets a Development go on a Mountain"),
		CheckBuildPlacement(Territory, Mountain, Mine, 3, DevelopmentsOnMountains, DoE::Test::NoTileSpec), EActionRejection::None);
	TestEqual(TEXT("The exception does not cover another category"),
		CheckBuildPlacement(Territory, Mountain, Library, 3, DevelopmentsOnMountains, DoE::Test::NoTileSpec), EActionRejection::TerrainNotAllowed);
	TestEqual(TEXT("An exception for another Terrain does not help"),
		CheckBuildPlacement(Territory, Mountain, Mine, 3, DevelopmentsOnHills, DoE::Test::NoTileSpec), EActionRejection::TerrainNotAllowed);

	TestTrue(TEXT("The buildable hexes include the Mountain"), FindBuildableHexes(Territory, Mine, 3, DevelopmentsOnMountains, DoE::Test::NoTileSpec).Contains(Mountain));
	TestEqual(TEXT("The die values for the Mountain follow the exception"),
		FindBuildDieValues(Territory, Mountain, Mine, DevelopmentsOnMountains, DoE::Test::NoTileSpec), TArray<int32>{ 2, 3, 4 });
	TestTrue(TEXT("Without it, no die value reaches the Mountain"), FindBuildDieValues(Territory, Mountain, Mine, FRuleModifiers(), DoE::Test::NoTileSpec).IsEmpty());
	return true;
}

#endif
