#include "Misc/AutomationTest.h"
#include "Rules/DoEActions.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace DoE::Rules;

namespace
{
	/** A radius-3 Plains Territory with the Capital, a Farm (Development, 3) at (1, 0) and a Library (Building, 2) at (-1, 0). */
	FTerritory MakeInspireTerritory()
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
		FTerritory Territory = FTerritory::CreateInitial(Map).GetValue();
		Territory.PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 3));
		Territory.PlaceTile(FHex(-1, 0), FPlacedTile(TEXT("Library"), ETileCategory::Building, 2));
		return Territory;
	}

	FTileSpec MakeGreatPerson(FName TileId, TArray<ETileCategory> UpgradableCategories)
	{
		FTileSpec Spec;
		Spec.TileId = TileId;
		Spec.Category = ETileCategory::GreatPerson;
		Spec.UpgradableCategories = MoveTemp(UpgradableCategories);
		return Spec;
	}

	const FHex InspireRulesFarmHex(1, 0);
	const FHex InspireRulesLibraryHex(-1, 0);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEInspireAllowsTest, "DynastyOfEras.Rules.Actions.Inspire.UpgradesMatchingDevelopmentOrBuilding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEInspireAllowsTest::RunTest(const FString& Parameters)
{
	const FTerritory Territory = MakeInspireTerritory();
	const FTileSpec Scientist = MakeGreatPerson(TEXT("Scientist"), { ETileCategory::Development });
	const FTileSpec Architect = MakeGreatPerson(TEXT("Architect"), { ETileCategory::Building });
	const TArray<FName> Held = { TEXT("Scientist"), TEXT("Architect") };

	TestEqual(TEXT("A Development-upgrading Great Person may upgrade a Development"), CheckInspire(Territory, InspireRulesFarmHex, Scientist, Held),
		EActionRejection::None);
	TestEqual(TEXT("A Building-upgrading Great Person may upgrade a Building"), CheckInspire(Territory, InspireRulesLibraryHex, Architect, Held),
		EActionRejection::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEInspireRejectsTest, "DynastyOfEras.Rules.Actions.Inspire.RejectsWithReason",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEInspireRejectsTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = MakeInspireTerritory();
	Territory.PlaceTile(FHex(3, 0), FPlacedTile(TEXT("Town"), ETileCategory::Settlement, 4));
	Territory.PlaceTile(FHex(0, 1), FPlacedTile(TEXT("Pyramids"), ETileCategory::Wonder, 1));
	const FTileSpec Scientist = MakeGreatPerson(TEXT("Scientist"), { ETileCategory::Development });
	const FTileSpec Any = MakeGreatPerson(TEXT("Polymath"), { ETileCategory::Development, ETileCategory::Building });
	const TArray<FName> Held = { TEXT("Scientist"), TEXT("Polymath") };

	TestEqual(TEXT("Without that Great Person, Inspire is refused"), CheckInspire(Territory, InspireRulesFarmHex, Scientist, { TEXT("Polymath") }),
		EActionRejection::NoGreatPerson);
	TestEqual(TEXT("With no Great Person at all, Inspire is refused"), CheckInspire(Territory, InspireRulesFarmHex, Scientist, {}),
		EActionRejection::NoGreatPerson);
	TestEqual(TEXT("A hex off the Territory is refused"), CheckInspire(Territory, FHex(4, 0), Any, Held), EActionRejection::HexOffTerritory);
	TestEqual(TEXT("An empty hex is refused"), CheckInspire(Territory, FHex(2, 0), Any, Held), EActionRejection::NoTileOnHex);
	TestEqual(TEXT("The Capital cannot be upgraded"), CheckInspire(Territory, FHex(0, 0), Any, Held), EActionRejection::TileNotUpgradable);
	TestEqual(TEXT("A Settlement cannot be upgraded"), CheckInspire(Territory, FHex(3, 0), Any, Held), EActionRejection::TileNotUpgradable);
	TestEqual(TEXT("A Wonder cannot be upgraded"), CheckInspire(Territory, FHex(0, 1), Any, Held), EActionRejection::TileNotUpgradable);
	TestEqual(TEXT("A Building is outside a Development-only Great Person's categories"), CheckInspire(Territory, InspireRulesLibraryHex, Scientist, Held),
		EActionRejection::UpgradeCategoryMismatch);

	Territory.UpgradeTile(InspireRulesFarmHex);
	TestEqual(TEXT("An upgraded tile cannot be upgraded again"), CheckInspire(Territory, InspireRulesFarmHex, Any, Held), EActionRejection::AlreadyUpgraded);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEInspireApplyTest, "DynastyOfEras.Rules.Actions.Inspire.ApplyUpgradesAndSpendsOneGreatPerson",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEInspireApplyTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = MakeInspireTerritory();
	TArray<FName> Held = { TEXT("Scientist"), TEXT("Architect"), TEXT("Scientist") };

	TestFalse(TEXT("A newly Built tile is not upgraded"), Territory.GetTile(InspireRulesFarmHex)->bUpgraded);
	ApplyInspire(Territory, InspireRulesFarmHex, TEXT("Scientist"), Held);

	const FPlacedTile& Farm = *Territory.GetTile(InspireRulesFarmHex);
	TestTrue(TEXT("The tile is upgraded"), Farm.bUpgraded);
	TestEqual(TEXT("Its Tile Value stays"), Farm.TileValue.Get(0), 3);
	TestEqual(TEXT("Its category stays"), Farm.Category, ETileCategory::Development);
	TestEqual(TEXT("One copy of the Great Person is spent, the rest stay"), Held.Num(), 2);
	TestEqual(TEXT("The other copy of the Great Person stays"), Held.FilterByPredicate([](FName Id) { return Id == TEXT("Scientist"); }).Num(), 1);
	TestFalse(TEXT("The Library is untouched"), Territory.GetTile(InspireRulesLibraryHex)->bUpgraded);

	TestFalse(TEXT("Upgrading an upgraded tile changes nothing"), Territory.UpgradeTile(InspireRulesFarmHex));
	TestFalse(TEXT("An empty hex cannot be upgraded"), Territory.UpgradeTile(FHex(2, 0)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEInspireQueryTest, "DynastyOfEras.Rules.Actions.Inspire.QueryUpgradableHexes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEInspireQueryTest::RunTest(const FString& Parameters)
{
	FTerritory Territory = MakeInspireTerritory();
	Territory.PlaceTile(FHex(2, 0), FPlacedTile(TEXT("Mine"), ETileCategory::Development, 4));
	Territory.UpgradeTile(FHex(2, 0));
	const FTileSpec Scientist = MakeGreatPerson(TEXT("Scientist"), { ETileCategory::Development });
	const FTileSpec Polymath = MakeGreatPerson(TEXT("Polymath"), { ETileCategory::Development, ETileCategory::Building });

	TestTrue(TEXT("A Scientist can upgrade only the Farm (the Mine is already upgraded)"),
		FindUpgradableHexes(Territory, Scientist) == TArray<FHex>{ InspireRulesFarmHex });
	TArray<FHex> ForPolymath = FindUpgradableHexes(Territory, Polymath);
	TestEqual(TEXT("A Polymath can upgrade the Farm and the Library"), ForPolymath.Num(), 2);
	TestTrue(TEXT("A Polymath can upgrade the Farm"), ForPolymath.Contains(InspireRulesFarmHex));
	TestTrue(TEXT("A Polymath can upgrade the Library"), ForPolymath.Contains(InspireRulesLibraryHex));

	// The query agrees with CheckInspire on every hex, for a Player who holds the Great Person.
	for (int32 Q = -FTerritory::Radius; Q <= FTerritory::Radius; ++Q)
	{
		for (int32 R = -FTerritory::Radius; R <= FTerritory::Radius; ++R)
		{
			const FHex Hex(Q, R);
			const bool bAllowed = CheckInspire(Territory, Hex, Polymath, { Polymath.TileId }) == EActionRejection::None;
			TestEqual(FString::Printf(TEXT("Query matches the rules at (%d, %d)"), Q, R), ForPolymath.Contains(Hex), bAllowed);
		}
	}
	return true;
}

#endif
