#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** Copies of the Temple, a Building, in the Ancient Era's Market tiles: enough that the deal puts some in the Market. */
	constexpr int32 LimitedAcquireTempleCopies = 12;

	/**
	 * Adds the Temple (a Building) to the Ancient Market, and a Library, a Building whose Build Effect is a limited
	 * Acquire of a Building. Returns the Library. Call before StartDynastyGame.
	 */
	UDoETileDefinition* AddLimitedAcquireContent(const FDoEGameTestWorld& Test, EDoETileCategory Allowed = EDoETileCategory::Building)
	{
		Test.AddTile(TEXT("Temple"), EDoETileCategory::Building);
		Test.GameMode->Eras[0]->MarketTiles.Last().Count = LimitedAcquireTempleCopies;
		UDoETileDefinition* Library = Test.AddTile(TEXT("Library"), EDoETileCategory::Building);
		// The Library is Built from the Holding Area: it belongs to the last Era's Market, which these tests never deal.
		Test.GameMode->Eras.Last()->MarketTiles.Add(Test.GameMode->Eras[0]->MarketTiles.Pop());
		Library->LimitedAcquireCategories = { Allowed };
		return Library;
	}

	/** The first Market Sector holding TileId, or INDEX_NONE if none does. */
	int32 FindLimitedAcquireSector(const FDoEGameTestWorld& Test, FName TileId)
	{
		for (int32 Sector = 1; Sector <= 6; ++Sector)
		{
			if (Test.GameState->GetMarketSector(Sector).Contains(TileId))
			{
				return Sector;
			}
		}
		return INDEX_NONE;
	}

	/** A limited Acquire request: TileId from Sector, discarding DiscardSlot. */
	FDoEActionTargetData LimitedAcquire(int32 Sector, FName TileId, int32 DiscardSlot = 0)
	{
		FDoEActionTargetData Data;
		Data.bLimitedAction = true;
		Data.MarketSector = static_cast<uint8>(Sector);
		Data.MarketTile = TileId;
		Data.HoldingAreaSlot = static_cast<uint8>(DiscardSlot);
		return Data;
	}

	FDoEActionResult TakeLimitedAcquire(ADoEPlayerState* Player, const FDoEActionTargetData& Data)
	{
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Acquire, Data.MakeHandle());
	}

	const TArray<FDoEPendingAction>& PendingOf(const FDoEGameTestWorld& Test)
	{
		return Test.GameState->GetProgress().PendingActions;
	}

	float PopulationOfLimited(const ADoEPlayerState* Player)
	{
		return FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetPopulationAttribute());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedAcquireTakesTest, "DynastyOfEras.Game.GameMode.LimitedAcquire.TakesAnAllowedTileFromAnySector",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedAcquireTakesTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Library = AddLimitedAcquireContent(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const int32 Sector = FindLimitedAcquireSector(Test, TEXT("Temple"));
	if (!TestTrue(TEXT("The Market offers a Temple"), Sector != INDEX_NONE)
		|| !TestTrue(TEXT("The Player Builds the Library with Action Die 1"), Test.BuildNextToCapital(Library).IsActivated()))
	{
		return false;
	}
	TestTrue(TEXT("The limited Acquire keeps the turn"), Test.Active() == Player);
	if (!TestEqual(TEXT("The progress lists one pending action"), PendingOf(Test).Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("It is a limited Acquire"), PendingOf(Test)[0].Kind, EDoEPendingActionKind::LimitedAcquire);
	TestEqual(TEXT("It targets Buildings"), PendingOf(Test)[0].TargetCategories, TArray<EDoETileCategory>{ EDoETileCategory::Building });

	const int32 SectorTilesBefore = Test.GameState->GetMarketSector(Sector).Num();
	TestTrue(TEXT("The Player takes a Temple, whatever the Sector"), TakeLimitedAcquire(Player, LimitedAcquire(Sector, TEXT("Temple"))).IsActivated());
	TestEqual(TEXT("The Temple is in the Holding Area"), Player->GetHoldingArea().GetSlot(1), FName(TEXT("Temple")));
	TestEqual(TEXT("The Temple leaves the Market"), Test.GameState->GetMarketSector(Sector).Num(), SectorTilesBefore - 1);
	TestFalse(TEXT("Action Die 2 is not marked used"), Test.HasTag(Player, DoE::Tags::State_ActionDie_2_Used));
	TestFalse(TEXT("With nothing left waiting, the turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedAcquireRejectsTest, "DynastyOfEras.Game.GameMode.LimitedAcquire.RefusesATileNotAllowed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedAcquireRejectsTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Library = AddLimitedAcquireContent(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const int32 FarmSector = FindLimitedAcquireSector(Test, TEXT("Farm"));
	if (!TestTrue(TEXT("The Market offers a Farm"), FarmSector != INDEX_NONE))
	{
		return false;
	}
	TestEqual(TEXT("No limited Acquire is left before the Library is Built"),
		TakeLimitedAcquire(Player, LimitedAcquire(FarmSector, TEXT("Farm"))).Rejection, EDoEActionRejection::NoLimitedAction);
	if (!TestTrue(TEXT("The Player Builds the Library"), Test.BuildNextToCapital(Library).IsActivated()))
	{
		return false;
	}
	TestEqual(TEXT("A Development is not a Building"), TakeLimitedAcquire(Player, LimitedAcquire(FarmSector, TEXT("Farm"))).Rejection,
		EDoEActionRejection::TileNotAllowed);
	FDoEActionTargetData Grow;
	Grow.bLimitedAction = true;
	TestEqual(TEXT("A limited Acquire cannot pay for a Grow"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Grow, Grow.MakeHandle()).Rejection, EDoEActionRejection::NotALimitedAction);
	FDoEActionTargetData Both = LimitedAcquire(FarmSector, TEXT("Farm"));
	Both.bFreeAction = true;
	Both.FreeActionValue = static_cast<uint8>(FarmSector);
	TestEqual(TEXT("A request cannot be both a Free Action and a limited action"), TakeLimitedAcquire(Player, Both).Rejection,
		EDoEActionRejection::NotALimitedAction);
	TestEqual(TEXT("The limited Acquire still waits"), PendingOf(Test).Num(), 1);
	TestTrue(TEXT("The turn stays"), Test.Active() == Player);
	TestTrue(TEXT("The Holding Area stays empty"), Player->GetHoldingArea().GetSlot(1).IsNone());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedAcquireFullHoldingAreaTest, "DynastyOfEras.Game.GameMode.LimitedAcquire.DiscardsFromAFullHoldingArea",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedAcquireFullHoldingAreaTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Library = AddLimitedAcquireContent(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const int32 Sector = FindLimitedAcquireSector(Test, TEXT("Temple"));
	if (!TestTrue(TEXT("The Market offers a Temple"), Sector != INDEX_NONE)
		|| !TestTrue(TEXT("The Player Builds the Library"), Test.BuildNextToCapital(Library).IsActivated()))
	{
		return false;
	}
	FDoEGameTestWorld::FillHoldingArea(Player);
	TestEqual(TEXT("A full Holding Area needs a slot to discard"), TakeLimitedAcquire(Player, LimitedAcquire(Sector, TEXT("Temple"))).Rejection,
		EDoEActionRejection::HoldingAreaFull);
	TestTrue(TEXT("Discarding slot 2 takes the Temple"), TakeLimitedAcquire(Player, LimitedAcquire(Sector, TEXT("Temple"), 2)).IsActivated());
	TestEqual(TEXT("The Temple takes the discarded slot"), Player->GetHoldingArea().GetSlot(2), FName(TEXT("Temple")));
	TestFalse(TEXT("The turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedAcquireDeclineTest, "DynastyOfEras.Game.GameMode.LimitedAcquire.DeclineDropsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedAcquireDeclineTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Library = AddLimitedAcquireContent(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	if (!TestTrue(TEXT("The Player Builds the Library"), Test.BuildNextToCapital(Library).IsActivated()))
	{
		return false;
	}
	FDoEActionTargetData Decline;
	TestEqual(TEXT("Declining without naming the limited Acquire declines a Free Action, which there is none of"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_DeclinePendingAction, Decline.MakeHandle()).Rejection, EDoEActionRejection::NoFreeAction);
	Decline.DeclinedAction = EDoEPendingActionKind::LimitedAcquire;
	TestTrue(TEXT("The Player declines the limited Acquire"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_DeclinePendingAction, Decline.MakeHandle()).IsActivated());
	TestTrue(TEXT("The Holding Area stays empty"), Player->GetHoldingArea().GetSlot(1).IsNone());
	TestFalse(TEXT("The turn passes"), Test.Active() == Player);
	TestTrue(TEXT("The next turn starts with nothing pending"), PendingOf(Test).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedAcquireNoTargetTest, "DynastyOfEras.Game.GameMode.LimitedAcquire.LostWhenNoMarketTileMatches",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedAcquireNoTargetTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	// The Market holds Farms and Temples, no Wonder.
	const UDoETileDefinition* Library = AddLimitedAcquireContent(Test, EDoETileCategory::Wonder);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	TestTrue(TEXT("The Player Builds the Library"), Test.BuildNextToCapital(Library).IsActivated());
	TestFalse(TEXT("A limited Acquire with nothing to take is lost and the turn passes"), Test.Active() == Player);
	TestTrue(TEXT("Nothing is pending"), PendingOf(Test).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedAcquireTimeoutTest, "DynastyOfEras.Game.GameMode.LimitedAcquire.TimeoutDropsItWithoutGrow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedAcquireTimeoutTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Library = AddLimitedAcquireContent(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	if (!TestTrue(TEXT("The Player Builds the Library"), Test.BuildNextToCapital(Library).IsActivated()))
	{
		return false;
	}
	const float PopulationBefore = PopulationOfLimited(Player);
	Test.GameMode->HandleTurnTimeout();
	TestEqual(TEXT("The limited Acquire is lost, not turned into a Grow"), PopulationOfLimited(Player), PopulationBefore);
	TestTrue(TEXT("The Holding Area stays empty"), Player->GetHoldingArea().GetSlot(1).IsNone());
	TestFalse(TEXT("Action Die 2 is not spent"), Test.HasTag(Player, DoE::Tags::State_ActionDie_2_Used));
	TestFalse(TEXT("The turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedAcquireBonusLapTest, "DynastyOfEras.Game.GameMode.LimitedAcquire.LostInABonusLapTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedAcquireBonusLapTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Library = AddLimitedAcquireContent(Test);
	ADoEPlayerState* Player = Test.PlayToBonusLap();
	if (!TestNotNull(TEXT("The first Player takes a Bonus Lap turn"), Player)
		|| !TestTrue(TEXT("The Market still offers a Temple"), FindLimitedAcquireSector(Test, TEXT("Temple")) != INDEX_NONE)
		|| !TestTrue(TEXT("The Bonus Lap turn Builds the Library"), Test.BuildNextToCapital(Library).IsActivated()))
	{
		return false;
	}
	TestTrue(TEXT("The limited Acquire is lost: no Acquire happens in a Bonus Lap"), PendingOf(Test).IsEmpty());
	TestTrue(TEXT("The Holding Area stays empty"), Player->GetHoldingArea().GetSlot(1).IsNone());
	TestEqual(TEXT("The Bonus Lap, and so the Round, ends"), Test.GameState->GetProgress().Round, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedAcquireOrderTest, "DynastyOfEras.Game.GameMode.LimitedAcquire.PlayerChoosesTheOrderOfPendingActions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedAcquireOrderTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoETileDefinition* Library = AddLimitedAcquireContent(Test);
	// A Build Effect that leaves both a Free Action and a limited Acquire, the Free Action first.
	Library->FreeActions = 1;
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const int32 Sector = FindLimitedAcquireSector(Test, TEXT("Temple"));
	if (!TestTrue(TEXT("The Market offers a Temple"), Sector != INDEX_NONE)
		|| !TestTrue(TEXT("The Player Builds the Library"), Test.BuildNextToCapital(Library).IsActivated())
		|| !TestEqual(TEXT("Two actions wait"), PendingOf(Test).Num(), 2))
	{
		return false;
	}
	TestEqual(TEXT("The Free Action comes first"), PendingOf(Test)[0].Kind, EDoEPendingActionKind::FreeAction);
	TestTrue(TEXT("The Player takes the limited Acquire first"), TakeLimitedAcquire(Player, LimitedAcquire(Sector, TEXT("Temple"))).IsActivated());
	TestEqual(TEXT("It does not spend the Free Action"), Test.GameState->GetProgress().CountPendingActions(EDoEPendingActionKind::FreeAction), 1);
	TestTrue(TEXT("The turn waits for the Free Action"), Test.Active() == Player);

	FDoEActionTargetData Grow;
	Grow.bFreeAction = true;
	Grow.FreeActionValue = 3;
	TestTrue(TEXT("The Free Action Grows"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Grow, Grow.MakeHandle()).IsActivated());
	TestFalse(TEXT("The turn then passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedAcquireExcludedTraitTest, "DynastyOfEras.Game.GameMode.LimitedAcquire.RefusesATileWithAnExcludedTrait",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedAcquireExcludedTraitTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	// A Diocese: a limited Acquire of a Development, but not of Livestock (the draft's "production Development").
	UDoETileDefinition* Library = AddLimitedAcquireContent(Test, EDoETileCategory::Development);
	Library->LimitedAcquireExcludedTraits.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Tile.Trait.Livestock")));
	UDoETileDefinition* Sheep = Test.AddTile(TEXT("Sheep"), EDoETileCategory::Development);
	Sheep->TraitTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Tile.Trait.Livestock.Sheep")));
	Test.GameMode->Eras[0]->MarketTiles.Last().Count = LimitedAcquireTempleCopies;
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const int32 SheepSector = FindLimitedAcquireSector(Test, TEXT("Sheep"));
	const int32 FarmSector = FindLimitedAcquireSector(Test, TEXT("Farm"));
	if (!TestTrue(TEXT("The Market offers Sheep and a Farm"), SheepSector != INDEX_NONE && FarmSector != INDEX_NONE)
		|| !TestTrue(TEXT("The Player Builds the Diocese"), Test.BuildNextToCapital(Library).IsActivated()))
	{
		return false;
	}
	TestEqual(TEXT("Sheep are a Development with an excluded Trait: refused"),
		TakeLimitedAcquire(Player, LimitedAcquire(SheepSector, TEXT("Sheep"))).Rejection, EDoEActionRejection::TileNotAllowed);
	TestTrue(TEXT("A Farm is taken"), TakeLimitedAcquire(Player, LimitedAcquire(FarmSector, TEXT("Farm"))).IsActivated());
	return true;
}

#endif
