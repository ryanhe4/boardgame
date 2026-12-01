#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** A hex next to the Capital, where any Tile Value connects. */
	const FHex TempleHexNextToCapital(1, 0);

	/** Adds a Building type whose Build Effect advances its Player on the Play Order Track. Call before StartDynastyGame. */
	UDoETileDefinition* AddTemple(const FDoEGameTestWorld& Test)
	{
		UDoETileDefinition* Temple = Test.AddTile(TEXT("Temple"), EDoETileCategory::Building);
		Temple->bAdvancesOnPlayOrderTrack = true;
		return Temple;
	}

	/** Starts the game with the Temple known, on the rules' default Play Order Track (at least two places). */
	bool StartWithTemple(FDoEGameTestWorld& Test, const UDoETileDefinition*& OutTemple)
	{
		OutTemple = AddTemple(Test);
		return Test.StartGame();
	}

	/** The Play Order Track mirror, first place first, each place's Players top first. */
	TArray<TArray<ADoEPlayerState*>> PlayOrderTrackOf(const FDoEGameTestWorld& Test)
	{
		TArray<TArray<ADoEPlayerState*>> Track;
		for (const FDoEPlayOrderPlace& Place : Test.GameState->GetProgress().PlayOrderTrack)
		{
			Track.Add(ToRawPtrTArrayUnsafe(Place.Players));
		}
		return Track;
	}

	/** Whether the track mirror holds FirstPlace on the first place, SecondPlace on the second, and nobody further ahead. */
	bool PlayOrderTrackIs(const FDoEGameTestWorld& Test, const TArray<ADoEPlayerState*>& FirstPlace, const TArray<ADoEPlayerState*>& SecondPlace)
	{
		TArray<TArray<ADoEPlayerState*>> Expected = { FirstPlace, SecondPlace };
		Expected.SetNum(FMath::Max(Test.GameState->GetProgress().PlayOrderTrack.Num(), 2));
		return PlayOrderTrackOf(Test) == Expected;
	}

	TArray<ADoEPlayerState*> PlayOrderOfRound(const FDoEGameTestWorld& Test)
	{
		return ToRawPtrTArrayUnsafe(Test.GameState->GetProgress().RoundOrder);
	}

	/** Puts Tile into the Player's Holding Area slot 1 and asks to Build it on Hex with Request. */
	FDoEActionResult BuildFromHoldingArea(ADoEPlayerState* Player, const UDoETileDefinition* Tile, const FHex& Hex, FDoEActionTargetData Request)
	{
		Player->GetMutableHoldingArea().Add(Tile->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
		Request.HoldingAreaSlot = 1;
		Request.SetTargetHex(Hex);
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Request.MakeHandle());
	}

	FDoEActionTargetData FreeActionWithValue(int32 Value)
	{
		FDoEActionTargetData Data;
		Data.bFreeAction = true;
		Data.FreeActionValue = Value;
		return Data;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPlayOrderAdvanceNextRoundTest, "DynastyOfEras.Game.GameMode.PlayOrderAdvance.BuildAdvancesFromNextRound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPlayOrderAdvanceNextRoundTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Temple = nullptr;
	if (!TestTrue(TEXT("The game starts"), StartWithTemple(Test, Temple)))
	{
		return false;
	}
	const TArray<ADoEPlayerState*> FirstOrder = PlayOrderOfRound(Test);
	ADoEPlayerState* First = FirstOrder[0];
	ADoEPlayerState* Second = FirstOrder[1];

	Test.GrowActive();
	if (!TestTrue(TEXT("The second Player Builds the Temple"),
		BuildFromHoldingArea(Second, Temple, TempleHexNextToCapital, FDoEGameTestWorld::Die(1)).IsActivated()))
	{
		return false;
	}

	TestTrue(TEXT("The track mirror shows the second Player one place ahead"), PlayOrderTrackIs(Test, { First }, { Second }));
	TestTrue(TEXT("This Round's play order stays as it was"), PlayOrderOfRound(Test) == FirstOrder);

	TArray<ADoEPlayerState*> SecondLap;
	for (int32 Turn = 0; Turn < 2; ++Turn)
	{
		SecondLap.Add(Test.Active());
		Test.GrowActive();
	}
	TestTrue(TEXT("The second Lap keeps this Round's play order"), SecondLap == FirstOrder);

	TestEqual(TEXT("Round 2 has started"), Test.GameState->GetProgress().Round, 2);
	const TArray<ADoEPlayerState*> NextOrder = { Second, First };
	TestTrue(TEXT("The next Round's play order puts the advanced Player first"), PlayOrderOfRound(Test) == NextOrder);
	Test.FinishRollGathering();
	TestTrue(TEXT("The advanced Player starts Round 2"), Test.Active() == Second);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPlayOrderAdvanceFreeActionTest, "DynastyOfEras.Game.GameMode.PlayOrderAdvance.FreeActionBuildAdvances",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPlayOrderAdvanceFreeActionTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoETileDefinition* Village = Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
	Village->FreeActions = 1;
	const UDoETileDefinition* Temple = nullptr;
	if (!TestTrue(TEXT("The game starts"), StartWithTemple(Test, Temple)))
	{
		return false;
	}
	ADoEPlayerState* Player = Test.Active();
	ADoEPlayerState* Other = Test.Waiting();

	// A Settlement three hexes from the Capital, next to a Farm with Tile Value 1, gives a Free Action.
	FDoEGameTestWorld::Place(Player, Test.GameMode->Eras[0]->MarketTiles[0].Tile, FHex(2, 0));
	DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 1);
	if (!TestTrue(TEXT("The Player Builds a Settlement with a Free Action"),
		BuildFromHoldingArea(Player, Village, FHex(3, 0), FDoEGameTestWorld::Die(1)).IsActivated()))
	{
		return false;
	}
	if (!TestTrue(TEXT("The Free Action Builds the Temple"), BuildFromHoldingArea(Player, Temple, FHex(-1, 0), FreeActionWithValue(3)).IsActivated()))
	{
		return false;
	}

	TestTrue(TEXT("A Temple Built with a Free Action advances its Player too"), PlayOrderTrackIs(Test, { Other }, { Player }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPlayOrderAdvanceRejectedTest, "DynastyOfEras.Game.GameMode.PlayOrderAdvance.RejectedBuildKeepsTrack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPlayOrderAdvanceRejectedTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Temple = nullptr;
	if (!TestTrue(TEXT("The game starts"), StartWithTemple(Test, Temple)))
	{
		return false;
	}
	ADoEPlayerState* Player = Test.Active();
	const TArray<TArray<ADoEPlayerState*>> TrackBefore = PlayOrderTrackOf(Test);

	TestEqual(TEXT("A Temple Build off the Territory is rejected"),
		BuildFromHoldingArea(Player, Temple, FHex(9, 0), FDoEGameTestWorld::Die(1)).Rejection, EDoEActionRejection::HexOffTerritory);
	TestTrue(TEXT("The rejected Build leaves the track as it was"), PlayOrderTrackOf(Test) == TrackBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPlayOrderAdvanceKeepsSeatsTest, "DynastyOfEras.Game.GameMode.PlayOrderAdvance.SeatsAndPlayerColorsStay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPlayOrderAdvanceKeepsSeatsTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Temple = nullptr;
	if (!TestTrue(TEXT("The game starts"), StartWithTemple(Test, Temple)))
	{
		return false;
	}
	const TArray<ADoEPlayerState*> FirstOrder = PlayOrderOfRound(Test);
	ADoEPlayerState* First = FirstOrder[0];
	ADoEPlayerState* Second = FirstOrder[1];

	Test.GrowActive();
	BuildFromHoldingArea(Second, Temple, TempleHexNextToCapital, FDoEGameTestWorld::Die(1));
	Test.GrowActive();
	Test.GrowActive();
	const TArray<ADoEPlayerState*> NextOrder = { Second, First };
	if (!TestTrue(TEXT("The Temple put the second Player first in the play order"), PlayOrderOfRound(Test) == NextOrder))
	{
		return false;
	}

	// The test palette: red, green, blue, yellow (FDoEGameTestWorld).
	TestEqual(TEXT("The Player who started first keeps Seat 0"), First->GetSeat(), 0);
	TestEqual(TEXT("and its Player Color"), First->GetPlayerColor(), FLinearColor::Red);
	TestEqual(TEXT("The Player who started second keeps Seat 1"), Second->GetSeat(), 1);
	TestEqual(TEXT("and its Player Color"), Second->GetPlayerColor(), FLinearColor::Green);
	return true;
}

#endif
