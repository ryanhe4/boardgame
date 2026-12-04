#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Data/DoETechnologyDefinition.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyDefinitionTest, "DynastyOfEras.Data.TechnologyDefinition.ToTechnologySpec",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyDefinitionTest::RunTest(const FString& Parameters)
{
	using namespace DoE::Rules;
	UDoETechnologyDefinition* Pottery = NewObject<UDoETechnologyDefinition>(GetTransientPackage(), TEXT("TestPottery"));
	Pottery->Effect.Condition = EDoETechnologyCondition::TileCategory;
	Pottery->Effect.ConditionCategory = EDoETileCategory::Development;
	Pottery->Effect.Production.Food = 1;
	UDoETechnologyDefinition* Irrigation = NewObject<UDoETechnologyDefinition>(GetTransientPackage(), TEXT("TestIrrigation"));
	Irrigation->Era = EDoEEra::Classical;
	Irrigation->Prerequisite = Pottery;
	Irrigation->Effect.Condition = EDoETechnologyCondition::Terrain;
	Irrigation->Effect.ConditionTerrain = EDoETerrain::River;
	Irrigation->Effect.Production.Materials = 2;

	const TOptional<FTechnologySpec> PotterySpec = Pottery->ToTechnologySpec();
	if (!TestTrue(TEXT("A Production effect with an amount is valid"), PotterySpec.IsSet()))
	{
		return false;
	}
	TestEqual(TEXT("Its id is the asset's name"), PotterySpec->TechnologyId, FName(TEXT("TestPottery")));
	TestTrue(TEXT("Without a prerequisite"), PotterySpec->Prerequisite.IsNone());
	TestTrue(TEXT("Of the Ancient Era"), PotterySpec->Era == EEra::Ancient);
	const FTileProductionBonus* PotteryBonus = PotterySpec->Effect.TryGet<FTileProductionBonus>();
	if (TestNotNull(TEXT("A Production effect"), PotteryBonus))
	{
		const ETileCategory* Category = PotteryBonus->Counts.TryGet<ETileCategory>();
		TestTrue(TEXT("Counting Developments"), Category && *Category == ETileCategory::Development);
		TestTrue(TEXT("One Food each"), PotteryBonus->ProductionEach == FResources{ 0, 1, 0, 0 });
	}

	const TOptional<FTechnologySpec> IrrigationSpec = Irrigation->ToTechnologySpec();
	if (TestTrue(TEXT("A Terrain condition is valid"), IrrigationSpec.IsSet()))
	{
		TestEqual(TEXT("Its prerequisite by id"), IrrigationSpec->Prerequisite, FName(TEXT("TestPottery")));
		TestTrue(TEXT("Of the Classical Era"), IrrigationSpec->Era == EEra::Classical);
		const ETerrain* Terrain = IrrigationSpec->Effect.Get<FTileProductionBonus>().Counts.TryGet<ETerrain>();
		TestTrue(TEXT("Counting River tiles"), Terrain && *Terrain == ETerrain::River);
	}

	UDoETechnologyDefinition* Nothing = NewObject<UDoETechnologyDefinition>(GetTransientPackage(), TEXT("TestNothing"));
	TestFalse(TEXT("A Production of nothing is invalid"), Nothing->ToTechnologySpec().IsSet());
	Nothing->Effect.Production.Gold = 1;
	Nothing->Effect.Condition = EDoETechnologyCondition::Trait;
	TestFalse(TEXT("A Trait condition naming no Trait is invalid"), Nothing->ToTechnologySpec().IsSet());
	return true;
}

#endif
