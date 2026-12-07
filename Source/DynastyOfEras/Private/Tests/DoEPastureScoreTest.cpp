#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"
#include "GAS/DoEAttributeSet.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	/**
	 * Adds a Livestock of one animal (a Tile.Trait.Livestock.* tag) and herd size to the game, scoring its Pasture as
	 * the standard Livestock does. Call before StartDynastyGame.
	 */
	UDoETileDefinition* AddPastureScoreLivestock(const FDoEGameTestWorld& Test, const TCHAR* Name, const TCHAR* Animal, int32 HerdSize)
	{
		UDoETileDefinition* Livestock = Test.AddTile(Name, EDoETileCategory::Development);
		Livestock->TraitTags.AddTag(FGameplayTag::RequestGameplayTag(*FString::Printf(TEXT("Tile.Trait.Livestock.%s"), Animal)));
		Livestock->BaseVictoryPoints = HerdSize;
		FDoEAdjacencyBonus Pasture;
		Pasture.NeighborKind = EDoEAdjacencyNeighbor::SameAnimalInPasture;
		Pasture.VictoryPointsEach = 1;
		Livestock->AdjacencyBonuses.Add(Pasture);
		return Livestock;
	}

	/**
	 * The active Player Builds the tile at Hex from their Holding Area, with Action Die 1 set to 1, or with a Free Action
	 * of value 1 when bFreeAction. Returns the Victory Points the Build earned, or -1 if it was refused.
	 */
	int32 BuildForPastureScore(const FDoEGameTestWorld& Test, const UDoETileDefinition* Tile, const DoE::Rules::FHex& Hex,
		bool bFreeAction = false)
	{
		ADoEPlayerState* Player = Test.Active();
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 1);
		const int32 Slot = Player->GetMutableHoldingArea().Add(Tile->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots).Get(0);
		Player->PublishPlayerMirrors();
		FDoEActionTargetData Build = Test.Die(1);
		if (bFreeAction)
		{
			Test.GameMode->GrantPendingAction(*Player, { DoE::Rules::EPendingActionKind::FreeAction });
			Build.bFreeAction = true;
			Build.FreeActionValue = 1;
		}
		Build.HoldingAreaSlot = Slot;
		Build.SetTargetHex(Hex);
		const float PointsBefore = FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetVictoryPointsAttribute());
		if (Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle()).Rejection != EDoEActionRejection::None)
		{
			return -1;
		}
		return FMath::RoundToInt(FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetVictoryPointsAttribute()) - PointsBefore);
	}
}

/**
 * A Livestock Built earns the base Victory Points of the other tiles of its animal in its Pasture (#179): those joined
 * to it through other Livestock count, even through another animal's tile, while that other animal's tile does not.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPastureScoresSameAnimalTest, "DynastyOfEras.Game.GameMode.Pasture.ScoresSameAnimalInPasture",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPastureScoresSameAnimalTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Cattle2 = AddPastureScoreLivestock(Test, TEXT("Cattle2"), TEXT("Cattle"), 2);
	const UDoETileDefinition* Cattle3 = AddPastureScoreLivestock(Test, TEXT("Cattle3"), TEXT("Cattle"), 3);
	const UDoETileDefinition* Sheep3 = AddPastureScoreLivestock(Test, TEXT("Sheep3"), TEXT("Sheep"), 3);
	Test.GameMode->Scoring->LeaderAdjacencyVictoryPoints = 0;
	if (!TestTrue(TEXT("The game starts"), Test.StartGame()))
	{
		return false;
	}
	ADoEPlayerState* Player = Test.Active();
	// The Cattle goes on (3,-1). Its Pasture: a Cattle next to it, a Cattle beyond that one, a Sheep next to it and a
	// Cattle beyond the Sheep. The Farm next to it only connects the Build.
	const UDoETileDefinition* Farm = Test.GameMode->Eras[0]->MarketTiles[0].Tile;
	FDoEGameTestWorld::Place(Player, Farm, DoE::Rules::FHex(2, 0));
	FDoEGameTestWorld::Place(Player, Cattle2, DoE::Rules::FHex(3, 0));
	FDoEGameTestWorld::Place(Player, Cattle3, DoE::Rules::FHex(2, 1));
	FDoEGameTestWorld::Place(Player, Sheep3, DoE::Rules::FHex(3, -2));
	FDoEGameTestWorld::Place(Player, Cattle3, DoE::Rules::FHex(2, -2));

	TestEqual(TEXT("Herd 2, plus Cattle 2 + 3 + 3 in the Pasture, and not the Sheep's 3"),
		BuildForPastureScore(Test, Cattle2, DoE::Rules::FHex(3, -1)), 2 + 2 + 3 + 3);
	return true;
}

/** A tile of another kind splits a Pasture (#179): a Cattle beyond a Farm is in another Pasture and does not count. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPastureSplitTest, "DynastyOfEras.Game.GameMode.Pasture.OtherTileSplitsPasture",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPastureSplitTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Cattle2 = AddPastureScoreLivestock(Test, TEXT("Cattle2"), TEXT("Cattle"), 2);
	const UDoETileDefinition* Cattle3 = AddPastureScoreLivestock(Test, TEXT("Cattle3"), TEXT("Cattle"), 3);
	Test.GameMode->Scoring->LeaderAdjacencyVictoryPoints = 0;
	if (!TestTrue(TEXT("The game starts"), Test.StartGame()))
	{
		return false;
	}
	ADoEPlayerState* Player = Test.Active();
	// (3,-1) - Cattle (3,0) - Farm (2,1) - Cattle (1,2): the Farm cuts the last Cattle off.
	const UDoETileDefinition* Farm = Test.GameMode->Eras[0]->MarketTiles[0].Tile;
	FDoEGameTestWorld::Place(Player, Farm, DoE::Rules::FHex(2, 0));
	FDoEGameTestWorld::Place(Player, Cattle3, DoE::Rules::FHex(3, 0));
	FDoEGameTestWorld::Place(Player, Farm, DoE::Rules::FHex(2, 1));
	FDoEGameTestWorld::Place(Player, Cattle3, DoE::Rules::FHex(1, 2));

	TestEqual(TEXT("Herd 2, plus only the Cattle 3 of its own Pasture"),
		BuildForPastureScore(Test, Cattle2, DoE::Rules::FHex(3, -1)), 2 + 3);
	return true;
}

/** A Livestock Built with a Free Action scores its Pasture as one Built with an Action Die does (#179). */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPastureFreeActionTest, "DynastyOfEras.Game.GameMode.Pasture.FreeActionBuildScoresTheSame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPastureFreeActionTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Cattle2 = AddPastureScoreLivestock(Test, TEXT("Cattle2"), TEXT("Cattle"), 2);
	const UDoETileDefinition* Sheep3 = AddPastureScoreLivestock(Test, TEXT("Sheep3"), TEXT("Sheep"), 3);
	Test.GameMode->Scoring->LeaderAdjacencyVictoryPoints = 0;
	if (!TestTrue(TEXT("The game starts"), Test.StartGame()))
	{
		return false;
	}
	ADoEPlayerState* Player = Test.Active();
	const UDoETileDefinition* Farm = Test.GameMode->Eras[0]->MarketTiles[0].Tile;
	FDoEGameTestWorld::Place(Player, Farm, DoE::Rules::FHex(2, 0));
	FDoEGameTestWorld::Place(Player, Cattle2, DoE::Rules::FHex(3, 0));
	FDoEGameTestWorld::Place(Player, Sheep3, DoE::Rules::FHex(3, -2));

	TestEqual(TEXT("Herd 2, plus the other Cattle's 2, and not the Sheep's 3"),
		BuildForPastureScore(Test, Cattle2, DoE::Rules::FHex(3, -1), true), 2 + 2);
	return true;
}

#endif
