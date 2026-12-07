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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyEffectKindsTest, "DynastyOfEras.Data.TechnologyDefinition.EveryEffectKindConverts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyEffectKindsTest::RunTest(const FString& Parameters)
{
	using namespace DoE::Rules;
	FDoETechnologyEffect Value;
	Value.Kind = EDoETechnologyEffectKind::TileValue;
	Value.Condition = EDoETechnologyCondition::Terrain;
	Value.ConditionTerrain = EDoETerrain::Hills;
	Value.Stat = EDoETerritoryStat::Military;
	Value.Amount = 2;
	const TOptional<FTechnologyEffect> ValueRules = Value.ToRules();
	const FTileValueBonus* ValueBonus = ValueRules.IsSet() ? ValueRules->TryGet<FTileValueBonus>() : nullptr;
	if (TestNotNull(TEXT("A tile value effect converts"), ValueBonus))
	{
		TestTrue(TEXT("To Military"), ValueBonus->Stat == ETerritoryStat::Military);
		TestEqual(TEXT("2 each"), ValueBonus->AmountEach, 2);
		const ETerrain* Terrain = ValueBonus->Counts.TryGet<ETerrain>();
		TestTrue(TEXT("Counting tiles on Hills"), Terrain && *Terrain == ETerrain::Hills);
	}
	for (const EDoETerritoryStat Stat : { EDoETerritoryStat::Culture, EDoETerritoryStat::Science })
	{
		Value.Stat = Stat;
		const TOptional<FTechnologyEffect> Converted = Value.ToRules();
		const ETerritoryStat Expected = Stat == EDoETerritoryStat::Culture ? ETerritoryStat::Culture : ETerritoryStat::Science;
		TestTrue(TEXT("Every Territory total converts"), Converted.IsSet() && Converted->Get<FTileValueBonus>().Stat == Expected);
	}
	Value.Amount = 0;
	TestFalse(TEXT("A tile value of 0 is invalid"), Value.ToRules().IsSet());

	FDoETechnologyEffect Chop;
	Chop.Kind = EDoETechnologyEffectKind::ChopMaterials;
	Chop.Amount = 1;
	const TOptional<FTechnologyEffect> ChopRules = Chop.ToRules();
	TestTrue(TEXT("A Chop effect converts"), ChopRules.IsSet() && ChopRules->IsType<FChopMaterialsBonus>() && ChopRules->Get<FChopMaterialsBonus>().ExtraMaterials == 1);
	// The condition plays no part, so even an invalid one does not matter.
	Chop.Condition = EDoETechnologyCondition::Trait;
	TestTrue(TEXT("Whatever its condition"), Chop.ToRules().IsSet());

	FDoETechnologyEffect Ship;
	Ship.Kind = EDoETechnologyEffectKind::ShipStorehouseSectors;
	Ship.Amount = 1;
	const TOptional<FTechnologyEffect> ShipRules = Ship.ToRules();
	TestTrue(TEXT("A Ship effect converts"), ShipRules.IsSet() && ShipRules->IsType<FShipStorehouseSectorsBonus>() && ShipRules->Get<FShipStorehouseSectorsBonus>().ExtraSectors == 1);
	Ship.Amount = 0;
	TestFalse(TEXT("A Ship effect of 0 Sectors is invalid"), Ship.ToRules().IsSet());
	return true;
}

#endif
