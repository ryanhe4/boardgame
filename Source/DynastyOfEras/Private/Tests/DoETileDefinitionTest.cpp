#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Data/DoETileDefinition.h"
#include "GAS/DoEGameplayTags.h"
#include "UObject/Package.h"

using namespace DoE::Rules;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETileDefinitionToSpecTest, "DynastyOfEras.Data.TileDefinition.ToTileSpec",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETileDefinitionToSpecTest::RunTest(const FString& Parameters)
{
	UDoETileDefinition* Library = NewObject<UDoETileDefinition>(GetTransientPackage(), TEXT("Library"));
	Library->Category = EDoETileCategory::Building;
	Library->AllowedTerrain = { EDoETerrain::Plains, EDoETerrain::River };
	Library->BaseVictoryPoints = 3;
	Library->Cost.Gold = 4;
	Library->Cost.Materials = 2;
	Library->Production.Luxuries = 1;
	Library->Culture = 1;
	Library->Science = 2;

	FDoEAdjacencyBonus NextToRiver;
	NextToRiver.NeighborKind = EDoEAdjacencyNeighbor::Terrain;
	NextToRiver.NeighborTerrain = EDoETerrain::River;
	NextToRiver.VictoryPointsEach = 1;
	FDoEAdjacencyBonus NextToWonder;
	NextToWonder.NeighborKind = EDoEAdjacencyNeighbor::TileCategory;
	NextToWonder.NeighborCategory = EDoETileCategory::Wonder;
	NextToWonder.VictoryPointsEach = 2;
	Library->AdjacencyBonuses = { NextToRiver, NextToWonder };

	const FTileSpec Spec = Library->ToTileSpec();

	TestEqual(TEXT("The tile id is the asset name"), Spec.TileId, FName(TEXT("Library")));
	TestEqual(TEXT("Category is carried"), Spec.Category, ETileCategory::Building);
	TestTrue(TEXT("Plains is allowed"), Spec.AllowsTerrain(ETerrain::Plains));
	TestTrue(TEXT("River is allowed"), Spec.AllowsTerrain(ETerrain::River));
	TestFalse(TEXT("Hills is not allowed"), Spec.AllowsTerrain(ETerrain::Hills));
	TestFalse(TEXT("Mountain is not allowed"), Spec.AllowsTerrain(ETerrain::Mountain));
	TestEqual(TEXT("Base Victory Points are carried"), Spec.BaseVictoryPoints, 3);
	TestTrue(TEXT("Cost is carried"), Spec.Cost == FResources{ 4, 0, 2, 0 });
	TestTrue(TEXT("Production is carried"), Spec.Production == FResources{ 0, 0, 0, 1 });
	TestEqual(TEXT("Culture is carried"), Spec.Culture, 1);
	TestEqual(TEXT("Science is carried"), Spec.Science, 2);

	if (TestEqual(TEXT("Both Adjacency Bonuses are carried"), Spec.AdjacencyBonuses.Num(), 2))
	{
		const FAdjacencyBonus& River = Spec.AdjacencyBonuses[0];
		TestTrue(TEXT("The first bonus counts Terrain"), River.Neighbor.IsType<ETerrain>());
		if (River.Neighbor.IsType<ETerrain>())
		{
			TestEqual(TEXT("The first bonus counts River"), River.Neighbor.Get<ETerrain>(), ETerrain::River);
		}
		TestEqual(TEXT("The first bonus is 1 each"), River.VictoryPointsEach, 1);

		const FAdjacencyBonus& Wonder = Spec.AdjacencyBonuses[1];
		TestTrue(TEXT("The second bonus counts a tile category"), Wonder.Neighbor.IsType<ETileCategory>());
		if (Wonder.Neighbor.IsType<ETileCategory>())
		{
			TestEqual(TEXT("The second bonus counts Wonders"), Wonder.Neighbor.Get<ETileCategory>(), ETileCategory::Wonder);
		}
		TestEqual(TEXT("The second bonus is 2 each"), Wonder.VictoryPointsEach, 2);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETileDefinitionCategoryTest, "DynastyOfEras.Data.TileDefinition.EveryCategoryConverts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETileDefinitionCategoryTest::RunTest(const FString& Parameters)
{
	struct FCase
	{
		EDoETileCategory Asset;
		ETileCategory Rules;
		FGameplayTag Tag;
	};
	const FCase Cases[] = {
		{ EDoETileCategory::Settlement, ETileCategory::Settlement, DoE::Tags::Tile_Category_Settlement },
		{ EDoETileCategory::Development, ETileCategory::Development, DoE::Tags::Tile_Category_Development },
		{ EDoETileCategory::Building, ETileCategory::Building, DoE::Tags::Tile_Category_Building },
		{ EDoETileCategory::Wonder, ETileCategory::Wonder, DoE::Tags::Tile_Category_Wonder },
		{ EDoETileCategory::GreatPerson, ETileCategory::GreatPerson, DoE::Tags::Tile_Category_GreatPerson },
	};

	UDoETileDefinition* Tile = NewObject<UDoETileDefinition>(GetTransientPackage());
	for (const FCase& Case : Cases)
	{
		Tile->Category = Case.Asset;
		const FString Name = UEnum::GetValueAsString(Case.Asset);
		TestEqual(FString::Printf(TEXT("%s converts to the rule-core category"), *Name), Tile->ToTileSpec().Category, Case.Rules);
		TestEqual(FString::Printf(TEXT("%s has its Tile.Category tag"), *Name), Tile->GetCategoryTag(), Case.Tag);
	}

	const struct
	{
		EDoETerrain Asset;
		ETerrain Rules;
	} TerrainCases[] = {
		{ EDoETerrain::Plains, ETerrain::Plains },
		{ EDoETerrain::Hills, ETerrain::Hills },
		{ EDoETerrain::River, ETerrain::River },
		{ EDoETerrain::Coast, ETerrain::Coast },
		{ EDoETerrain::Mountain, ETerrain::Mountain },
	};
	for (const auto& Case : TerrainCases)
	{
		TestEqual(FString::Printf(TEXT("%s converts to the rule-core Terrain"), *UEnum::GetValueAsString(Case.Asset)),
			DoE::Data::ToRules(Case.Asset), Case.Rules);
	}
	return true;
}

#endif
