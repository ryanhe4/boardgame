#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Data/DoEEraDefinition.h"
#include "Data/DoETileDefinition.h"
#include "UObject/Package.h"

using DoE::Rules::EEra;
using DoE::Rules::FEraSpec;

namespace
{
	/** A valid tile type: a Development on Plains. */
	UDoETileDefinition* MakeTile(const TCHAR* Name)
	{
		UDoETileDefinition* Tile = NewObject<UDoETileDefinition>(GetTransientPackage(), Name);
		Tile->AllowedTerrain = { EDoETerrain::Plains };
		return Tile;
	}

	UDoEEraDefinition* MakeClassicalEra()
	{
		UDoEEraDefinition* Era = NewObject<UDoEEraDefinition>(GetTransientPackage());
		Era->Era = EDoEEra::Classical;
		Era->MarketTiles = {
			{ MakeTile(TEXT("Aqueduct")), 3 },
			{ MakeTile(TEXT("Colosseum")), 1 },
		};
		return Era;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEEraDefinitionToSpecTest, "DynastyOfEras.Data.EraDefinition.ToEraSpec",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEEraDefinitionToSpecTest::RunTest(const FString& Parameters)
{
	const TOptional<FEraSpec> Spec = MakeClassicalEra()->ToEraSpec();
	if (!TestTrue(TEXT("A complete Era asset converts"), Spec.IsSet()))
	{
		return false;
	}
	TestEqual(TEXT("The Era is carried"), Spec->Era, EEra::Classical);
	if (TestEqual(TEXT("Both Market entries are carried"), Spec->MarketTiles.Num(), 2))
	{
		TestEqual(TEXT("The first entry names its tile by asset name"), Spec->MarketTiles[0].TileId, FName(TEXT("Aqueduct")));
		TestEqual(TEXT("The first entry keeps its count"), Spec->MarketTiles[0].Count, 3);
		TestEqual(TEXT("The second entry names its tile by asset name"), Spec->MarketTiles[1].TileId, FName(TEXT("Colosseum")));
		TestEqual(TEXT("The second entry keeps its count"), Spec->MarketTiles[1].Count, 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEEraDefinitionEveryEraTest, "DynastyOfEras.Data.EraDefinition.EveryEraConverts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEEraDefinitionEveryEraTest::RunTest(const FString& Parameters)
{
	const struct
	{
		EDoEEra Asset;
		EEra Rules;
	} Cases[] = {
		{ EDoEEra::Ancient, EEra::Ancient },
		{ EDoEEra::Classical, EEra::Classical },
		{ EDoEEra::Medieval, EEra::Medieval },
		{ EDoEEra::Renaissance, EEra::Renaissance },
		{ EDoEEra::Industrial, EEra::Industrial },
	};
	for (const auto& Case : Cases)
	{
		TestEqual(FString::Printf(TEXT("%s converts to the rule-core Era"), *UEnum::GetValueAsString(Case.Asset)),
			DoE::Data::ToRules(Case.Asset), Case.Rules);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEEraDefinitionRejectsBadEntryTest, "DynastyOfEras.Data.EraDefinition.RejectsBadEntry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEEraDefinitionRejectsBadEntryTest::RunTest(const FString& Parameters)
{
	UDoEEraDefinition* NoTile = MakeClassicalEra();
	NoTile->MarketTiles[1].Tile = nullptr;
	TestFalse(TEXT("An entry without a tile is rejected"), NoTile->ToEraSpec().IsSet());

	UDoEEraDefinition* ZeroCount = MakeClassicalEra();
	ZeroCount->MarketTiles[0].Count = 0;
	TestFalse(TEXT("An entry with no copies is rejected"), ZeroCount->ToEraSpec().IsSet());

	UDoEEraDefinition* SameTileTwice = MakeClassicalEra();
	SameTileTwice->MarketTiles[1].Tile = SameTileTwice->MarketTiles[0].Tile;
	TestFalse(TEXT("Two entries for the same tile are rejected"), SameTileTwice->ToEraSpec().IsSet());

	UDoEEraDefinition* TwoWonders = MakeClassicalEra();
	TwoWonders->MarketTiles[1].Tile->Category = EDoETileCategory::Wonder;
	TwoWonders->MarketTiles[1].Count = 2;
	TestFalse(TEXT("More than one copy of a Wonder is rejected"), TwoWonders->ToEraSpec().IsSet());

	UDoEEraDefinition* OneWonder = MakeClassicalEra();
	OneWonder->MarketTiles[1].Tile->Category = EDoETileCategory::Wonder;
	TestTrue(TEXT("One copy of a Wonder is accepted"), OneWonder->ToEraSpec().IsSet());

	UDoEEraDefinition* GreatPerson = MakeClassicalEra();
	GreatPerson->MarketTiles[1].Tile->Category = EDoETileCategory::GreatPerson;
	TestFalse(TEXT("A Great Person in the Market is rejected"), GreatPerson->ToEraSpec().IsSet());
	return true;
}

#endif
