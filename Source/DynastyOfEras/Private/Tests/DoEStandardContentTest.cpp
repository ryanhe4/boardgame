#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	const TCHAR* const StandardEras[] = {
		TEXT("/Game/Data/Eras/DA_Era_Ancient.DA_Era_Ancient"),
		TEXT("/Game/Data/Eras/DA_Era_Classical.DA_Era_Classical"),
		TEXT("/Game/Data/Eras/DA_Era_Medieval.DA_Era_Medieval"),
		TEXT("/Game/Data/Eras/DA_Era_Renaissance.DA_Era_Renaissance"),
		TEXT("/Game/Data/Eras/DA_Era_Industrial.DA_Era_Industrial"),
	};

	const TCHAR* const StandardGreatPeople[] = {
		TEXT("/Game/Data/GreatPeople/DA_GreatPerson_MasterBuilder.DA_GreatPerson_MasterBuilder"),
		TEXT("/Game/Data/GreatPeople/DA_GreatPerson_Scholar.DA_GreatPerson_Scholar"),
		TEXT("/Game/Data/GreatPeople/DA_GreatPerson_Polymath.DA_GreatPerson_Polymath"),
	};
}

/**
 * The shipped content (#15, docs/content/m1-draft-balance.md) stays valid while people tune it: every tile and Era
 * converts for the rule core, and four Players can play a whole game with it.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStandardContentTest, "DynastyOfEras.Content.Standard.FourPlayersPlayAWholeGame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStandardContentTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	Test.GameMode->Eras.Reset();
	for (const TCHAR* Path : StandardEras)
	{
		UDoEEraDefinition* Era = LoadObject<UDoEEraDefinition>(nullptr, Path);
		if (!TestNotNull(FString::Printf(TEXT("%s loads"), Path), Era))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("%s converts for the rule core"), Path), Era->ToEraSpec().IsSet());
		int32 NumTiles = 0;
		for (const FDoEEraMarketEntry& Entry : Era->MarketTiles)
		{
			NumTiles += Entry.Count;
			TestTrue(FString::Printf(TEXT("%s converts for the rule core"), *Entry.Tile->GetName()), Entry.Tile->ToTileSpec().IsSet());
			if (Entry.Tile->Category == EDoETileCategory::Settlement)
			{
				TestEqual(FString::Printf(TEXT("Settlement %s gives one Free Action"), *Entry.Tile->GetName()), Entry.Tile->FreeActions, 1);
			}
		}
		TestTrue(FString::Printf(TEXT("%s fills a four-Player Market"), Path), NumTiles >= 6 * 5);

		// Burgundy's 44 black-backed tiles, 9 per Era and 8 in the last (docs/content/m1-draft-balance.md), and no Wonder.
		int32 NumBlackMarketTiles = 0;
		for (const FDoEEraMarketEntry& Entry : Era->BlackMarketTiles)
		{
			NumBlackMarketTiles += Entry.Count;
			if (Entry.Tile)
			{
				TestNotEqual(FString::Printf(TEXT("%s is no Wonder in %s's Black Market"), *Entry.Tile->GetName(), Path), Entry.Tile->Category,
					EDoETileCategory::Wonder);
			}
		}
		TestEqual(FString::Printf(TEXT("%s brings its own Black Market tiles"), Path), NumBlackMarketTiles,
			Era->Era == EDoEEra::Industrial ? 8 : 9);
		Test.GameMode->Eras.Add(Era);
	}
	for (const TCHAR* Path : StandardGreatPeople)
	{
		const UDoETileDefinition* GreatPerson = LoadObject<UDoETileDefinition>(nullptr, Path);
		if (TestNotNull(FString::Printf(TEXT("%s loads"), Path), GreatPerson))
		{
			TestEqual(TEXT("It is a Great Person"), GreatPerson->Category, EDoETileCategory::GreatPerson);
			TestTrue(FString::Printf(TEXT("%s converts for the rule core"), Path), GreatPerson->ToTileSpec().IsSet());
		}
	}
	for (const TCHAR* Name : { TEXT("Amphitheater"), TEXT("University"), TEXT("Observatory"), TEXT("RailwayStation") })
	{
		const FString Path = FString::Printf(TEXT("/Game/Data/Tiles/DA_Tile_%s.DA_Tile_%s"), Name, Name);
		const UDoETileDefinition* Building = LoadObject<UDoETileDefinition>(nullptr, *Path);
		if (TestNotNull(FString::Printf(TEXT("%s loads"), Name), Building))
		{
			TestEqual(FString::Printf(TEXT("The %s gives one Free Action"), Name), Building->FreeActions, 1);
		}
	}
	const UDoETileDefinition* TradingPost = LoadObject<UDoETileDefinition>(nullptr, TEXT("/Game/Data/Tiles/DA_Tile_TradingPost.DA_Tile_TradingPost"));
	if (TestNotNull(TEXT("The Trading Post loads"), TradingPost))
	{
		TestEqual(TEXT("Its Build Effect keeps the Gold saved before the field was renamed"), TradingPost->BuildEffect.Gold, 2);
	}
	Test.GameMode->TerritoryMap = LoadObject<UDoETerritoryMapDefinition>(nullptr, TEXT("/Game/Data/DA_TerritoryMap_Standard.DA_TerritoryMap_Standard"));
	Test.GameMode->Scoring = LoadObject<UDoEScoringDefinition>(nullptr, TEXT("/Game/Data/DA_Scoring_Standard.DA_Scoring_Standard"));

	if (!TestTrue(TEXT("Four Players start a game with the standard content"), Test.StartGame()))
	{
		return false;
	}
	for (int32 Sector = 1; Sector <= 6; ++Sector)
	{
		TestEqual(TEXT("Every Market Sector holds five tiles"), Test.GameState->GetMarketSector(Sector).Num(), 5);
	}
	TestEqual(TEXT("The Black Market holds eight tiles"), Test.GameState->GetBlackMarket().Num(), 8);

	// 5 Eras x 3 Rounds x 2 Laps x 4 Players.
	for (int32 Turn = 0; Turn < 120; ++Turn)
	{
		Test.TimeOutActive();
	}
	TestEqual(TEXT("The game reaches its end"), Test.GameState->GetProgress().Phase, EDoEGamePhase::GameOver);
	return true;
}

#endif
