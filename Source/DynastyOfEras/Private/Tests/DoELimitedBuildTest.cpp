#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** Where the Builder goes: east of the Capital, with Tile Value 1. */
	const FHex BuilderHex(1, 0);
	/** Touches the Builder and no other tile: with Tile Value 1 next to it, only 6, 1 and 2 connect for an Action Die. */
	const FHex FarHex(2, 0);

	/** A Building type whose Build Effect is LimitedBuilds limited Builds. Call before StartGame. */
	UDoETileDefinition* AddBuilder(const FDoEGameTestWorld& Test, int32 LimitedBuilds = 1)
	{
		UDoETileDefinition* Builder = Test.AddTile(TEXT("Builder"), EDoETileCategory::Building);
		Builder->LimitedBuilds = LimitedBuilds;
		return Builder;
	}

	UDoETileDefinition* FarmOf(const FDoEGameTestWorld& Test)
	{
		return Test.GameMode->Eras[0]->MarketTiles[0].Tile;
	}

	/** The active Player Builds Builder east of the Capital with Action Die 1 set to 1, so its Tile Value is 1. */
	FDoEActionResult BuildBuilder(const FDoEGameTestWorld& Test, const UDoETileDefinition* Builder)
	{
		FDoEGameTestWorld::ClaimGoldenAge(Test.Active(), EDoEGoldenAgeChoice::Gold);
		DoE::GAS::SetActionDie(*Test.Active()->GetAbilitySystemComponent(), 1, 1);
		return Test.BuildNextToCapital(Builder, false, BuilderHex);
	}

	/** Puts a tile of this type into the Player's Holding Area. */
	void Hold(ADoEPlayerState* Player, const UDoETileDefinition* Tile)
	{
		Player->GetMutableHoldingArea().Add(Tile->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
		Player->PublishPlayerMirrors();
	}

	/** A limited Build request for the tile in Holding Area Slot on Hex, with the chosen Tile Value. */
	FDoEActionTargetData LimitedBuild(const FHex& Hex, int32 TileValue, int32 Slot = 1)
	{
		FDoEActionTargetData Data;
		Data.HoldingAreaSlot = Slot;
		Data.SetTargetHex(Hex);
		Data.TileValue = TileValue;
		return Data;
	}

	FDoEActionResult SendLimitedBuild(ADoEPlayerState* Player, const FDoEActionTargetData& Data)
	{
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_LimitedBuild, Data.MakeHandle());
	}

	/** The limited Builds among the pending actions the progress shows. */
	int32 LimitedBuildsLeft(const FDoEGameTestWorld& Test)
	{
		int32 Count = 0;
		for (const FDoEPendingAction& Action : Test.GameState->GetProgress().PendingActions)
		{
			Count += Action.Kind == EDoEPendingActionKind::LimitedBuild ? 1 : 0;
		}
		return Count;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedBuildSkipsTileValueTest, "DynastyOfEras.Game.GameMode.LimitedBuild.BuildsWithChosenTileValueWithoutConnection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedBuildSkipsTileValueTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Builder = AddBuilder(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();

	if (!TestTrue(TEXT("The active Player Builds the Builder with Action Die 1"), BuildBuilder(Test, Builder).IsActivated()))
	{
		return false;
	}
	TestTrue(TEXT("Its limited Build keeps the turn although the Lap's Action Die is spent"), Test.Active() == Player);
	TestEqual(TEXT("The progress lists one limited Build"), LimitedBuildsLeft(Test), 1);

	Hold(Player, FarmOf(Test));
	TestTrue(TEXT("The limited Build places the Farm with a Tile Value 3 apart from its only neighbor's"),
		SendLimitedBuild(Player, LimitedBuild(FarHex, 4)).IsActivated());
	const DoE::Rules::FPlacedTile* Built = Player->GetTerritory()->GetTile(FarHex);
	if (TestNotNull(TEXT("The Farm is on the Territory"), Built))
	{
		TestEqual(TEXT("Its Tile Value is the one chosen"), Built->TileValue.Get(0), 4);
	}
	TestTrue(TEXT("The Holding Area slot is emptied"), Player->GetHoldingArea().GetSlot(1).IsNone());
	TestFalse(TEXT("The limited Build spends no Action Die"), Test.HasTag(Player, DoE::Tags::State_ActionDie_2_Used));
	TestFalse(TEXT("Using the last pending action passes the turn"), Test.Active() == Player);
	return true;
}

#endif
