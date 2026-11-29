#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Data/DoETileDefinition.h"
#include "GAS/DoEGameplayTags.h"
#include "UObject/Package.h"

using DoE::Rules::ETerrain;
using DoE::Rules::ETileCategory;
using DoE::Rules::FAdjacencyBonus;
using DoE::Rules::FResources;
using DoE::Rules::FTileSpec;
using DoE::Rules::FTileTypeRef;

namespace
{
	FDoEAdjacencyBonus TileBonus(UDoETileDefinition* Neighbor, int32 VictoryPointsEach)
	{
		FDoEAdjacencyBonus Bonus;
		Bonus.NeighborKind = EDoEAdjacencyNeighbor::Tile;
		Bonus.NeighborTile = Neighbor;
		Bonus.VictoryPointsEach = VictoryPointsEach;
		return Bonus;
	}
}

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
	UDoETileDefinition* Colosseum = NewObject<UDoETileDefinition>(GetTransientPackage(), TEXT("Colosseum"));
	Library->AdjacencyBonuses = { NextToRiver, NextToWonder, TileBonus(Colosseum, 3) };

	const TOptional<FTileSpec> Converted = Library->ToTileSpec();
	if (!TestTrue(TEXT("A complete tile asset converts"), Converted.IsSet()))
	{
		return false;
	}
	const FTileSpec& Spec = Converted.GetValue();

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

	if (TestEqual(TEXT("All three Adjacency Bonuses are carried"), Spec.AdjacencyBonuses.Num(), 3))
	{
		const FAdjacencyBonus& River = Spec.AdjacencyBonuses[0];
		if (TestTrue(TEXT("The first bonus counts Terrain"), River.Neighbor.IsType<ETerrain>()))
		{
			TestEqual(TEXT("The first bonus counts River"), River.Neighbor.Get<ETerrain>(), ETerrain::River);
		}
		TestEqual(TEXT("The first bonus is 1 each"), River.VictoryPointsEach, 1);

		const FAdjacencyBonus& Wonder = Spec.AdjacencyBonuses[1];
		if (TestTrue(TEXT("The second bonus counts a tile category"), Wonder.Neighbor.IsType<ETileCategory>()))
		{
			TestEqual(TEXT("The second bonus counts Wonders"), Wonder.Neighbor.Get<ETileCategory>(), ETileCategory::Wonder);
		}
		TestEqual(TEXT("The second bonus is 2 each"), Wonder.VictoryPointsEach, 2);

		const FAdjacencyBonus& NextToColosseum = Spec.AdjacencyBonuses[2];
		if (TestTrue(TEXT("The third bonus counts one tile type"), NextToColosseum.Neighbor.IsType<FTileTypeRef>()))
		{
			TestEqual(TEXT("The third bonus counts the Colosseum by tile id"),
				NextToColosseum.Neighbor.Get<FTileTypeRef>().TileId, FName(TEXT("Colosseum")));
		}
		TestEqual(TEXT("The third bonus is 3 each"), NextToColosseum.VictoryPointsEach, 3);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETileDefinitionRejectsBonusWithoutTileTest, "DynastyOfEras.Data.TileDefinition.RejectsBonusWithoutTile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETileDefinitionRejectsBonusWithoutTileTest::RunTest(const FString& Parameters)
{
	UDoETileDefinition* Tile = NewObject<UDoETileDefinition>(GetTransientPackage());
	Tile->AdjacencyBonuses = { TileBonus(nullptr, 2) };
	TestFalse(TEXT("A tile-type Adjacency Bonus that names no tile is rejected"), Tile->ToTileSpec().IsSet());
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
		TestEqual(FString::Printf(TEXT("%s converts to the rule-core category"), *Name), Tile->ToTileSpec()->Category, Case.Rules);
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
