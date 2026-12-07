#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Data/DoEBarbarianDefinition.h"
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
	const UDoETileDefinition* Ship = LoadObject<UDoETileDefinition>(nullptr, TEXT("/Game/Data/Tiles/DA_Tile_Ship.DA_Tile_Ship"));
	if (TestNotNull(TEXT("The Ship loads"), Ship))
	{
		TestEqual(TEXT("It is a Ship"), Ship->Category, EDoETileCategory::Ship);
		TestTrue(TEXT("A Ship is Built only on River and Coast"), Ship->AllowedTerrain.Num() == 2 && Ship->AllowedTerrain.Contains(EDoETerrain::River)
			&& Ship->AllowedTerrain.Contains(EDoETerrain::Coast));
		TestTrue(TEXT("A Ship advances its Player on the Play Order Track"), Ship->bAdvancesOnPlayOrderTrack);
		const TOptional<DoE::Rules::FTileSpec> ShipSpec = Ship->ToTileSpec();
		if (TestTrue(TEXT("The Ship converts for the rule core"), ShipSpec.IsSet()))
		{
			TestTrue(TEXT("A Ship takes a Storehouse Sector"), ShipSpec->bTakesStorehouseSector);
		}
		bool bShipInAMarket = false;
		for (const UDoEEraDefinition* Era : Test.GameMode->Eras)
		{
			for (const FDoEEraMarketEntry& Entry : Era->MarketTiles)
			{
				bShipInAMarket |= Entry.Tile == Ship && Entry.Count >= 1;
			}
		}
		TestTrue(TEXT("At least one Era's Market brings Ships"), bShipInAMarket);
	}

	UDoEGameRulesDefinition* GameRules =
		LoadObject<UDoEGameRulesDefinition>(nullptr, TEXT("/Game/Data/Rules/DA_GameRules_Standard.DA_GameRules_Standard"));
	if (!TestNotNull(TEXT("The standard game rules load"), GameRules))
	{
		return false;
	}
	TArray<DoE::Rules::FWareSpec> WareSpecs;
	int32 NumWares = 0;
	for (const UDoEWareDefinition* Ware : GameRules->WareTypes)
	{
		if (TestNotNull(TEXT("Every listed Ware kind loads"), Ware))
		{
			WareSpecs.Add(Ware->ToWareSpec());
			NumWares += Ware->Count;
		}
	}
	TestEqual(TEXT("Twelve Ware kinds, two per number, each with at least one copy"), DoE::Rules::FindWareTypesProblem(WareSpecs), FString());
	TestTrue(TEXT("The Ware pile lasts one Ware per Era"), NumWares >= UE_ARRAY_COUNT(StandardEras));
	TestEqual(TEXT("Sell pays 3 Victory Points a Ware with two Players"), GameRules->SellVictoryPointsTwoPlayers, 3);
	TestEqual(TEXT("Sell pays 4 Victory Points a Ware with three Players"), GameRules->SellVictoryPointsThreePlayers, 4);
	TestEqual(TEXT("Sell pays 5 Victory Points a Ware with four Players"), GameRules->SellVictoryPointsFourPlayers, 5);
	Test.GameMode->GameRules = GameRules;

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

/** Barracks and Walls (#159) give Military, and every Era's Market brings a tile with Military against its Barbarian. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStandardMilitaryContentTest, "DynastyOfEras.Content.Standard.BarracksAndWallsGiveMilitary",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStandardMilitaryContentTest::RunTest(const FString& Parameters)
{
	TArray<const UDoEEraDefinition*> Eras;
	for (const TCHAR* Path : StandardEras)
	{
		const UDoEEraDefinition* Era = LoadObject<UDoEEraDefinition>(nullptr, Path);
		if (!TestNotNull(FString::Printf(TEXT("%s loads"), Path), Era))
		{
			return false;
		}
		Eras.Add(Era);
		bool bMilitaryInMarket = false;
		for (const FDoEEraMarketEntry& Entry : Era->MarketTiles)
		{
			bMilitaryInMarket |= Entry.Tile && Entry.Tile->Military > 0 && Entry.Count >= 1;
		}
		TestTrue(FString::Printf(TEXT("%s's Market brings a tile with Military"), Path), bMilitaryInMarket);
	}

	const TCHAR* const MilitaryTiles[] = {
		TEXT("/Game/Data/Tiles/DA_Tile_Barracks.DA_Tile_Barracks"),
		TEXT("/Game/Data/Tiles/DA_Tile_Walls.DA_Tile_Walls"),
	};
	for (const TCHAR* Path : MilitaryTiles)
	{
		const UDoETileDefinition* Tile = LoadObject<UDoETileDefinition>(nullptr, Path);
		if (!TestNotNull(FString::Printf(TEXT("%s loads"), Path), Tile))
		{
			continue;
		}
		TestEqual(FString::Printf(TEXT("%s is a Building"), Path), Tile->Category, EDoETileCategory::Building);
		TestTrue(FString::Printf(TEXT("%s has a name to show"), Path), !Tile->DisplayName.IsEmpty());
		const TOptional<DoE::Rules::FTileSpec> Spec = Tile->ToTileSpec();
		if (TestTrue(FString::Printf(TEXT("%s converts for the rule core"), Path), Spec.IsSet()))
		{
			TestTrue(FString::Printf(TEXT("%s gives Military"), Path), Spec->Military > 0);
		}
		bool bInAMarket = false;
		for (const UDoEEraDefinition* Era : Eras)
		{
			for (const FDoEEraMarketEntry& Entry : Era->MarketTiles)
			{
				bInAMarket |= Entry.Tile == Tile && Entry.Count >= 1;
			}
		}
		TestTrue(FString::Printf(TEXT("%s comes out in an Era's Market"), Path), bInAMarket);
	}
	return true;
}

/** Some Wonders give Military too (#154 story 30, #159): the Great Lighthouse and the Grand Cathedral. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStandardWonderMilitaryContentTest, "DynastyOfEras.Content.Standard.SomeWondersGiveMilitary",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStandardWonderMilitaryContentTest::RunTest(const FString& Parameters)
{
	const TPair<const TCHAR*, int32> MilitaryWonders[] = {
		{ TEXT("/Game/Data/Tiles/DA_Tile_GreatLighthouse.DA_Tile_GreatLighthouse"), 2 },
		{ TEXT("/Game/Data/Tiles/DA_Tile_GrandCathedral.DA_Tile_GrandCathedral"), 3 },
	};
	for (const TPair<const TCHAR*, int32>& Wonder : MilitaryWonders)
	{
		const UDoETileDefinition* Tile = LoadObject<UDoETileDefinition>(nullptr, Wonder.Key);
		if (!TestNotNull(FString::Printf(TEXT("%s loads"), Wonder.Key), Tile))
		{
			continue;
		}
		TestEqual(FString::Printf(TEXT("%s is a Wonder"), Wonder.Key), Tile->Category, EDoETileCategory::Wonder);
		const TOptional<DoE::Rules::FTileSpec> Spec = Tile->ToTileSpec();
		if (TestTrue(FString::Printf(TEXT("%s converts for the rule core"), Wonder.Key), Spec.IsSet()))
		{
			TestEqual(FString::Printf(TEXT("%s gives Military"), Wonder.Key), Spec->Military, Wonder.Value);
		}
	}
	return true;
}

/** Every Era reveals a Barbarian card (#161): each lists candidates that convert, with a name to show. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStandardBarbarianContentTest, "DynastyOfEras.Content.Standard.EveryEraHasBarbarianCards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStandardBarbarianContentTest::RunTest(const FString& Parameters)
{
	for (const TCHAR* Path : StandardEras)
	{
		const UDoEEraDefinition* Era = LoadObject<UDoEEraDefinition>(nullptr, Path);
		if (!TestNotNull(FString::Printf(TEXT("%s loads"), Path), Era))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("%s has Barbarian cards"), Path), !Era->BarbarianCards.IsEmpty());
		for (const UDoEBarbarianDefinition* Card : Era->BarbarianCards)
		{
			if (!TestNotNull(FString::Printf(TEXT("%s's Barbarian cards are all set"), Path), Card))
			{
				continue;
			}
			TestTrue(FString::Printf(TEXT("%s takes something"), *Card->GetName()), Card->ToPenalty().IsSet());
			TestTrue(FString::Printf(TEXT("%s has a name to show"), *Card->GetName()), !Card->DisplayName.IsEmpty());
			TestTrue(FString::Printf(TEXT("%s is under /Game/Data/Barbarians"), *Card->GetName()),
				Card->GetPathName().StartsWith(TEXT("/Game/Data/Barbarians/")));
		}
	}
	return true;
}

/** The Observatory (#165) adds 1 Science for each neighboring Mountain, on top of its own Science, and comes out in a Market. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStandardObservatoryContentTest, "DynastyOfEras.Content.Standard.ObservatoryScienceByMountains",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStandardObservatoryContentTest::RunTest(const FString& Parameters)
{
	const UDoETileDefinition* Observatory =
		LoadObject<UDoETileDefinition>(nullptr, TEXT("/Game/Data/Tiles/DA_Tile_Observatory.DA_Tile_Observatory"));
	if (!TestNotNull(TEXT("The Observatory loads"), Observatory))
	{
		return false;
	}
	const TOptional<DoE::Rules::FTileSpec> Spec = Observatory->ToTileSpec();
	if (TestTrue(TEXT("The Observatory converts for the rule core"), Spec.IsSet())
		&& TestEqual(TEXT("The Observatory has one value per neighboring Terrain"), Spec->NeighborTerrainValues.Num(), 1))
	{
		const DoE::Rules::FNeighborTerrainValue& Value = Spec->NeighborTerrainValues[0];
		TestEqual(TEXT("It counts neighboring Mountains"), Value.Terrain, DoE::Rules::ETerrain::Mountain);
		TestEqual(TEXT("It adds Science"), Value.Stat, DoE::Rules::ETerritoryStat::Science);
		TestEqual(TEXT("It adds 1 for each"), Value.AmountEach, 1);
		TestTrue(TEXT("The Observatory keeps Science of its own"), Spec->Science > 0);
	}

	bool bInAMarket = false;
	for (const TCHAR* Path : StandardEras)
	{
		if (const UDoEEraDefinition* Era = LoadObject<UDoEEraDefinition>(nullptr, Path))
		{
			for (const FDoEEraMarketEntry& Entry : Era->MarketTiles)
			{
				bInAMarket |= Entry.Tile == Observatory && Entry.Count >= 1;
			}
		}
	}
	TestTrue(TEXT("The Observatory comes out in an Era's Market"), bInAMarket);
	return true;
}

/**
 * Build costs (#160): only a Wonder or a tile with Military costs anything to Build, each of them does, and the cost is
 * paid in Materials alone. Every tile the standard game deals or hands out is checked.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStandardBuildCostContentTest, "DynastyOfEras.Content.Standard.OnlyWondersAndMilitaryTilesCostMaterials",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStandardBuildCostContentTest::RunTest(const FString& Parameters)
{
	TSet<const UDoETileDefinition*> Tiles;
	for (const TCHAR* Path : StandardEras)
	{
		const UDoEEraDefinition* Era = LoadObject<UDoEEraDefinition>(nullptr, Path);
		if (!TestNotNull(FString::Printf(TEXT("%s loads"), Path), Era))
		{
			return false;
		}
		for (const TArray<FDoEEraMarketEntry>* Entries : { &Era->MarketTiles, &Era->BlackMarketTiles })
		{
			for (const FDoEEraMarketEntry& Entry : *Entries)
			{
				if (Entry.Tile)
				{
					Tiles.Add(Entry.Tile);
				}
			}
		}
	}
	for (const TCHAR* Path : StandardGreatPeople)
	{
		if (const UDoETileDefinition* GreatPerson = LoadObject<UDoETileDefinition>(nullptr, Path))
		{
			Tiles.Add(GreatPerson);
		}
	}

	for (const UDoETileDefinition* Tile : Tiles)
	{
		const FString Name = Tile->GetName();
		TestEqual(FString::Printf(TEXT("%s costs no Gold"), *Name), Tile->Cost.Gold, 0);
		TestEqual(FString::Printf(TEXT("%s costs no Food"), *Name), Tile->Cost.Food, 0);
		TestEqual(FString::Printf(TEXT("%s costs no Luxuries"), *Name), Tile->Cost.Luxuries, 0);
		const bool bPaysToBuild = Tile->Category == EDoETileCategory::Wonder || Tile->Military > 0;
		if (bPaysToBuild)
		{
			TestTrue(FString::Printf(TEXT("%s, a Wonder or a tile with Military, costs Materials"), *Name), Tile->Cost.Materials > 0);
		}
		else
		{
			TestEqual(FString::Printf(TEXT("%s, neither a Wonder nor a tile with Military, costs nothing"), *Name), Tile->Cost.Materials, 0);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStandardMapForestTest, "DynastyOfEras.Content.Standard.TerritoryMapHasForest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStandardMapForestTest::RunTest(const FString& Parameters)
{
	const UDoETerritoryMapDefinition* Map = LoadObject<UDoETerritoryMapDefinition>(nullptr, TEXT("/Game/Data/DA_TerritoryMap_Standard.DA_TerritoryMap_Standard"));
	if (!TestNotNull(TEXT("The standard Territory map loads"), Map))
	{
		return false;
	}
	int32 NumForests = 0;
	for (const FDoEMapHex& Hex : Map->Hexes)
	{
		NumForests += Hex.Terrain == EDoETerrain::Forest ? 1 : 0;
		if (Hex.Terrain == EDoETerrain::Forest)
		{
			TestTrue(FString::Printf(TEXT("Forest (%d, %d) is not next to the Capital"), Hex.Q, Hex.R),
				DoE::Rules::FHex::Distance(DoE::Rules::FHex(Hex.Q, Hex.R), DoE::Rules::FTerritory::Center()) > 1);
		}
	}
	TestTrue(TEXT("The standard Territory map has Forest hexes to Chop"), NumForests >= 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStandardTechnologiesTest, "DynastyOfEras.Content.Standard.TechnologiesAreValid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStandardTechnologiesTest::RunTest(const FString& Parameters)
{
	const UDoEGameRulesDefinition* GameRules =
		LoadObject<UDoEGameRulesDefinition>(nullptr, TEXT("/Game/Data/Rules/DA_GameRules_Standard.DA_GameRules_Standard"));
	if (!TestNotNull(TEXT("The standard game rules load"), GameRules))
	{
		return false;
	}
	TArray<DoE::Rules::FTechnologySpec> Specs;
	TMap<DoE::Rules::EEra, int32> PerEra;
	bool bAnyWithoutPrerequisite = false;
	for (const UDoETechnologyDefinition* Technology : GameRules->Technologies)
	{
		if (!TestNotNull(TEXT("Every listed Technology is there"), Technology))
		{
			continue;
		}
		const TOptional<DoE::Rules::FTechnologySpec> Spec = Technology->ToTechnologySpec();
		if (TestTrue(FString::Printf(TEXT("%s converts for the rule core"), *Technology->GetName()), Spec.IsSet()))
		{
			Specs.Add(Spec.GetValue());
			++PerEra.FindOrAdd(Spec->Era);
			bAnyWithoutPrerequisite |= Spec->Prerequisite.IsNone() && Spec->Era == DoE::Rules::EEra::Ancient;
		}
		TestFalse(FString::Printf(TEXT("%s has a name"), *Technology->GetName()), Technology->DisplayName.IsEmpty());
	}
	// Prerequisites exist among them, go round in no circle and are of the same or an earlier Era.
	TestEqual(TEXT("The Technologies are valid as a whole"), DoE::Rules::FindTechnologiesProblem(Specs), FString());
	TestTrue(TEXT("One can be learned from the start"), bAnyWithoutPrerequisite);
	for (const DoE::Rules::EEra Era : { DoE::Rules::EEra::Ancient, DoE::Rules::EEra::Classical, DoE::Rules::EEra::Medieval,
		DoE::Rules::EEra::Renaissance, DoE::Rules::EEra::Industrial })
	{
		const int32 Count = PerEra.FindRef(Era);
		TestTrue(FString::Printf(TEXT("Era %d has 3 to 4 Technologies (has %d)"), static_cast<int32>(Era), Count), Count >= 3 && Count <= 4);
	}
	return true;
}

#endif
