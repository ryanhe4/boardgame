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
	/** The Holding Area slot the tiles held besides the Builder start from. */
	constexpr int32 FirstHeldSlot = 2;

	/** A Building type whose Build Effect is LimitedBuilds limited Builds. Call before StartGame. */
	UDoETileDefinition* AddBuilder(const FDoEGameTestWorld& Test, int32 LimitedBuilds = 1, const TCHAR* Name = TEXT("Builder"))
	{
		UDoETileDefinition* Builder = Test.AddTile(Name, EDoETileCategory::Building);
		Builder->LimitedBuilds = LimitedBuilds;
		return Builder;
	}

	UDoETileDefinition* FarmOf(const FDoEGameTestWorld& Test)
	{
		return Test.GameMode->Eras[0]->MarketTiles[0].Tile;
	}

	/** Puts a tile of this type into the Player's Holding Area. */
	void Hold(ADoEPlayerState* Player, const UDoETileDefinition* Tile)
	{
		Player->GetMutableHoldingArea().Add(Tile->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
		Player->PublishPlayerMirrors();
	}

	/** Puts a tile of this type into Holding Area Slot in place of what it held. */
	void HoldInSlot(ADoEPlayerState* Player, const UDoETileDefinition* Tile, int32 Slot)
	{
		DoE::Rules::FHoldingArea& HoldingArea = Player->GetMutableHoldingArea();
		TArray<FName> Slots;
		for (int32 Index = 1; Index <= Player->GetRuleModifiers().HoldingAreaSlots; ++Index)
		{
			Slots.Add(Index == Slot ? Tile->GetTileId() : HoldingArea.GetSlot(Index));
		}
		HoldingArea = DoE::Rules::FHoldingArea::FromSlots(Slots);
		Player->PublishPlayerMirrors();
	}

	/**
	 * The active Player, holding Builder in slot 1 and Held from slot 2 on, Builds Builder at Hex with Action Die 1 set to
	 * 1, so its Tile Value is 1. Returns the Build's result.
	 */
	FDoEActionResult BuildBuilder(const FDoEGameTestWorld& Test, const UDoETileDefinition* Builder,
		TArray<const UDoETileDefinition*> Held = {}, const FHex& Hex = BuilderHex)
	{
		ADoEPlayerState* Player = Test.Active();
		FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
		Hold(Player, Builder);
		for (const UDoETileDefinition* Tile : Held)
		{
			Hold(Player, Tile);
		}
		const int32 Die = FDoEGameTestWorld::HasTag(Player, DoE::Tags::State_ActionDie_1_Used) ? 2 : 1;
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), Die, 1);
		FDoEActionTargetData Build = FDoEGameTestWorld::Die(Die);
		Build.HoldingAreaSlot = 1;
		Build.SetTargetHex(Hex);
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle());
	}

	/** A limited Build request for the tile in Holding Area Slot on Hex, with the chosen Tile Value. */
	FDoEActionTargetData LimitedBuild(const FHex& Hex, int32 TileValue, int32 Slot = FirstHeldSlot)
	{
		FDoEActionTargetData Data;
		Data.HoldingAreaSlot = Slot;
		Data.SetTargetHex(Hex);
		Data.bLimitedAction = true;
		Data.TileValue = TileValue;
		return Data;
	}

	FDoEActionResult SendLimitedBuild(ADoEPlayerState* Player, const FDoEActionTargetData& Data)
	{
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Data.MakeHandle());
	}

	FDoEActionResult DeclineLimitedBuild(ADoEPlayerState* Player)
	{
		FDoEActionTargetData Decline;
		Decline.DeclinedAction = EDoEPendingActionKind::LimitedBuild;
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_DeclinePendingAction, Decline.MakeHandle());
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

	DoE::Rules::FPlayerStock StockOf(const ADoEPlayerState* Player)
	{
		return DoE::GAS::GetStock(*Player->GetAbilitySystemComponent());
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

	if (!TestTrue(TEXT("The active Player Builds the Builder with Action Die 1"), BuildBuilder(Test, Builder, { FarmOf(Test) }).IsActivated()))
	{
		return false;
	}
	TestTrue(TEXT("Its limited Build keeps the turn although the Lap's Action Die is spent"), Test.Active() == Player);
	TestEqual(TEXT("The progress lists one limited Build"), LimitedBuildsLeft(Test), 1);

	TestTrue(TEXT("The limited Build places the Farm with a Tile Value 3 apart from its only neighbor's"),
		SendLimitedBuild(Player, LimitedBuild(FarHex, 4)).IsActivated());
	const DoE::Rules::FPlacedTile* Built = Player->GetTerritory()->GetTile(FarHex);
	if (TestNotNull(TEXT("The Farm is on the Territory"), Built))
	{
		TestEqual(TEXT("Its Tile Value is the one chosen"), Built->TileValue.Get(0), 4);
	}
	TestTrue(TEXT("The Holding Area slot is emptied"), Player->GetHoldingArea().GetSlot(FirstHeldSlot).IsNone());
	TestFalse(TEXT("The limited Build spends no Action Die"), Test.HasTag(Player, DoE::Tags::State_ActionDie_2_Used));
	TestFalse(TEXT("Using the last pending action passes the turn"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedBuildKeepsOtherConditionsTest, "DynastyOfEras.Game.GameMode.LimitedBuild.KeepsEveryOtherBuildCondition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedBuildKeepsOtherConditionsTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Builder = AddBuilder(Test);
	UDoETileDefinition* Village = Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
	UDoETileDefinition* Quarry = Test.AddTile(TEXT("Quarry"), EDoETileCategory::Development);
	Quarry->Cost.Gold = 50;
	UDoETileDefinition* Harbor = Test.AddTile(TEXT("Harbor"), EDoETileCategory::Building);
	Harbor->AllowedTerrain = { EDoETerrain::Coast };
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	if (!TestTrue(TEXT("The Builder is Built"), BuildBuilder(Test, Builder, { FarmOf(Test), Village }).IsActivated()))
	{
		return false;
	}
	// Slots: 2 Farm, 3 Village; slot 3 then takes the Quarry, then the Harbor.

	TestEqual(TEXT("It must still touch one of the Player's tiles"), SendLimitedBuild(Player, LimitedBuild(FHex(3, 0), 1)).Rejection,
		EDoEActionRejection::NoConnectingNeighbor);
	TestEqual(TEXT("A Settlement keeps its distance from the others"), SendLimitedBuild(Player, LimitedBuild(FarHex, 1, 3)).Rejection,
		EDoEActionRejection::SettlementTooClose);
	HoldInSlot(Player, Quarry, 3);
	TestEqual(TEXT("The tile's cost is paid"), SendLimitedBuild(Player, LimitedBuild(FarHex, 1, 3)).Rejection, EDoEActionRejection::CannotAfford);
	HoldInSlot(Player, Harbor, 3);
	TestEqual(TEXT("The tile's Terrain is kept"), SendLimitedBuild(Player, LimitedBuild(FarHex, 1, 3)).Rejection,
		EDoEActionRejection::TerrainNotAllowed);
	TestEqual(TEXT("A Tile Value of 0 is refused"), SendLimitedBuild(Player, LimitedBuild(FarHex, 0)).Rejection, EDoEActionRejection::InvalidTileValue);
	TestEqual(TEXT("A Tile Value of 7 is refused"), SendLimitedBuild(Player, LimitedBuild(FarHex, 7)).Rejection, EDoEActionRejection::InvalidTileValue);
	FDoEActionTargetData Adjusted = LimitedBuild(FarHex, 3);
	Adjusted.DieSteps = 1;
	TestEqual(TEXT("No die is adjusted"), SendLimitedBuild(Player, Adjusted).Rejection, EDoEActionRejection::InvalidDieAdjustment);
	TestEqual(TEXT("The refused requests leave the limited Build pending"), LimitedBuildsLeft(Test), 1);
	TestTrue(TEXT("The turn goes on"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedBuildWithoutOneTest, "DynastyOfEras.Game.GameMode.LimitedBuild.RequestWithoutOneIsRejected",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedBuildWithoutOneTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
	Hold(Player, FarmOf(Test));

	TestEqual(TEXT("A limited Build needs one pending"), SendLimitedBuild(Player, LimitedBuild(BuilderHex, 3, 1)).Rejection,
		EDoEActionRejection::NoLimitedAction);
	TestEqual(TEXT("Declining one needs one pending"), DeclineLimitedBuild(Player).Rejection, EDoEActionRejection::NoLimitedAction);
	TestTrue(TEXT("The Farm stays held"), Player->GetHoldingArea().GetSlot(1) == FarmOf(Test)->GetTileId());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedBuildChainTest, "DynastyOfEras.Game.GameMode.LimitedBuild.ChainsBuildEffectAndMovesLeader",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedBuildChainTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Builder = AddBuilder(Test);
	UDoETileDefinition* Mason = AddBuilder(Test, 1, TEXT("Mason"));
	Mason->BuildEffect.Food = 2;
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	if (!TestTrue(TEXT("The Builder is Built"), BuildBuilder(Test, Builder, { Mason, FarmOf(Test) }).IsActivated()))
	{
		return false;
	}
	const int32 FoodBefore = StockOf(Player).Resources.Food;

	TestTrue(TEXT("The limited Build places the Mason"), SendLimitedBuild(Player, LimitedBuild(FarHex, 5)).IsActivated());
	TestEqual(TEXT("The Mason's Build Effect resources are gained"), StockOf(Player).Resources.Food, FoodBefore + 2);
	TestEqual(TEXT("The Mason's Build Effect leaves a new limited Build"), LimitedBuildsLeft(Test), 1);
	TestTrue(TEXT("The Leader moves onto the Mason"), Player->GetTerritory()->GetLeaderHex() == FarHex);
	TestTrue(TEXT("The turn goes on"), Test.Active() == Player);

	const FHex Next(3, 0);
	TestTrue(TEXT("The chained limited Build places the Farm"), SendLimitedBuild(Player, LimitedBuild(Next, 2, 3)).IsActivated());
	TestTrue(TEXT("The Leader moves onto the Farm"), Player->GetTerritory()->GetLeaderHex() == Next);
	TestFalse(TEXT("Then the turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedBuildCityCompletionTest, "DynastyOfEras.Game.GameMode.LimitedBuild.CompletesACityLikeABuild",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedBuildCityCompletionTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Builder = AddBuilder(Test);
	const UDoETileDefinition* Village = Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
	Test.ScoreOnlyPassives();
	Test.GameMode->Scoring->CityCompletionVictoryPoints = { 10, 10, 10, 10, 10 };
	Test.GameMode->Scoring->EraPioneerVictoryPoints = { 5, 5, 5, 5 };
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	// A Village at (3, 0) on the map's edge: its City Ring is (3, -1) and (2, 1), with Farms, and FarHex, left to the limited Build.
	FDoEGameTestWorld::Place(Player, Village, FHex(3, 0));
	for (const FHex& Hex : { FHex(3, -1), FHex(2, 1) })
	{
		FDoEGameTestWorld::Place(Player, FarmOf(Test), Hex);
	}
	if (!TestTrue(TEXT("The Builder is Built"), BuildBuilder(Test, Builder, { FarmOf(Test) }).IsActivated()))
	{
		return false;
	}
	const int32 PointsBefore = StockOf(Player).VictoryPoints;

	TestTrue(TEXT("The limited Build fills the Village's last ring hex"), SendLimitedBuild(Player, LimitedBuild(FarHex, 6)).IsActivated());
	TestEqual(TEXT("It scores the City Completion and the Era Pioneer bonus"), StockOf(Player).VictoryPoints, PointsBefore + 15);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedBuildDeclineTest, "DynastyOfEras.Game.GameMode.LimitedBuild.DeclineDiscardsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedBuildDeclineTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Builder = AddBuilder(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	if (!TestTrue(TEXT("The Builder is Built"), BuildBuilder(Test, Builder, { FarmOf(Test) }).IsActivated()))
	{
		return false;
	}

	TestTrue(TEXT("The Player declines the limited Build"), DeclineLimitedBuild(Player).IsActivated());
	TestTrue(TEXT("The Farm stays held"), Player->GetHoldingArea().GetSlot(FirstHeldSlot) == FarmOf(Test)->GetTileId());
	TestFalse(TEXT("The turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedBuildTimeoutTest, "DynastyOfEras.Game.GameMode.LimitedBuild.TimeoutDiscardsItWithoutGrow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedBuildTimeoutTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Builder = AddBuilder(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	if (!TestTrue(TEXT("The Builder is Built"), BuildBuilder(Test, Builder, { FarmOf(Test) }).IsActivated()))
	{
		return false;
	}
	const DoE::Rules::FPlayerStock StockBefore = StockOf(Player);

	Test.AdvanceTimers(0.f);
	Test.AdvanceTimers(Test.GameMode->ActionTimeLimitSeconds + 1.f);
	TestFalse(TEXT("When the limited Build's time runs out the turn passes"), Test.Active() == Player);
	TestTrue(TEXT("The lost limited Build is not turned into a Grow"), StockOf(Player) == StockBefore);
	TestTrue(TEXT("The Farm stays held"), Player->GetHoldingArea().GetSlot(FirstHeldSlot) == FarmOf(Test)->GetTileId());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedBuildEmptyHoldingAreaTest, "DynastyOfEras.Game.GameMode.LimitedBuild.LostWithNothingToBuild",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedBuildEmptyHoldingAreaTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Builder = AddBuilder(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();

	TestTrue(TEXT("The Builder is Built from an otherwise empty Holding Area"), BuildBuilder(Test, Builder).IsActivated());
	TestEqual(TEXT("With no tile to Build the limited Build is lost"), LimitedBuildsLeft(Test), 0);
	TestFalse(TEXT("The turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedBuildNoHexTest, "DynastyOfEras.Game.GameMode.LimitedBuild.LostWithNowhereToBuild",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedBuildNoHexTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Builder = AddBuilder(Test);
	UDoETileDefinition* Harbor = Test.AddTile(TEXT("Harbor"), EDoETileCategory::Building);
	Harbor->AllowedTerrain = { EDoETerrain::Coast };
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();

	TestTrue(TEXT("The Builder is Built holding only a tile for Coast, which the map lacks"), BuildBuilder(Test, Builder, { Harbor }).IsActivated());
	TestEqual(TEXT("With nowhere to Build the limited Build is lost"), LimitedBuildsLeft(Test), 0);
	TestFalse(TEXT("The turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedBuildAfterFreeActionTest, "DynastyOfEras.Game.GameMode.LimitedBuild.WaitsForFreeActionChosenFirst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedBuildAfterFreeActionTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoETileDefinition* Builder = AddBuilder(Test);
	Builder->FreeActions = 1;
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const int32 Sector = [&Test]() -> int32
	{
		for (int32 Candidate = 1; Candidate <= 6; ++Candidate)
		{
			if (Test.GameState->GetMarketSector(Candidate).Contains(FName(TEXT("Farm"))))
			{
				return Candidate;
			}
		}
		return INDEX_NONE;
	}();
	if (!TestTrue(TEXT("The Market offers a Farm"), Sector != INDEX_NONE))
	{
		return false;
	}

	TestTrue(TEXT("The Builder is Built from an otherwise empty Holding Area"), BuildBuilder(Test, Builder).IsActivated());
	TestEqual(TEXT("The limited Build waits while the Free Action may still bring a tile"), LimitedBuildsLeft(Test), 1);

	FDoEActionTargetData Acquire;
	Acquire.bFreeAction = true;
	Acquire.FreeActionValue = Sector;
	Acquire.MarketSector = Sector;
	Acquire.MarketTile = TEXT("Farm");
	TestTrue(TEXT("The Free Action Acquires a Farm"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Acquire, Acquire.MakeHandle()).IsActivated());
	TestEqual(TEXT("The limited Build is still pending"), LimitedBuildsLeft(Test), 1);
	TestTrue(TEXT("The limited Build places the Farm"), SendLimitedBuild(Player, LimitedBuild(FarHex, 6, 1)).IsActivated());
	TestFalse(TEXT("Then the turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedBuildBonusLapTest, "DynastyOfEras.Game.GameMode.LimitedBuild.UsableInBonusLap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedBuildBonusLapTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Builder = AddBuilder(Test);
	ADoEPlayerState* Player = Test.PlayToBonusLap();
	if (!TestNotNull(TEXT("The first Player takes a Bonus Lap turn"), Player))
	{
		return false;
	}
	if (!TestTrue(TEXT("The Bonus Lap turn Builds the Builder with the new die"), BuildBuilder(Test, Builder, { FarmOf(Test) }).IsActivated()))
	{
		return false;
	}
	TestEqual(TEXT("The Builder gives a limited Build"), LimitedBuildsLeft(Test), 1);
	TestTrue(TEXT("The limited Build places the Farm in the Bonus Lap"), SendLimitedBuild(Player, LimitedBuild(FarHex, 3)).IsActivated());
	TestTrue(TEXT("The Farm is on the Territory"), Player->GetTerritory()->GetTile(FarHex) != nullptr);
	return true;
}

#endif
