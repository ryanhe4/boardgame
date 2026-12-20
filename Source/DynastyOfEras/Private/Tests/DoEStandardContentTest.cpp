#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Data/DoEBarbarianDefinition.h"
#include "DoEGameTestWorld.h"
#include "Misc/DataValidation.h"
#include "Algo/AllOf.h"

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
#if WITH_EDITOR
			FDataValidationContext Context;
			TestNotEqual(FString::Printf(TEXT("%s passes data validation"), *Entry.Tile->GetName()), Entry.Tile->IsDataValid(Context),
				EDataValidationResult::Invalid);
#endif
			// Only a Settlement gives a Free Action (ADR-0010), and every one gives one.
			TestEqual(FString::Printf(TEXT("%s gives a Free Action only as a Settlement"), *Entry.Tile->GetName()), Entry.Tile->FreeActions,
				Entry.Tile->Category == EDoETileCategory::Settlement ? 1 : 0);
		}
		TestTrue(FString::Printf(TEXT("%s fills a four-Player Market"), Path), NumTiles >= 6 * 5);

		// 10 Black Market tiles per Era, 8 of them dealt (docs/content/m1-draft-balance.md), and no Wonder.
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
		TestEqual(FString::Printf(TEXT("%s brings its own Black Market tiles"), Path), NumBlackMarketTiles, 10);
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
	TestEqual(TEXT("Every Player has a final line"), Test.GameState->GetFinalResults().Num(), 4);
	for (const FDoEFinalResult& Result : Test.GameState->GetFinalResults())
	{
		TestEqual(TEXT("The Victory Points by source add up to the total"), Result.Breakdown.Total(), Result.VictoryPoints);
	}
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

namespace
{
	/** One row of the draft table (docs/content/m1-draft-balance.md, #181) for a Building or the Harbor. */
	struct FDraftTileRow
	{
		const TCHAR* Name = nullptr;
		EDoETileCategory Category = EDoETileCategory::Building;
		TArray<EDoETerrain> Terrain;
		int32 VictoryPoints = 0;
		int32 Culture = 0;
		int32 Science = 0;
		int32 LimitedBuilds = 0;
		int32 LimitedSells = 0;
		TArray<EDoETileCategory> AcquireCategories;
		TArray<const TCHAR*> AcquireTraits;
		/** The Traits a limited Acquire's categories leave out: Livestock for "a production Development". */
		TArray<const TCHAR*> AcquireExcludedTraits;
		/** The Passive, as its kind and what it rewards or counts; None for no Passive. */
		EDoEPassiveKind PassiveKind = EDoEPassiveKind::None;
		EDoEBonusAction BonusAction = EDoEBonusAction::Build;
		EDoEPassiveCondition Condition = EDoEPassiveCondition::None;
		const TCHAR* ConditionTrait = nullptr;
		int32 BonusGold = 0;
		int32 BonusPopulation = 0;
		int32 BonusVictoryPoints = 0;
		int32 EndGameVictoryPoints = 0;
	};

	TArray<FDraftTileRow> DraftTileRows()
	{
		TArray<FDraftTileRow> Rows;
		auto Add = [&Rows](const TCHAR* Name, TArray<EDoETerrain> Terrain, int32 VictoryPoints, int32 Culture, int32 Science) -> FDraftTileRow&
		{
			FDraftTileRow& Row = Rows.AddDefaulted_GetRef();
			Row.Name = Name;
			Row.Terrain = MoveTemp(Terrain);
			Row.VictoryPoints = VictoryPoints;
			Row.Culture = Culture;
			Row.Science = Science;
			return Row;
		};
		// Ancient
		Add(TEXT("ChieftainsHall"), { EDoETerrain::Plains, EDoETerrain::Hills, EDoETerrain::River }, 1, 1, 0).LimitedBuilds = 1;
		Add(TEXT("Watchtower"), { EDoETerrain::Hills }, 4, 1, 0);
		{
			// "Settlement Build ±1" (#65; checked in full by DieAdjustTilesMatchTheDraftTable).
			FDraftTileRow& Oracle = Add(TEXT("Oracle"), { EDoETerrain::Plains, EDoETerrain::Hills }, 1, 0, 2);
			Oracle.PassiveKind = EDoEPassiveKind::DieAdjust;
			Oracle.Condition = EDoEPassiveCondition::TileCategory;
		}
		{
			FDraftTileRow& Shrine = Add(TEXT("Shrine"), { EDoETerrain::Plains, EDoETerrain::Hills, EDoETerrain::River }, 1, 1, 0);
			Shrine.PassiveKind = EDoEPassiveKind::ActionBonus;
			Shrine.BonusAction = EDoEBonusAction::Grow;
			Shrine.BonusPopulation = 1;
		}
		// Classical
		{
			FDraftTileRow& Forum = Add(TEXT("Forum"), { EDoETerrain::Plains, EDoETerrain::River }, 2, 2, 0);
			Forum.AcquireCategories = { EDoETileCategory::Ship };
			Forum.AcquireTraits = { TEXT("Tile.Trait.Livestock") };
		}
		Add(TEXT("Granary"), { EDoETerrain::Plains, EDoETerrain::River }, 2, 1, 0).LimitedSells = 1;
		{
			FDraftTileRow& Stables = Add(TEXT("Stables"), { EDoETerrain::Plains, EDoETerrain::Hills }, 2, 0, 1);
			Stables.PassiveKind = EDoEPassiveKind::ActionBonus;
			Stables.BonusAction = EDoEBonusAction::Build;
			Stables.Condition = EDoEPassiveCondition::Trait;
			Stables.ConditionTrait = TEXT("Tile.Trait.Livestock");
			Stables.BonusVictoryPoints = 1;
		}
		// Medieval
		Add(TEXT("GuildHall"), { EDoETerrain::Plains, EDoETerrain::River }, 2, 2, 0).AcquireCategories = { EDoETileCategory::Building };
		{
			// "Settlement or production Development": every Development but Livestock.
			FDraftTileRow& Diocese = Add(TEXT("Diocese"), { EDoETerrain::Plains, EDoETerrain::Hills }, 3, 2, 0);
			Diocese.AcquireCategories = { EDoETileCategory::Settlement, EDoETileCategory::Development };
			Diocese.AcquireExcludedTraits = { TEXT("Tile.Trait.Livestock") };
		}
		{
			FDraftTileRow& University = Add(TEXT("University"), { EDoETerrain::Plains, EDoETerrain::River }, 3, 0, 3);
			University.PassiveKind = EDoEPassiveKind::ActionBonus;
			University.BonusAction = EDoEBonusAction::Sell;
			University.BonusPopulation = 1;
		}
		// Renaissance
		Add(TEXT("CustomsHouse"), { EDoETerrain::Plains, EDoETerrain::River }, 3, 3, 0).LimitedSells = 1;
		{
			FDraftTileRow& PrintingHouse = Add(TEXT("PrintingHouse"), { EDoETerrain::Plains, EDoETerrain::River }, 3, 0, 3);
			PrintingHouse.PassiveKind = EDoEPassiveKind::ActionBonus;
			PrintingHouse.BonusAction = EDoEBonusAction::Sell;
			PrintingHouse.BonusGold = 1;
		}
		{
			FDraftTileRow& Harbor = Add(TEXT("Harbor"), { EDoETerrain::Coast }, 3, 0, 0);
			Harbor.Category = EDoETileCategory::Development;
			Harbor.PassiveKind = EDoEPassiveKind::ActionBonus;
			Harbor.BonusAction = EDoEBonusAction::Sell;
			Harbor.BonusGold = 1;
		}
		{
			// "Ship or Livestock Build ±1" (#65; checked in full by DieAdjustTilesMatchTheDraftTable).
			FDraftTileRow& Observatory = Add(TEXT("Observatory"), { EDoETerrain::Hills }, 3, 0, 4);
			Observatory.PassiveKind = EDoEPassiveKind::DieAdjust;
			Observatory.Condition = EDoEPassiveCondition::TileCategory;
		}
		// Industrial
		Add(TEXT("RailwayStation"), { EDoETerrain::Plains, EDoETerrain::River }, 4, 0, 0).LimitedBuilds = 1;
		Add(TEXT("ClockTower"), { EDoETerrain::Plains, EDoETerrain::Hills, EDoETerrain::River }, 7, 3, 0);
		{
			FDraftTileRow& ResearchLab = Add(TEXT("ResearchLab"), { EDoETerrain::Plains, EDoETerrain::Hills, EDoETerrain::River }, 4, 0, 4);
			ResearchLab.PassiveKind = EDoEPassiveKind::EndGameScore;
			ResearchLab.Condition = EDoEPassiveCondition::SoldWareKind;
			ResearchLab.EndGameVictoryPoints = 3;
		}
		{
			FDraftTileRow& Fairground = Add(TEXT("Fairground"), { EDoETerrain::Plains, EDoETerrain::Hills }, 4, 0, 2);
			Fairground.PassiveKind = EDoEPassiveKind::EndGameScore;
			Fairground.Condition = EDoEPassiveCondition::LivestockKinds;
			Fairground.EndGameVictoryPoints = 4;
		}
		return Rows;
	}

	UDoETileDefinition* LoadStandardTile(const TCHAR* Name)
	{
		return LoadObject<UDoETileDefinition>(nullptr, *FString::Printf(TEXT("/Game/Data/Tiles/DA_Tile_%s.DA_Tile_%s"), Name, Name));
	}
}

/**
 * The new Buildings, the Harbor and the Buildings whose role changed (#181) carry the draft table's role, Victory
 * Points, Terrain, Culture and Science (docs/content/m1-draft-balance.md), and give no Free Action.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStandardBuildingRolesTest, "DynastyOfEras.Content.Standard.BuildingRolesMatchTheDraftTable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStandardBuildingRolesTest::RunTest(const FString& Parameters)
{
	for (const FDraftTileRow& Row : DraftTileRows())
	{
		const UDoETileDefinition* Tile = LoadStandardTile(Row.Name);
		if (!TestNotNull(FString::Printf(TEXT("%s loads"), Row.Name), Tile))
		{
			continue;
		}
		const auto Say = [&Row](const TCHAR* What) { return FString::Printf(TEXT("%s: %s"), Row.Name, What); };
		TestEqual(Say(TEXT("category")), Tile->Category, Row.Category);
		TestTrue(Say(TEXT("has a name to show")), !Tile->DisplayName.IsEmpty());
		TestTrue(Say(TEXT("Terrain")), Tile->AllowedTerrain.Num() == Row.Terrain.Num()
			&& Algo::AllOf(Row.Terrain, [Tile](EDoETerrain Terrain) { return Tile->AllowedTerrain.Contains(Terrain); }));
		TestEqual(Say(TEXT("Victory Points")), Tile->BaseVictoryPoints, Row.VictoryPoints);
		TestEqual(Say(TEXT("Culture")), Tile->Culture, Row.Culture);
		TestEqual(Say(TEXT("Science")), Tile->Science, Row.Science);
		TestEqual(Say(TEXT("no Free Action")), Tile->FreeActions, 0);
		TestEqual(Say(TEXT("limited Builds")), Tile->LimitedBuilds, Row.LimitedBuilds);
		TestEqual(Say(TEXT("limited Sells")), Tile->LimitedSells, Row.LimitedSells);
		TestTrue(Say(TEXT("limited Acquire categories")), Tile->LimitedAcquireCategories.Num() == Row.AcquireCategories.Num()
			&& Algo::AllOf(Row.AcquireCategories, [Tile](EDoETileCategory Category) { return Tile->LimitedAcquireCategories.Contains(Category); }));
		FGameplayTagContainer Traits;
		for (const TCHAR* Trait : Row.AcquireTraits)
		{
			Traits.AddTag(FGameplayTag::RequestGameplayTag(Trait));
		}
		TestTrue(Say(TEXT("limited Acquire Traits")), Tile->LimitedAcquireTraits == Traits);
		FGameplayTagContainer ExcludedTraits;
		for (const TCHAR* Trait : Row.AcquireExcludedTraits)
		{
			ExcludedTraits.AddTag(FGameplayTag::RequestGameplayTag(Trait));
		}
		TestTrue(Say(TEXT("limited Acquire excluded Traits")), Tile->LimitedAcquireExcludedTraits == ExcludedTraits);
		TestTrue(Say(TEXT("no resources as Build Effect")), Tile->BuildEffect.ToRules() == DoE::Rules::FResources{});

		const FDoEPassive& Passive = Tile->Passive;
		TestEqual(Say(TEXT("Passive kind")), Passive.Kind, Row.PassiveKind);
		if (Row.PassiveKind != EDoEPassiveKind::None)
		{
			TestEqual(Say(TEXT("Passive condition")), Passive.Condition, Row.Condition);
			if (Row.ConditionTrait)
			{
				TestEqual(Say(TEXT("Passive Trait")), Passive.ConditionTrait, FGameplayTag::RequestGameplayTag(Row.ConditionTrait));
			}
		}
		if (Row.PassiveKind == EDoEPassiveKind::ActionBonus)
		{
			TestEqual(Say(TEXT("bonus action")), Passive.BonusAction, Row.BonusAction);
			TestTrue(Say(TEXT("bonus resources")), Passive.BonusResources.ToRules() == DoE::Rules::FResources{ Row.BonusGold, 0, 0, 0 });
			TestEqual(Say(TEXT("bonus Population")), Passive.BonusPopulation, Row.BonusPopulation);
			TestEqual(Say(TEXT("bonus Victory Points")), Passive.BonusVictoryPoints, Row.BonusVictoryPoints);
		}
		if (Row.PassiveKind == EDoEPassiveKind::EndGameScore)
		{
			TestEqual(Say(TEXT("end-game Victory Points")), Passive.VictoryPoints, Row.EndGameVictoryPoints);
		}
		TestTrue(Say(TEXT("converts for the rule core")), Tile->ToTileSpec().IsSet());
#if WITH_EDITOR
		FDataValidationContext Context;
		TestNotEqual(Say(TEXT("passes data validation")), Tile->IsDataValid(Context), EDataValidationResult::Invalid);
#endif
	}
	return true;
}

/**
 * The five tiles with a "X ±1" Passive in the draft table (docs/content/m1-draft-balance.md, #65) carry it as a
 * die-adjust Passive of one free step: Quarry (Development Build), Library (Acquire), Workshop (Building Build), Oracle
 * (Settlement Build) and Observatory (Ship or Livestock Build).
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStandardDieAdjustTest, "DynastyOfEras.Content.Standard.DieAdjustTilesMatchTheDraftTable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStandardDieAdjustTest::RunTest(const FString& Parameters)
{
	struct FRow
	{
		const TCHAR* Name;
		EDoEBonusAction Action;
		TOptional<EDoETileCategory> Category;
		const TCHAR* AlsoTrait;
	};
	const FRow Rows[] = {
		{ TEXT("Quarry"), EDoEBonusAction::Build, EDoETileCategory::Development, nullptr },
		{ TEXT("Library"), EDoEBonusAction::Acquire, {}, nullptr },
		{ TEXT("Workshop"), EDoEBonusAction::Build, EDoETileCategory::Building, nullptr },
		{ TEXT("Oracle"), EDoEBonusAction::Build, EDoETileCategory::Settlement, nullptr },
		{ TEXT("Observatory"), EDoEBonusAction::Build, EDoETileCategory::Ship, TEXT("Tile.Trait.Livestock") },
	};
	for (const FRow& Row : Rows)
	{
		const UDoETileDefinition* Tile = LoadStandardTile(Row.Name);
		if (!TestNotNull(FString::Printf(TEXT("%s loads"), Row.Name), Tile))
		{
			continue;
		}
		const auto Say = [&Row](const TCHAR* What) { return FString::Printf(TEXT("%s: %s"), Row.Name, What); };
		const FDoEPassive& Passive = Tile->Passive;
		TestEqual(Say(TEXT("die-adjust Passive")), Passive.Kind, EDoEPassiveKind::DieAdjust);
		TestEqual(Say(TEXT("action")), Passive.BonusAction, Row.Action);
		TestEqual(Say(TEXT("one free step")), Passive.DieSteps, 1);
		if (Row.Category.IsSet())
		{
			TestEqual(Say(TEXT("condition")), Passive.Condition, EDoEPassiveCondition::TileCategory);
			TestEqual(Say(TEXT("category")), Passive.ConditionCategory, Row.Category.GetValue());
		}
		else
		{
			TestEqual(Say(TEXT("no condition")), Passive.Condition, EDoEPassiveCondition::None);
		}
		FGameplayTagContainer AlsoTraits;
		if (Row.AlsoTrait)
		{
			AlsoTraits.AddTag(FGameplayTag::RequestGameplayTag(Row.AlsoTrait));
		}
		TestTrue(Say(TEXT("also-target Traits")), Passive.AlsoTargetTraits == AlsoTraits);
		TestTrue(Say(TEXT("converts for the rule core")), Tile->ToTileSpec().IsSet());
	}
	return true;
}

/**
 * The Quarry, Mine and Coal Mine have the Mining Trait, and the Mine's Passive pays 1 Population for each Mining tile at
 * the end of every Era (docs/content/m1-draft-balance.md, #63).
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStandardMiningTest, "DynastyOfEras.Content.Standard.MinePaysPopulationPerMiningTile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStandardMiningTest::RunTest(const FString& Parameters)
{
	const FGameplayTag Mining = FGameplayTag::RequestGameplayTag(TEXT("Tile.Trait.Mining"));
	for (const TCHAR* Name : { TEXT("Quarry"), TEXT("Mine"), TEXT("CoalMine") })
	{
		const UDoETileDefinition* Tile = LoadStandardTile(Name);
		if (TestNotNull(FString::Printf(TEXT("%s loads"), Name), Tile))
		{
			TestTrue(FString::Printf(TEXT("%s has the Mining Trait"), Name), Tile->TraitTags.HasTagExact(Mining));
		}
	}
	const UDoETileDefinition* Mine = LoadStandardTile(TEXT("Mine"));
	if (!Mine)
	{
		return false;
	}
	const FDoEPassive& Passive = Mine->Passive;
	TestEqual(TEXT("The Mine has an Era-end income Passive"), Passive.Kind, EDoEPassiveKind::EraEndIncome);
	TestEqual(TEXT("It counts tiles with a Trait"), Passive.Condition, EDoEPassiveCondition::Trait);
	TestEqual(TEXT("The Trait is Mining"), Passive.ConditionTrait, Mining);
	TestEqual(TEXT("1 Population for each"), Passive.BonusPopulation, 1);
	TestTrue(TEXT("and no resources"), Passive.BonusResources.ToRules() == DoE::Rules::FResources{});
	TestTrue(TEXT("The Mine converts for the rule core"), Mine->ToTileSpec().IsSet());
	return true;
}

/** The Amphitheater (#181) gives no Free Action any more: Building it gives 4 Population instead. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStandardAmphitheaterTest, "DynastyOfEras.Content.Standard.AmphitheaterGivesFourPopulation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStandardAmphitheaterTest::RunTest(const FString& Parameters)
{
	UDoETileDefinition* Amphitheater = LoadStandardTile(TEXT("Amphitheater"));
	if (!TestNotNull(TEXT("The Amphitheater loads"), Amphitheater))
	{
		return false;
	}
	TestEqual(TEXT("The Amphitheater gives no Free Action"), Amphitheater->FreeActions, 0);
	TestEqual(TEXT("The Amphitheater has 2 Culture"), Amphitheater->Culture, 2);

	FDoEGameTestWorld Test(2);
	Test.GameMode->Eras[0]->MarketTiles.Add(FDoEEraMarketEntry{ Amphitheater, 1 });
	if (!TestTrue(TEXT("The game starts"), Test.StartGame()))
	{
		return false;
	}
	ADoEPlayerState* Player = Test.Active();
	UAbilitySystemComponent& Asc = *Player->GetAbilitySystemComponent();
	DoE::GAS::SetActionDie(Asc, 1, 2);
	DoE::GAS::SetActionDie(Asc, 2, 3);
	const int32 Slot = Player->GetMutableHoldingArea().Add(Amphitheater->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots).Get(0);
	Player->PublishPlayerMirrors();
	const float PopulationBefore = Asc.GetNumericAttribute(UDoEAttributeSet::GetPopulationAttribute());

	FDoEActionTargetData Build = Test.Die(1);
	Build.HoldingAreaSlot = Slot;
	Build.SetTargetHex(DoE::Rules::FHex(1, 0));
	TestTrue(TEXT("The Amphitheater is Built next to the Capital"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle()).IsActivated());
	TestEqual(TEXT("Building it gives 4 Population"), Asc.GetNumericAttribute(UDoEAttributeSet::GetPopulationAttribute()), PopulationBefore + 4.f);
	TestEqual(TEXT("It leaves no Free Action"), Test.GameState->GetProgress().PendingActions.Num(), 0);
	return true;
}

/**
 * The nine Livestock (#182): one asset per animal and herd size, worth its herd size in base Victory Points, producing
 * 1 Food, Built on Plains or Hills, and scoring the same animal in its Pasture (docs/content/m1-draft-balance.md).
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStandardLivestockTest, "DynastyOfEras.Content.Standard.LivestockMatchTheDraftTable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStandardLivestockTest::RunTest(const FString& Parameters)
{
	for (const TCHAR* Animal : { TEXT("Sheep"), TEXT("Cattle"), TEXT("Horse") })
	{
		for (int32 HerdSize = 2; HerdSize <= 4; ++HerdSize)
		{
			const FString Name = FString::Printf(TEXT("%s%d"), Animal, HerdSize);
			const UDoETileDefinition* Tile = LoadStandardTile(*Name);
			if (!TestNotNull(FString::Printf(TEXT("%s loads"), *Name), Tile))
			{
				continue;
			}
			const auto Say = [&Name](const TCHAR* What) { return FString::Printf(TEXT("%s: %s"), *Name, What); };
			TestEqual(Say(TEXT("is a Development")), Tile->Category, EDoETileCategory::Development);
			TestTrue(Say(TEXT("has a name to show")), !Tile->DisplayName.IsEmpty());
			TestTrue(Say(TEXT("is Built on Plains and Hills")), Tile->AllowedTerrain.Num() == 2
				&& Tile->AllowedTerrain.Contains(EDoETerrain::Plains) && Tile->AllowedTerrain.Contains(EDoETerrain::Hills));
			TestEqual(Say(TEXT("base Victory Points are the herd size")), Tile->BaseVictoryPoints, HerdSize);
			TestTrue(Say(TEXT("produces 1 Food")), Tile->Production.ToRules() == DoE::Rules::FResources{ 0, 1, 0, 0 });
			TestTrue(Say(TEXT("costs nothing")), Tile->Cost.ToRules() == DoE::Rules::FResources{});
			TestTrue(Say(TEXT("gives no resources as Build Effect")), Tile->BuildEffect.ToRules() == DoE::Rules::FResources{});
			TestEqual(Say(TEXT("no Free Action")), Tile->FreeActions, 0);
			TestEqual(Say(TEXT("no Passive")), Tile->Passive.Kind, EDoEPassiveKind::None);
			FGameplayTagContainer AnimalTrait;
			AnimalTrait.AddTag(FGameplayTag::RequestGameplayTag(*FString::Printf(TEXT("Tile.Trait.Livestock.%s"), Animal)));
			TestTrue(Say(TEXT("has its animal's Trait alone")), Tile->TraitTags == AnimalTrait);
			if (TestEqual(Say(TEXT("has one Adjacency Bonus")), Tile->AdjacencyBonuses.Num(), 1))
			{
				TestEqual(Say(TEXT("it scores the same animal in its Pasture")), Tile->AdjacencyBonuses[0].NeighborKind,
					EDoEAdjacencyNeighbor::SameAnimalInPasture);
				TestEqual(Say(TEXT("1 Victory Point for each base Victory Point")), Tile->AdjacencyBonuses[0].VictoryPointsEach, 1);
			}
			TestTrue(Say(TEXT("converts for the rule core")), Tile->ToTileSpec().IsSet());
#if WITH_EDITOR
			FDataValidationContext Context;
			TestNotEqual(Say(TEXT("passes data validation")), Tile->IsDataValid(Context), EDataValidationResult::Invalid);
#endif
		}
	}
	return true;
}

namespace
{
	/** One Era's piles in the draft table (docs/content/m1-draft-balance.md, #182): tile name to count. */
	struct FDraftEraPiles
	{
		const TCHAR* Era = nullptr;
		/** The Market tiles apart from the Military tiles (Barracks, Walls), which come on top of the 40. */
		TMap<FString, int32> Market;
		TMap<FString, int32> BlackMarket;
	};

	TArray<FDraftEraPiles> DraftEraPiles()
	{
		return {
			{ TEXT("Ancient"),
				{ { TEXT("Village"), 5 }, { TEXT("Farm"), 3 }, { TEXT("Quarry"), 3 }, { TEXT("TradingPost"), 4 }, { TEXT("ChieftainsHall"), 3 },
					{ TEXT("Watchtower"), 3 }, { TEXT("Shrine"), 3 }, { TEXT("Oracle"), 3 }, { TEXT("MegalithTemple"), 1 }, { TEXT("Ship"), 6 },
					{ TEXT("Sheep2"), 2 }, { TEXT("Cattle2"), 2 }, { TEXT("Horse2"), 2 } },
				{ { TEXT("TradingPost"), 1 }, { TEXT("ChieftainsHall"), 1 }, { TEXT("Watchtower"), 1 }, { TEXT("Shrine"), 1 }, { TEXT("Oracle"), 1 },
					{ TEXT("Sheep2"), 1 }, { TEXT("Cattle2"), 1 }, { TEXT("Ship"), 2 }, { TEXT("Village"), 1 } } },
			{ TEXT("Classical"),
				{ { TEXT("Town"), 5 }, { TEXT("IrrigatedFarm"), 2 }, { TEXT("Mine"), 2 }, { TEXT("Vineyard"), 2 }, { TEXT("Amphitheater"), 3 },
					{ TEXT("Forum"), 3 }, { TEXT("Granary"), 3 }, { TEXT("Library"), 4 }, { TEXT("Stables"), 3 }, { TEXT("GreatLighthouse"), 1 },
					{ TEXT("Ship"), 6 }, { TEXT("Sheep2"), 2 }, { TEXT("Cattle2"), 2 }, { TEXT("Horse2"), 2 } },
				{ { TEXT("Library"), 2 }, { TEXT("Amphitheater"), 1 }, { TEXT("Forum"), 1 }, { TEXT("Granary"), 1 }, { TEXT("Stables"), 1 },
					{ TEXT("Horse2"), 1 }, { TEXT("Sheep2"), 1 }, { TEXT("Ship"), 1 }, { TEXT("Mine"), 1 } } },
			{ TEXT("Medieval"),
				{ { TEXT("CastleTown"), 5 }, { TEXT("Manor"), 3 }, { TEXT("Workshop"), 3 }, { TEXT("Marketplace"), 4 }, { TEXT("GuildHall"), 3 },
					{ TEXT("Diocese"), 3 }, { TEXT("Monastery"), 3 }, { TEXT("University"), 3 }, { TEXT("GrandCathedral"), 1 }, { TEXT("Ship"), 6 },
					{ TEXT("Sheep3"), 2 }, { TEXT("Cattle3"), 2 }, { TEXT("Horse3"), 2 } },
				{ { TEXT("Marketplace"), 1 }, { TEXT("GuildHall"), 1 }, { TEXT("Diocese"), 1 }, { TEXT("Monastery"), 1 }, { TEXT("University"), 1 },
					{ TEXT("Cattle3"), 1 }, { TEXT("Horse3"), 1 }, { TEXT("Ship"), 2 }, { TEXT("CastleTown"), 1 } } },
			{ TEXT("Renaissance"),
				{ { TEXT("PortCity"), 5 }, { TEXT("Plantation"), 3 }, { TEXT("Harbor"), 3 }, { TEXT("Bank"), 4 }, { TEXT("CustomsHouse"), 3 },
					{ TEXT("Theater"), 3 }, { TEXT("Observatory"), 3 }, { TEXT("PrintingHouse"), 3 }, { TEXT("RoyalAcademy"), 1 }, { TEXT("Ship"), 6 },
					{ TEXT("Sheep3"), 2 }, { TEXT("Cattle3"), 2 }, { TEXT("Horse3"), 2 } },
				{ { TEXT("Bank"), 2 }, { TEXT("CustomsHouse"), 1 }, { TEXT("Theater"), 1 }, { TEXT("Observatory"), 1 }, { TEXT("PrintingHouse"), 1 },
					{ TEXT("Sheep3"), 1 }, { TEXT("Cattle3"), 1 }, { TEXT("Ship"), 1 }, { TEXT("Plantation"), 1 } } },
			{ TEXT("Industrial"),
				{ { TEXT("Factory"), 4 }, { TEXT("CoalMine"), 4 }, { TEXT("RailwayStation"), 4 }, { TEXT("ClockTower"), 4 }, { TEXT("Museum"), 3 },
					{ TEXT("ResearchLab"), 4 }, { TEXT("Fairground"), 3 }, { TEXT("ExpositionHall"), 1 }, { TEXT("Ship"), 7 },
					{ TEXT("Sheep4"), 2 }, { TEXT("Cattle4"), 2 }, { TEXT("Horse4"), 2 } },
				{ { TEXT("RailwayStation"), 2 }, { TEXT("ClockTower"), 1 }, { TEXT("Museum"), 1 }, { TEXT("ResearchLab"), 1 }, { TEXT("Fairground"), 1 },
					{ TEXT("Horse4"), 1 }, { TEXT("Sheep4"), 1 }, { TEXT("Ship"), 1 }, { TEXT("Factory"), 1 } } },
		};
	}

	/** An Era pile as tile name (without the DA_Tile_ prefix) to count. */
	TMap<FString, int32> PileCounts(const TArray<FDoEEraMarketEntry>& Entries, bool bSkipMilitary)
	{
		TMap<FString, int32> Counts;
		for (const FDoEEraMarketEntry& Entry : Entries)
		{
			if (Entry.Tile && !(bSkipMilitary && Entry.Tile->Military > 0 && Entry.Tile->Category != EDoETileCategory::Wonder))
			{
				Counts.FindOrAdd(Entry.Tile->GetName().RightChop(8)) += Entry.Count;
			}
		}
		return Counts;
	}

	FString DescribePile(const TMap<FString, int32>& Counts)
	{
		TArray<FString> Parts;
		int32 Total = 0;
		for (const TPair<FString, int32>& Pair : Counts)
		{
			Parts.Add(FString::Printf(TEXT("%s %d"), *Pair.Key, Pair.Value));
			Total += Pair.Value;
		}
		Parts.Sort();
		return FString::Printf(TEXT("%d: %s"), Total, *FString::Join(Parts, TEXT(", ")));
	}
}

/**
 * Every Era's Market brings the draft table's 40 tiles (Building 16, Livestock 6, Ship 6, Settlement 5, production
 * Development 6, Wonder 1; the Industrial Era Building 18, Ship 7, Development 8 and no Settlement) on top of its
 * Military tiles, and its own 10 Black Market tiles (#182, docs/content/m1-draft-balance.md).
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStandardEraPilesTest, "DynastyOfEras.Content.Standard.EraPilesMatchTheDraftTable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStandardEraPilesTest::RunTest(const FString& Parameters)
{
	for (const FDraftEraPiles& Draft : DraftEraPiles())
	{
		const FString Path = FString::Printf(TEXT("/Game/Data/Eras/DA_Era_%s.DA_Era_%s"), Draft.Era, Draft.Era);
		const UDoEEraDefinition* Era = LoadObject<UDoEEraDefinition>(nullptr, *Path);
		if (!TestNotNull(FString::Printf(TEXT("%s loads"), Draft.Era), Era))
		{
			continue;
		}
		TestEqual(FString::Printf(TEXT("%s Market, Military tiles aside"), Draft.Era), DescribePile(PileCounts(Era->MarketTiles, true)),
			DescribePile(Draft.Market));
		TestEqual(FString::Printf(TEXT("%s Black Market"), Draft.Era), DescribePile(PileCounts(Era->BlackMarketTiles, false)),
			DescribePile(Draft.BlackMarket));
	}
	return true;
}

#endif
