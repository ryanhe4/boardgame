#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"
#include "Presentation/DoEActionComposer.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	const TCHAR* const TerrainLimitsEras[] = {
		TEXT("/Game/Data/Eras/DA_Era_Ancient.DA_Era_Ancient"),
		TEXT("/Game/Data/Eras/DA_Era_Classical.DA_Era_Classical"),
		TEXT("/Game/Data/Eras/DA_Era_Medieval.DA_Era_Medieval"),
		TEXT("/Game/Data/Eras/DA_Era_Renaissance.DA_Era_Renaissance"),
		TEXT("/Game/Data/Eras/DA_Era_Industrial.DA_Era_Industrial"),
	};

	const TCHAR* const TerrainLimitsGreatPeople[] = {
		TEXT("/Game/Data/GreatPeople/DA_GreatPerson_MasterBuilder.DA_GreatPerson_MasterBuilder"),
		TEXT("/Game/Data/GreatPeople/DA_GreatPerson_Scholar.DA_GreatPerson_Scholar"),
		TEXT("/Game/Data/GreatPeople/DA_GreatPerson_Polymath.DA_GreatPerson_Polymath"),
	};

	const TCHAR* const HarborPath = TEXT("/Game/Data/Tiles/DA_Tile_Harbor.DA_Tile_Harbor");
	const TCHAR* const LibraryPath = TEXT("/Game/Data/Tiles/DA_Tile_Library.DA_Tile_Library");

	TSet<FIntPoint> TerrainLimitsHexSet(const TArray<FIntPoint>& Hexes)
	{
		return TSet<FIntPoint>(Hexes);
	}
}

/**
 * Coast and Mountain (#164): in the standard content only a Ship or the Harbor may go on Coast, and no tile on
 * Mountain. The limits live in the tiles' Allowed Terrain, so every tile the game deals or hands out is checked, and no
 * Great Person's Terrain exception opens Coast or Mountain to a tile category.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStandardTerrainLimitsContentTest, "DynastyOfEras.Content.Standard.CoastOnlyForShipsAndHarborsNothingOnMountain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStandardTerrainLimitsContentTest::RunTest(const FString& Parameters)
{
	const UDoETileDefinition* Harbor = LoadObject<UDoETileDefinition>(nullptr, HarborPath);
	if (!TestNotNull(TEXT("The Harbor loads"), Harbor))
	{
		return false;
	}
	TestTrue(TEXT("The Harbor is Built on Coast"), Harbor->AllowedTerrain.Contains(EDoETerrain::Coast));
	TestTrue(TEXT("The Harbor converts for the rule core"), Harbor->ToTileSpec().IsSet());

	TSet<const UDoETileDefinition*> Tiles;
	bool bHarborInAMarket = false;
	for (const TCHAR* Path : TerrainLimitsEras)
	{
		const UDoEEraDefinition* Era = LoadObject<UDoEEraDefinition>(nullptr, Path);
		if (!TestNotNull(FString::Printf(TEXT("%s loads"), Path), Era))
		{
			return false;
		}
		for (const FDoEEraMarketEntry& Entry : Era->MarketTiles)
		{
			bHarborInAMarket |= Entry.Tile == Harbor && Entry.Count >= 1;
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
	TestTrue(TEXT("The Harbor comes out in an Era's Market"), bHarborInAMarket);

	for (const TCHAR* Path : TerrainLimitsGreatPeople)
	{
		if (const UDoETileDefinition* GreatPerson = LoadObject<UDoETileDefinition>(nullptr, Path))
		{
			Tiles.Add(GreatPerson);
			if (GreatPerson->GreatPersonPassive.Kind == EDoEGreatPersonPassiveKind::TerrainException)
			{
				const EDoETerrain Opened = GreatPerson->GreatPersonPassive.TerrainExceptionTerrain;
				TestTrue(FString::Printf(TEXT("%s opens neither Coast nor Mountain"), *GreatPerson->GetName()),
					Opened != EDoETerrain::Coast && Opened != EDoETerrain::Mountain);
			}
		}
	}

	for (const UDoETileDefinition* Tile : Tiles)
	{
		const FString Name = Tile->GetName();
		TestFalse(FString::Printf(TEXT("%s is not Built on Mountain"), *Name), Tile->AllowedTerrain.Contains(EDoETerrain::Mountain));
		if (Tile->AllowedTerrain.Contains(EDoETerrain::Coast))
		{
			TestTrue(FString::Printf(TEXT("%s, Built on Coast, is a Ship or the Harbor"), *Name),
				Tile->Category == EDoETileCategory::Ship || Tile == Harbor);
		}
	}
	return true;
}

/**
 * The standard tiles' Terrain decides where they go (#164): a Library on Coast is refused with TerrainNotAllowed while
 * the Harbor is Built there, and Build highlights no Mountain hex for either.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStandardTerrainLimitsGameTest, "DynastyOfEras.Content.Standard.CoastAndMountainLimitTheStandardTiles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStandardTerrainLimitsGameTest::RunTest(const FString& Parameters)
{
	UDoETileDefinition* Harbor = LoadObject<UDoETileDefinition>(nullptr, HarborPath);
	UDoETileDefinition* Library = LoadObject<UDoETileDefinition>(nullptr, LibraryPath);
	if (!TestNotNull(TEXT("The Harbor loads"), Harbor) || !TestNotNull(TEXT("The Library loads"), Library))
	{
		return false;
	}

	FDoEGameTestWorld Test(2);
	// Both next to the Capital, so any Tile Value connects.
	const DoE::Rules::FHex Coast(1, 0);
	const DoE::Rules::FHex Mountain(-1, 0);
	for (FDoEMapHex& Hex : Test.GameMode->TerritoryMap->Hexes)
	{
		if (Hex.Q == Coast.Q && Hex.R == Coast.R)
		{
			Hex.Terrain = EDoETerrain::Coast;
		}
		else if (Hex.Q == Mountain.Q && Hex.R == Mountain.R)
		{
			Hex.Terrain = EDoETerrain::Mountain;
		}
	}
	Test.GameMode->Eras[0]->MarketTiles.Add(FDoEEraMarketEntry{ Harbor, 1 });
	Test.GameMode->Eras[0]->MarketTiles.Add(FDoEEraMarketEntry{ Library, 1 });
	if (!TestTrue(TEXT("The game starts"), Test.StartGame()))
	{
		return false;
	}
	ADoEPlayerState* Player = Test.Active();
	DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 2);
	DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 2, 3);
	const int32 Slots = Player->GetRuleModifiers().HoldingAreaSlots;
	const int32 LibrarySlot = Player->GetMutableHoldingArea().Add(Library->GetTileId(), Slots).Get(0);
	const int32 HarborSlot = Player->GetMutableHoldingArea().Add(Harbor->GetTileId(), Slots).Get(0);
	Player->PublishPlayerMirrors();

	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
	TestTrue(TEXT("Action Die 1 is chosen"), Composer->ChooseDie(1));
	TestTrue(TEXT("Build is chosen"), Composer->ChooseAction(EDoEComposedAction::Build));
	TestTrue(TEXT("The Library's slot is chosen"), Composer->ChooseHoldingAreaSlot(LibrarySlot));
	const TSet<FIntPoint> ForLibrary = TerrainLimitsHexSet(Composer->GetHighlightedHexes());
	TestTrue(TEXT("Some hex is highlighted for the Library"), ForLibrary.Num() > 0);
	TestFalse(TEXT("The Coast hex is not highlighted for the Library"), ForLibrary.Contains(FIntPoint(Coast.Q, Coast.R)));
	TestFalse(TEXT("The Mountain hex is not highlighted for the Library"), ForLibrary.Contains(FIntPoint(Mountain.Q, Mountain.R)));
	Composer->Back();
	TestTrue(TEXT("The Harbor's slot is chosen"), Composer->ChooseHoldingAreaSlot(HarborSlot));
	const TSet<FIntPoint> ForHarbor = TerrainLimitsHexSet(Composer->GetHighlightedHexes());
	TestTrue(TEXT("The Coast hex is highlighted for the Harbor"), ForHarbor.Contains(FIntPoint(Coast.Q, Coast.R)));
	TestFalse(TEXT("The Mountain hex is not highlighted for the Harbor"), ForHarbor.Contains(FIntPoint(Mountain.Q, Mountain.R)));
	Composer->Back();

	FDoEActionTargetData LibraryOnCoast = Test.Die(1);
	LibraryOnCoast.HoldingAreaSlot = LibrarySlot;
	LibraryOnCoast.SetTargetHex(Coast);
	TestEqual(TEXT("A Library on Coast is refused"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, LibraryOnCoast.MakeHandle()).Rejection, EDoEActionRejection::TerrainNotAllowed);

	FDoEActionTargetData HarborOnMountain = Test.Die(1);
	HarborOnMountain.HoldingAreaSlot = HarborSlot;
	HarborOnMountain.SetTargetHex(Mountain);
	TestEqual(TEXT("A Harbor on Mountain is refused"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, HarborOnMountain.MakeHandle()).Rejection, EDoEActionRejection::TerrainNotAllowed);

	FDoEActionTargetData HarborOnCoast = Test.Die(1);
	HarborOnCoast.HoldingAreaSlot = HarborSlot;
	HarborOnCoast.SetTargetHex(Coast);
	TestTrue(TEXT("A Harbor is Built on Coast"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, HarborOnCoast.MakeHandle()).IsActivated());
	const DoE::Rules::FPlacedTile* Built = Player->GetTerritory()->GetTile(Coast);
	TestTrue(TEXT("The Harbor stands on the Coast"), Built && Built->TileId == Harbor->GetTileId());
	return true;
}

#endif
