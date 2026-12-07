#include "Misc/AutomationTest.h"
#include "Rules/DoEEconomy.h"
#include "Rules/DoEScoring.h"
#include "Rules/DoETechnologies.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace DoE::Rules;

namespace
{
	FTechnologySpec MakeTechnology(FName Id, EEra Era, FName Prerequisite = NAME_None)
	{
		FTechnologySpec Spec;
		Spec.TechnologyId = Id;
		Spec.Era = Era;
		Spec.Prerequisite = Prerequisite;
		return Spec;
	}

	FTechnologySpec MakeProductionTechnology(FName Id, const FTechnologyTileCondition& Counts, const FResources& ProductionEach)
	{
		FTechnologySpec Spec = MakeTechnology(Id, EEra::Ancient);
		Spec.Effect.Set<FTileProductionBonus>(FTileProductionBonus{ Counts, ProductionEach });
		return Spec;
	}

	/** Pottery (Ancient) -> Writing (Ancient) -> Philosophy (Classical); Bronze Working (Classical) without one. */
	TArray<FTechnologySpec> MakeTechnologyTree()
	{
		return { MakeTechnology(TEXT("Pottery"), EEra::Ancient), MakeTechnology(TEXT("Writing"), EEra::Ancient, TEXT("Pottery")),
			MakeTechnology(TEXT("Philosophy"), EEra::Classical, TEXT("Writing")), MakeTechnology(TEXT("BronzeWorking"), EEra::Classical) };
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEScienceThresholdsTest, "DynastyOfEras.Rules.Technologies.CountsScienceThresholdsReached",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEScienceThresholdsTest::RunTest(const FString& Parameters)
{
	// The thresholds are 3, 6, 10, 15, ...
	TestEqual(TEXT("Science that reaches no threshold counts none"), CountScienceThresholdsReached(0, 2), 0);
	TestEqual(TEXT("Reaching a threshold exactly counts it"), CountScienceThresholdsReached(2, 3), 1);
	TestEqual(TEXT("A threshold already reached before does not count again"), CountScienceThresholdsReached(3, 5), 0);
	TestEqual(TEXT("Going past two thresholds at once counts both"), CountScienceThresholdsReached(5, 10), 2);
	TestEqual(TEXT("No change counts none"), CountScienceThresholdsReached(6, 6), 0);
	TestEqual(TEXT("Science that falls counts none"), CountScienceThresholdsReached(10, 4), 0);
	TestEqual(TEXT("Past the last threshold there are no more"), CountScienceThresholdsReached(1000, 2000), 0);
	TestEqual(TEXT("From nothing to past the last, every threshold counts"), CountScienceThresholdsReached(0, 1000),
		static_cast<int32>(UE_ARRAY_COUNT(ScienceThresholds)));

	TestEqual(TEXT("With no Science, the first threshold is 3 away"), ScienceToNextThreshold(0), TOptional<int32>(3));
	TestEqual(TEXT("On a threshold, the next is what counts"), ScienceToNextThreshold(3), TOptional<int32>(3));
	TestEqual(TEXT("Between two, the next is what is left to it"), ScienceToNextThreshold(8), TOptional<int32>(2));
	TestFalse(TEXT("Past the last threshold there is no next"), ScienceToNextThreshold(1000).IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyChoiceRulesTest, "DynastyOfEras.Rules.Technologies.ChoiceNeedsEraAndPrerequisite",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyChoiceRulesTest::RunTest(const FString& Parameters)
{
	const TArray<FTechnologySpec> Tree = MakeTechnologyTree();
	const TArray<FName> None;
	const TArray<FName> LearnedPottery = { TEXT("Pottery") };

	TestEqual(TEXT("A Technology of the current Era without a prerequisite can be learned"),
		CheckTechnologyChoice(TEXT("Pottery"), Tree, None, EEra::Ancient), EActionRejection::None);
	TestEqual(TEXT("Not one of the game's"), CheckTechnologyChoice(TEXT("Gunpowder"), Tree, None, EEra::Ancient),
		EActionRejection::UnknownTechnology);
	TestEqual(TEXT("None names no Technology"), CheckTechnologyChoice(NAME_None, Tree, None, EEra::Ancient), EActionRejection::UnknownTechnology);
	TestEqual(TEXT("Not twice"), CheckTechnologyChoice(TEXT("Pottery"), Tree, LearnedPottery, EEra::Ancient),
		EActionRejection::TechnologyAlreadyLearned);
	TestEqual(TEXT("Not one of a later Era"), CheckTechnologyChoice(TEXT("BronzeWorking"), Tree, None, EEra::Ancient),
		EActionRejection::TechnologyOfLaterEra);
	TestEqual(TEXT("Not before its prerequisite"), CheckTechnologyChoice(TEXT("Writing"), Tree, None, EEra::Ancient),
		EActionRejection::TechnologyPrerequisiteNotLearned);
	TestEqual(TEXT("After its prerequisite"), CheckTechnologyChoice(TEXT("Writing"), Tree, LearnedPottery, EEra::Ancient), EActionRejection::None);
	TestEqual(TEXT("One of an earlier Era still can be learned"), CheckTechnologyChoice(TEXT("Pottery"), Tree, None, EEra::Medieval),
		EActionRejection::None);

	TestEqual(TEXT("Choosable at the start: Pottery only"), FindChoosableTechnologies(Tree, None, EEra::Ancient), TArray<FName>{ TEXT("Pottery") });
	TestEqual(TEXT("In the Classical Era with Pottery learned: Writing and Bronze Working, in the game's order"),
		FindChoosableTechnologies(Tree, LearnedPottery, EEra::Classical), TArray<FName>{ TEXT("Writing"), TEXT("BronzeWorking") });
	const TArray<FName> All = { TEXT("Pottery"), TEXT("Writing"), TEXT("Philosophy"), TEXT("BronzeWorking") };
	TestTrue(TEXT("With all learned, nothing is left"), FindChoosableTechnologies(Tree, All, EEra::Industrial).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologiesProblemTest, "DynastyOfEras.Rules.Technologies.FindsInvalidTechnologies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologiesProblemTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("A valid tree has no problem"), FindTechnologiesProblem(MakeTechnologyTree()).IsEmpty());
	TestTrue(TEXT("No Technologies is no problem"), FindTechnologiesProblem({}).IsEmpty());

	TArray<FTechnologySpec> Missing = MakeTechnologyTree();
	Missing.Add(MakeTechnology(TEXT("Astronomy"), EEra::Classical, TEXT("Mathematics")));
	TestFalse(TEXT("A prerequisite that is not one of the game's is a problem"), FindTechnologiesProblem(Missing).IsEmpty());

	TArray<FTechnologySpec> Later = MakeTechnologyTree();
	Later.Add(MakeTechnology(TEXT("Masonry"), EEra::Ancient, TEXT("BronzeWorking")));
	TestFalse(TEXT("A prerequisite of a later Era is a problem"), FindTechnologiesProblem(Later).IsEmpty());

	TArray<FTechnologySpec> Circle = { MakeTechnology(TEXT("A"), EEra::Ancient, TEXT("C")), MakeTechnology(TEXT("B"), EEra::Ancient, TEXT("A")),
		MakeTechnology(TEXT("C"), EEra::Ancient, TEXT("B")) };
	TestFalse(TEXT("Prerequisites in a circle are a problem"), FindTechnologiesProblem(Circle).IsEmpty());
	TestFalse(TEXT("Its own prerequisite is a circle"), FindTechnologiesProblem({ MakeTechnology(TEXT("A"), EEra::Ancient, TEXT("A")) }).IsEmpty());

	TArray<FTechnologySpec> Twice = MakeTechnologyTree();
	Twice.Add(MakeTechnology(TEXT("Pottery"), EEra::Classical));
	TestFalse(TEXT("Two with the same id are a problem"), FindTechnologiesProblem(Twice).IsEmpty());
	TestFalse(TEXT("A Technology without an id is a problem"), FindTechnologiesProblem({ MakeTechnology(NAME_None, EEra::Ancient) }).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyProductionTest, "DynastyOfEras.Rules.Technologies.ProductionPerMatchingTile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyProductionTest::RunTest(const FString& Parameters)
{
	// A Plains Territory with a River row (R = 1).
	FTerritoryMap Map;
	for (int32 Q = -3; Q <= 3; ++Q)
	{
		for (int32 R = -3; R <= 3; ++R)
		{
			if (FMath::Abs(Q + R) <= 3)
			{
				Map.Terrain.Add(FHex(Q, R), R == 1 ? ETerrain::River : ETerrain::Plains);
			}
		}
	}
	FTerritory Territory = FTerritory::CreateInitial(Map).GetValue();
	TMap<FName, FTileSpec> Specs;
	auto AddSpec = [&Specs](FName Id, ETileCategory Category, TArray<FName> Traits = {})
	{
		FTileSpec Spec;
		Spec.TileId = Id;
		Spec.Category = Category;
		Spec.AllowedTerrain = { ETerrain::Plains, ETerrain::River };
		Spec.Traits = MoveTemp(Traits);
		Specs.Add(Id, Spec);
	};
	AddSpec(TEXT("Farm"), ETileCategory::Development);
	AddSpec(TEXT("Temple"), ETileCategory::Building, { TEXT("Tile.Trait.Faith") });
	auto Lookup = [&Specs](FName Id) -> TOptional<FTileSpec>
	{
		const FTileSpec* Found = Specs.Find(Id);
		return Found ? *Found : TOptional<FTileSpec>();
	};
	Territory.PlaceTile(FHex(1, 0), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 1));
	Territory.PlaceTile(FHex(0, 1), FPlacedTile(TEXT("Farm"), ETileCategory::Development, 1));
	Territory.PlaceTile(FHex(-1, 1), FPlacedTile(TEXT("Temple"), ETileCategory::Building, 1));

	TestTrue(TEXT("Without Technologies, Farms without Production produce nothing"), TerritoryProduction(Territory, Lookup) == FResources());

	const TArray<FTechnologySpec> Technologies = {
		MakeProductionTechnology(TEXT("Irrigation"), FTechnologyTileCondition(TInPlaceType<ETerrain>(), ETerrain::River), FResources{ 0, 1, 0, 0 }),
		MakeProductionTechnology(TEXT("Agriculture"), FTechnologyTileCondition(TInPlaceType<ETileCategory>(), ETileCategory::Development),
			FResources{ 0, 0, 2, 0 }),
		MakeProductionTechnology(TEXT("Priesthood"), FTechnologyTileCondition(TInPlaceType<FTileTrait>(), FTileTrait{ TEXT("Tile.Trait.Faith") }),
			FResources{ 1, 0, 0, 0 }) };

	FRuleModifiers Irrigation;
	AddTechnologyRuleModifiers(Irrigation, Technologies, { TEXT("Irrigation") });
	TestTrue(TEXT("Per tile on River: the Farm and the Temple there"), TerritoryProduction(Territory, Lookup, Irrigation) == FResources{ 0, 2, 0, 0 });

	FRuleModifiers All;
	AddTechnologyRuleModifiers(All, Technologies, { TEXT("Irrigation"), TEXT("Agriculture"), TEXT("Priesthood"), TEXT("NotATechnology") });
	TestTrue(TEXT("Each learned Technology adds its own, per matching tile"),
		TerritoryProduction(Territory, Lookup, All) == FResources{ 1, 2, 4, 0 });

	FRuleModifiers Unlearned;
	AddTechnologyRuleModifiers(Unlearned, Technologies, {});
	TestTrue(TEXT("Technologies not learned change nothing"), Unlearned.TileProductionBonuses.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyBonusSkipsCapitalTest, "DynastyOfEras.Rules.Technologies.PerTileBonusesSkipTheCapital",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyBonusSkipsCapitalTest::RunTest(const FString& Parameters)
{
	// An all-Plains Territory with only the Capital, whose tile id has no tile spec, as in a real game.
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
	const FTerritory Territory = FTerritory::CreateInitial(Map).GetValue();
	auto NoSpecs = [](FName) { return TOptional<FTileSpec>(); };

	FRuleModifiers Modifiers;
	Modifiers.TileProductionBonuses.Add(FTileProductionBonus{ FTechnologyTileCondition(TInPlaceType<ETerrain>(), ETerrain::Plains), FResources{ 1, 1, 1, 1 } });
	Modifiers.TileProductionBonuses.Add(
		FTileProductionBonus{ FTechnologyTileCondition(TInPlaceType<ETileCategory>(), ETileCategory::Settlement), FResources{ 1, 0, 0, 0 } });
	for (const ETerritoryStat Stat : { ETerritoryStat::Culture, ETerritoryStat::Science, ETerritoryStat::Military })
	{
		Modifiers.TileValueBonuses.Add(FTileValueBonus{ FTechnologyTileCondition(TInPlaceType<ETerrain>(), ETerrain::Plains), Stat, 2 });
		Modifiers.TileValueBonuses.Add(FTileValueBonus{ FTechnologyTileCondition(TInPlaceType<ETileCategory>(), ETileCategory::Settlement), Stat, 2 });
	}

	TestTrue(TEXT("The Capital on Plains, a Settlement, produces nothing extra"), TerritoryProduction(Territory, NoSpecs, Modifiers) == FResources());
	TestEqual(TEXT("Nor adds Culture"), TerritoryCulture(Territory, NoSpecs, Modifiers), 0);
	TestEqual(TEXT("Nor Science"), TerritoryScience(Territory, NoSpecs, Modifiers), 0);
	TestEqual(TEXT("Nor Military"), TerritoryMilitary(Territory, NoSpecs, Modifiers), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEShipStorehouseSectorsTest, "DynastyOfEras.Rules.Technologies.ShipTakesTheSectorsAfterTheChosenOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEShipStorehouseSectorsTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Normally only the chosen Sector"), ShipStorehouseSectors(3, 0), TArray<int32>{ 3 });
	TestEqual(TEXT("One more: the next"), ShipStorehouseSectors(3, 1), TArray<int32>({ 3, 4 }));
	TestEqual(TEXT("6 wraps to 1"), ShipStorehouseSectors(6, 2), TArray<int32>({ 6, 1, 2 }));
	TestEqual(TEXT("Each Sector at most once"), ShipStorehouseSectors(2, 10), TArray<int32>({ 2, 3, 4, 5, 6, 1 }));
	TestTrue(TEXT("No Sector for an invalid one"), ShipStorehouseSectors(0, 1).IsEmpty());
	return true;
}

#endif
