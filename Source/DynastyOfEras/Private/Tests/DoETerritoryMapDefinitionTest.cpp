#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Data/DoETerritoryMapDefinition.h"
#include "UObject/Package.h"

using DoE::Rules::ETerrain;
using DoE::Rules::FHex;
using DoE::Rules::FTerritory;
using DoE::Rules::FTerritoryMap;

namespace
{
	/** A radius-3 map asset: every hex Plains except (1,0) River and (-2,1) Coast. */
	UDoETerritoryMapDefinition* MakeMapAsset()
	{
		UDoETerritoryMapDefinition* Map = NewObject<UDoETerritoryMapDefinition>(GetTransientPackage());
		for (int32 Q = -3; Q <= 3; ++Q)
		{
			for (int32 R = -3; R <= 3; ++R)
			{
				if (FMath::Abs(Q + R) <= 3)
				{
					EDoETerrain Terrain = EDoETerrain::Plains;
					if (Q == 1 && R == 0)
					{
						Terrain = EDoETerrain::River;
					}
					else if (Q == -2 && R == 1)
					{
						Terrain = EDoETerrain::Coast;
					}
					Map->Hexes.Add({ Q, R, Terrain });
				}
			}
		}
		return Map;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETerritoryMapDefinitionCreatesTerritoryTest, "DynastyOfEras.Data.TerritoryMapDefinition.CreatesTerritory",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETerritoryMapDefinitionCreatesTerritoryTest::RunTest(const FString& Parameters)
{
	const TOptional<FTerritoryMap> Map = MakeMapAsset()->ToTerritoryMap();
	if (!TestTrue(TEXT("A full map asset converts"), Map.IsSet()))
	{
		return false;
	}

	const TOptional<FTerritory> Territory = FTerritory::CreateInitial(Map.GetValue());
	if (!TestTrue(TEXT("The converted map creates a Territory"), Territory.IsSet()))
	{
		return false;
	}
	TestEqual(TEXT("River terrain comes from the asset"), Territory->GetTerrain(FHex(1, 0)), TOptional<ETerrain>(ETerrain::River));
	TestEqual(TEXT("Coast terrain comes from the asset"), Territory->GetTerrain(FHex(-2, 1)), TOptional<ETerrain>(ETerrain::Coast));
	TestEqual(TEXT("Other hexes are Plains"), Territory->GetTerrain(FHex(0, -3)), TOptional<ETerrain>(ETerrain::Plains));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETerritoryMapDefinitionRejectsDuplicateTest, "DynastyOfEras.Data.TerritoryMapDefinition.RejectsDuplicateHex",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETerritoryMapDefinitionRejectsDuplicateTest::RunTest(const FString& Parameters)
{
	// Replace one hex with a second entry for another: still 37 entries, but (0,3) is missing and (1,0) appears twice.
	UDoETerritoryMapDefinition* Asset = MakeMapAsset();
	FDoEMapHex* Last = Asset->Hexes.FindByPredicate([](const FDoEMapHex& Hex) { return Hex.Q == 0 && Hex.R == 3; });
	Last->Q = 1;
	Last->R = 0;
	Last->Terrain = EDoETerrain::Hills;

	TestFalse(TEXT("A map asset naming a hex twice does not convert"), Asset->ToTerritoryMap().IsSet());
	return true;
}

#endif
