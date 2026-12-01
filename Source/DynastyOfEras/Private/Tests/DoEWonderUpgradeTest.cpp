#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	const FHex WonderHex(1, 0);

	/** Adds a Wonder type that marks NumMarks hexes. Call before StartDynastyGame. */
	UDoETileDefinition* AddWonder(const FDoEGameTestWorld& Test, int32 NumMarks)
	{
		UDoETileDefinition* Wonder = Test.AddTile(TEXT("Pyramid"), EDoETileCategory::Wonder);
		Wonder->UpgradeMarks = NumMarks;
		return Wonder;
	}

	/** The active Player Builds Tile from Holding Area slot 1 on Hex with Action Die DieIndex, set to 3. Returns the result. */
	FDoEActionResult Build(const FDoEGameTestWorld& Test, const UDoETileDefinition* Tile, const FHex& Hex, int32 DieIndex)
	{
		ADoEPlayerState* Player = Test.Active();
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), DieIndex, 3);
		Player->GetMutableHoldingArea().Add(Tile->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
		FDoEActionTargetData Data = FDoEGameTestWorld::Die(DieIndex);
		Data.HoldingAreaSlot = 1;
		Data.SetTargetHex(Hex);
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Data.MakeHandle());
	}

	/** The Upgrade marks in a Player's replicated Territory. */
	TArray<FHex> PublishedMarks(const ADoEPlayerState* Player)
	{
		TArray<FHex> Marks;
		for (const FIntPoint& Mark : Player->GetTerritoryState().UpgradeMarks)
		{
			Marks.Add(FHex(Mark.X, Mark.Y));
		}
		return Marks;
	}

	/** The Wonder's marks in a fresh game with this seed. */
	TArray<FHex> MarksOfSeed(int32 Seed)
	{
		FDoEGameTestWorld Test(2, Seed);
		const UDoETileDefinition* Wonder = AddWonder(Test, 2);
		Test.GameMode->StartDynastyGame();
		ADoEPlayerState* Player = Test.Active();
		Build(Test, Wonder, WonderHex, 1);
		return PublishedMarks(Player);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEWonderMarksHexesTest, "DynastyOfEras.Game.GameMode.WonderUpgrade.WonderBuildPublishesMarks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEWonderMarksHexesTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Wonder = AddWonder(Test, 2);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Player = Test.Active();

	if (!TestTrue(TEXT("The active Player Builds the Wonder next to the Capital"), Build(Test, Wonder, WonderHex, 1).IsActivated()))
	{
		return false;
	}
	const TArray<FHex> Marks = PublishedMarks(Player);
	TestEqual(TEXT("The Territory mirror shows the Wonder's two Upgrade marks"), TSet<FHex>(Marks).Num(), 2);
	for (const FHex& Mark : Marks)
	{
		TestTrue(TEXT("Each mark is next to the Wonder"), FHex::AreAdjacent(Mark, WonderHex));
		TestTrue(TEXT("Each mark is on an empty hex"), Player->GetTerritory()->GetTile(Mark) == nullptr);
	}
	TestTrue(TEXT("The other Player's Territory has no marks"), PublishedMarks(Test.Active()).IsEmpty());

	TestTrue(TEXT("The same seed marks the same hexes"), TSet<FHex>(MarksOfSeed(7)).Includes(TSet<FHex>(Marks)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEWonderMarkUpgradesBuildTest, "DynastyOfEras.Game.GameMode.WonderUpgrade.BuildOnMarkIsUpgraded",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEWonderMarkUpgradesBuildTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Wonder = AddWonder(Test, 1);
	const UDoETileDefinition* Farm = Test.GameMode->Eras[0]->MarketTiles[0].Tile;
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Player = Test.Active();

	Build(Test, Wonder, WonderHex, 1);
	const TArray<FHex> Marks = PublishedMarks(Player);
	if (!TestEqual(TEXT("The Wonder marks one hex"), Marks.Num(), 1))
	{
		return false;
	}
	// Round 1, Lap 2: the Player's second turn.
	Test.GrowActive();
	if (!TestTrue(TEXT("The Player is active again"), Test.Active() == Player))
	{
		return false;
	}
	TestTrue(TEXT("The Player Builds a Farm on the marked hex"), Build(Test, Farm, Marks[0], 2).IsActivated());

	const TOptional<DoE::Rules::FTerritory> Published = Player->GetTerritoryState().ToRules();
	const DoE::Rules::FPlacedTile* Placed = Published.IsSet() ? Published->GetTile(Marks[0]) : nullptr;
	TestTrue(TEXT("The Farm is published upgraded"), Placed && Placed->bUpgraded);
	TestTrue(TEXT("The mark stays after the Build"), PublishedMarks(Player) == Marks);
	const DoE::Rules::FPlacedTile* PlacedWonder = Published.IsSet() ? Published->GetTile(WonderHex) : nullptr;
	TestTrue(TEXT("The Wonder itself is not upgraded"), PlacedWonder && !PlacedWonder->bUpgraded);
	return true;
}

#endif
