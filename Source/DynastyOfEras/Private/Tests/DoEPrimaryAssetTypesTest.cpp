#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Data/DoEBarbarianDefinition.h"
#include "Data/DoEEraDefinition.h"
#include "Data/DoEGameRulesDefinition.h"
#include "Data/DoELeaderDefinition.h"
#include "Data/DoEPlayerColorsDefinition.h"
#include "Data/DoEScoringDefinition.h"
#include "Data/DoETechnologyDefinition.h"
#include "Data/DoETerritoryMapDefinition.h"
#include "Data/DoETileDefinition.h"
#include "Data/DoEWareDefinition.h"
#include "Engine/AssetManagerSettings.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPrimaryAssetTypesTest, "DynastyOfEras.Data.PrimaryAssetTypes.Registered",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPrimaryAssetTypesTest::RunTest(const FString& Parameters)
{
	struct FCase
	{
		const TCHAR* Type;
		UClass* Class;
	};
	const FCase Cases[] = {
		{ TEXT("TileDefinition"), UDoETileDefinition::StaticClass() },
		{ TEXT("EraDefinition"), UDoEEraDefinition::StaticClass() },
		{ TEXT("TerritoryMapDefinition"), UDoETerritoryMapDefinition::StaticClass() },
		{ TEXT("LeaderDefinition"), UDoELeaderDefinition::StaticClass() },
		{ TEXT("ScoringDefinition"), UDoEScoringDefinition::StaticClass() },
		{ TEXT("GameRulesDefinition"), UDoEGameRulesDefinition::StaticClass() },
		{ TEXT("PlayerColors"), UDoEPlayerColorsDefinition::StaticClass() },
		{ TEXT("WareDefinition"), UDoEWareDefinition::StaticClass() },
		{ TEXT("BarbarianDefinition"), UDoEBarbarianDefinition::StaticClass() },
		{ TEXT("TechnologyDefinition"), UDoETechnologyDefinition::StaticClass() },
	};

	const UAssetManagerSettings* Settings = GetDefault<UAssetManagerSettings>();
	for (const FCase& Case : Cases)
	{
		const FPrimaryAssetType Type(Case.Type);

		const FPrimaryAssetTypeInfo* Info = Settings->PrimaryAssetTypesToScan.FindByPredicate(
			[&Type](const FPrimaryAssetTypeInfo& Entry) { return Entry.PrimaryAssetType == Type; });
		if (TestNotNull(FString::Printf(TEXT("%s is registered with the Asset Manager"), Case.Type), Info))
		{
			TestEqual(FString::Printf(TEXT("%s scans for its class"), Case.Type), Info->GetAssetBaseClass().ToSoftObjectPath(),
				FSoftObjectPath(Case.Class));
			TestTrue(FString::Printf(TEXT("%s has a directory to scan"), Case.Type), Info->GetDirectories().Num() > 0);
		}

		const FName AssetName(FString::Printf(TEXT("Sample%s"), Case.Type));
		const UPrimaryDataAsset* Asset = NewObject<UPrimaryDataAsset>(GetTransientPackage(), Case.Class, AssetName);
		TestEqual(FString::Printf(TEXT("A %s asset reports its type"), Case.Type), Asset->GetPrimaryAssetId(),
			FPrimaryAssetId(Type, AssetName));
		TestFalse(FString::Printf(TEXT("The %s class default object is not an asset"), Case.Type),
			Case.Class->GetDefaultObject<UPrimaryDataAsset>()->GetPrimaryAssetId().IsValid());
	}
	return true;
}

#endif
