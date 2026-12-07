#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"
#include "Presentation/DoEActionComposer.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** Adds a Development with the Cattle Trait (a Livestock) to the game. Call before StartDynastyGame. */
	UDoETileDefinition* AddLivestockPlacementCattle(const FDoEGameTestWorld& Test)
	{
		UDoETileDefinition* Cattle = Test.AddTile(TEXT("Cattle"), EDoETileCategory::Development);
		Cattle->TraitTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Tile.Trait.Livestock.Cattle")));
		return Cattle;
	}

	/** Puts the tile into the active Player's Holding Area and sets Action Die 1 to 1. Returns the tile's slot. */
	int32 HoldForLivestockPlacement(ADoEPlayerState* Player, const UDoETileDefinition* Tile)
	{
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 1);
		const int32 Slot = Player->GetMutableHoldingArea().Add(Tile->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots).Get(0);
		Player->PublishPlayerMirrors();
		return Slot;
	}

	EDoEActionRejection BuildForLivestockPlacement(const FDoEGameTestWorld& Test, ADoEPlayerState* Player, int32 Slot,
		const DoE::Rules::FHex& Hex)
	{
		FDoEActionTargetData Build = Test.Die(1);
		Build.HoldingAreaSlot = Slot;
		Build.SetTargetHex(Hex);
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle()).Rejection;
	}
}

/**
 * A Livestock goes only on a hex outside every City Ring (#173): next to the Capital it is refused, while out of the
 * Capital's ring, connected through a Farm, it is Built.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELivestockOutsideCityRingTest, "DynastyOfEras.Game.GameMode.Livestock.BuiltOnlyOutsideCityRings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELivestockOutsideCityRingTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Cattle = AddLivestockPlacementCattle(Test);
	if (!TestTrue(TEXT("The game starts"), Test.StartGame()))
	{
		return false;
	}
	ADoEPlayerState* Player = Test.Active();
	const UDoETileDefinition* Farm = Test.GameMode->Eras[0]->MarketTiles[0].Tile;
	FDoEGameTestWorld::Place(Player, Farm, DoE::Rules::FHex(2, 0));
	const int32 Slot = HoldForLivestockPlacement(Player, Cattle);

	TestEqual(TEXT("Cattle in the Capital's City Ring is refused"),
		BuildForLivestockPlacement(Test, Player, Slot, DoE::Rules::FHex(1, 0)), EDoEActionRejection::LivestockInCityRing);
	TestEqual(TEXT("Cattle outside every City Ring is Built"),
		BuildForLivestockPlacement(Test, Player, Slot, DoE::Rules::FHex(3, 0)), EDoEActionRejection::None);
	const DoE::Rules::FPlacedTile* Built = Player->GetTerritory()->GetTile(DoE::Rules::FHex(3, 0));
	TestTrue(TEXT("The Cattle stands outside the ring"), Built && Built->TileId == Cattle->GetTileId());
	return true;
}

/**
 * A Settlement whose City Ring would hold a Livestock is refused (#173); one whose ring holds none is Built.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELivestockKeepsSettlementAwayTest, "DynastyOfEras.Game.GameMode.Livestock.SettlementRingHoldsNoLivestock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELivestockKeepsSettlementAwayTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Cattle = AddLivestockPlacementCattle(Test);
	const UDoETileDefinition* Village = Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
	if (!TestTrue(TEXT("The game starts"), Test.StartGame()))
	{
		return false;
	}
	ADoEPlayerState* Player = Test.Active();
	const UDoETileDefinition* Farm = Test.GameMode->Eras[0]->MarketTiles[0].Tile;
	// Farms with Tile Value 1 connect both candidate hexes, three hexes from the Capital; the Cattle touches only one.
	FDoEGameTestWorld::Place(Player, Farm, DoE::Rules::FHex(2, 0));
	FDoEGameTestWorld::Place(Player, Farm, DoE::Rules::FHex(1, 1));
	FDoEGameTestWorld::Place(Player, Cattle, DoE::Rules::FHex(3, 0));
	const int32 Slot = HoldForLivestockPlacement(Player, Village);

	TestEqual(TEXT("A Settlement next to the Cattle is refused"),
		BuildForLivestockPlacement(Test, Player, Slot, DoE::Rules::FHex(3, -1)), EDoEActionRejection::CityRingHoldsLivestock);
	TestEqual(TEXT("A Settlement whose ring holds no Livestock is Built"),
		BuildForLivestockPlacement(Test, Player, Slot, DoE::Rules::FHex(1, 2)), EDoEActionRejection::None);
	return true;
}

/** Build highlighting follows the Livestock rule (#173): no City Ring hex for a Livestock, no hex next to one for a Settlement. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELivestockHighlightTest, "DynastyOfEras.Game.GameMode.Livestock.HighlightFollowsTheRule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELivestockHighlightTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Cattle = AddLivestockPlacementCattle(Test);
	const UDoETileDefinition* Village = Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
	if (!TestTrue(TEXT("The game starts"), Test.StartGame()))
	{
		return false;
	}
	ADoEPlayerState* Player = Test.Active();
	const UDoETileDefinition* Farm = Test.GameMode->Eras[0]->MarketTiles[0].Tile;
	FDoEGameTestWorld::Place(Player, Farm, DoE::Rules::FHex(2, 0));
	FDoEGameTestWorld::Place(Player, Cattle, DoE::Rules::FHex(3, 0));
	const int32 CattleSlot = HoldForLivestockPlacement(Player, Cattle);
	const int32 VillageSlot = HoldForLivestockPlacement(Player, Village);

	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
	TestTrue(TEXT("Action Die 1 is chosen"), Composer->ChooseDie(1));
	TestTrue(TEXT("Build is chosen"), Composer->ChooseAction(EDoEComposedAction::Build));
	TestTrue(TEXT("The Cattle's slot is chosen"), Composer->ChooseHoldingAreaSlot(CattleSlot));
	const TArray<FIntPoint> ForCattle = Composer->GetHighlightedHexes();
	TestTrue(TEXT("A hex outside every City Ring is highlighted for the Cattle"), ForCattle.Contains(FIntPoint(3, -1)));
	for (const DoE::Rules::FHex& Ring : DoE::Rules::FTerritory::Center().Neighbors())
	{
		TestFalse(TEXT("No hex of the Capital's City Ring is highlighted for the Cattle"), ForCattle.Contains(FIntPoint(Ring.Q, Ring.R)));
	}
	TestEqual(TEXT("The composer gives the reason for a ring hex"), Composer->GetHexOption(1, 0).Rejection,
		EDoEActionRejection::LivestockInCityRing);
	Composer->Back();

	TestTrue(TEXT("The Village's slot is chosen"), Composer->ChooseHoldingAreaSlot(VillageSlot));
	TestFalse(TEXT("The hex next to the Cattle is not highlighted for the Village"),
		Composer->GetHighlightedHexes().Contains(FIntPoint(3, -1)));
	TestEqual(TEXT("The composer gives the reason for the hex next to the Cattle"), Composer->GetHexOption(3, -1).Rejection,
		EDoEActionRejection::CityRingHoldsLivestock);
	return true;
}

#endif
