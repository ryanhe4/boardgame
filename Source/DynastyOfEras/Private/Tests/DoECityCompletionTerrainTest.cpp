#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** A Settlement whose City Ring is six hexes on the Territory. */
	const FHex RingSettlementHex(2, 0);

	UDoETileDefinition* TerrainTestTileOf(const FDoEGameTestWorld& Test, const TCHAR* Name)
	{
		for (const FDoEEraMarketEntry& Entry : Test.GameMode->Eras[0]->MarketTiles)
		{
			if (Entry.Tile->GetTileId() == Name)
			{
				return Entry.Tile;
			}
		}
		return nullptr;
	}

	/**
	 * Plays a City Completion on a map whose City Ring around RingSettlementHex has NumPlains Plains, then NumHills
	 * Hills, the rest River: a Settlement with five ring hexes filled, then a Farm Built with Action Die 1 on the last.
	 * Returns how much the Build changed the Builder's Population and Materials, or unset if the Build failed.
	 */
	TOptional<DoE::Rules::FPlayerStock> CompleteCityOnRing(FAutomationTestBase& AutomationTest, int32 NumPlains, int32 NumHills)
	{
		FDoEGameTestWorld Test(2);
		const TArray<FHex> Ring = RingSettlementHex.Neighbors();
		for (FDoEMapHex& MapHex : Test.GameMode->TerritoryMap->Hexes)
		{
			const int32 Index = Ring.IndexOfByKey(FHex(MapHex.Q, MapHex.R));
			if (Index != INDEX_NONE)
			{
				MapHex.Terrain = Index < NumPlains ? EDoETerrain::Plains : Index < NumPlains + NumHills ? EDoETerrain::Hills : EDoETerrain::River;
			}
		}
		Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
		UDoETileDefinition* Farm = TerrainTestTileOf(Test, TEXT("Farm"));
		Farm->AllowedTerrain = { EDoETerrain::Plains, EDoETerrain::Hills, EDoETerrain::River };
		if (!AutomationTest.TestTrue(TEXT("The game starts"), Test.StartGame()))
		{
			return {};
		}

		ADoEPlayerState* Player = Test.Active();
		FDoEGameTestWorld::Place(Player, TerrainTestTileOf(Test, TEXT("Village")), RingSettlementHex);
		for (int32 Index = 0; Index < Ring.Num() - 1; ++Index)
		{
			FDoEGameTestWorld::Place(Player, Farm, Ring[Index]);
		}
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 1);
		Player->GetMutableHoldingArea().Add(Farm->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);

		FDoEActionTargetData Build = FDoEGameTestWorld::Die(1);
		Build.HoldingAreaSlot = 1;
		Build.SetTargetHex(Ring.Last());
		const DoE::Rules::FPlayerStock Before = DoE::GAS::GetStock(*Player->GetAbilitySystemComponent());
		if (!AutomationTest.TestTrue(TEXT("The Build completes the city"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle()).IsActivated()))
		{
			return {};
		}
		const DoE::Rules::FPlayerStock After = DoE::GAS::GetStock(*Player->GetAbilitySystemComponent());
		DoE::Rules::FPlayerStock Change;
		Change.Population = After.Population - Before.Population;
		Change.Resources.Materials = After.Resources.Materials - Before.Resources.Materials;
		return Change;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoECityCompletionPlainsTest, "DynastyOfEras.Game.GameMode.CityCompletion.TerrainBonus.PlainsGivePopulation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoECityCompletionPlainsTest::RunTest(const FString& Parameters)
{
	const TOptional<DoE::Rules::FPlayerStock> Change = CompleteCityOnRing(*this, 3, 0);
	if (!Change.IsSet())
	{
		return false;
	}
	TestEqual(TEXT("Three Plains in the City Ring give one Population"), Change->Population, 1);
	TestEqual(TEXT("And no Materials"), Change->Resources.Materials, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoECityCompletionHillsTest, "DynastyOfEras.Game.GameMode.CityCompletion.TerrainBonus.HillsGiveMaterials",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoECityCompletionHillsTest::RunTest(const FString& Parameters)
{
	const TOptional<DoE::Rules::FPlayerStock> Change = CompleteCityOnRing(*this, 0, 3);
	if (!Change.IsSet())
	{
		return false;
	}
	TestEqual(TEXT("Three Hills in the City Ring give one Materials"), Change->Resources.Materials, 1);
	TestEqual(TEXT("And no Population"), Change->Population, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoECityCompletionBothTest, "DynastyOfEras.Game.GameMode.CityCompletion.TerrainBonus.BothGiveBoth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoECityCompletionBothTest::RunTest(const FString& Parameters)
{
	const TOptional<DoE::Rules::FPlayerStock> Change = CompleteCityOnRing(*this, 3, 3);
	if (!Change.IsSet())
	{
		return false;
	}
	TestEqual(TEXT("Three Plains give one Population"), Change->Population, 1);
	TestEqual(TEXT("Three Hills give one Materials"), Change->Resources.Materials, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoECityCompletionNeitherTest, "DynastyOfEras.Game.GameMode.CityCompletion.TerrainBonus.BelowThresholdGivesNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoECityCompletionNeitherTest::RunTest(const FString& Parameters)
{
	const TOptional<DoE::Rules::FPlayerStock> Change = CompleteCityOnRing(*this, 2, 2);
	if (!Change.IsSet())
	{
		return false;
	}
	TestEqual(TEXT("Two Plains give no Population"), Change->Population, 0);
	TestEqual(TEXT("Two Hills give no Materials"), Change->Resources.Materials, 0);
	return true;
}

#endif
