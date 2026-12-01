#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Data/DoEGameRulesDefinition.h"
#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	FDoEGreatPersonPassive PassiveOfKind(EDoEGreatPersonPassiveKind Kind)
	{
		FDoEGreatPersonPassive Passive;
		Passive.Kind = Kind;
		return Passive;
	}

	UDoETileDefinition* PassiveTestTileOf(const FDoEGameTestWorld& Test, const TCHAR* Name)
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

	/** A Market Sector that holds a Farm now. */
	int32 SectorWithFarm(const FDoEGameTestWorld& Test)
	{
		int32 Sector = 1;
		while (Sector < 6 && !Test.GameState->GetMarketSector(Sector).Contains(FName(TEXT("Farm"))))
		{
			++Sector;
		}
		return Sector;
	}

	FDoEActionResult AcquireFarm(ADoEPlayerState* Player, int32 Sector, int32 DieValue)
	{
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, DieValue);
		FDoEActionTargetData Acquire = FDoEGameTestWorld::Die(1);
		Acquire.MarketSector = Sector;
		Acquire.MarketTile = TEXT("Farm");
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Acquire, Acquire.MakeHandle());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonPassiveHoldingAreaGameTest, "DynastyOfEras.Game.GameMode.GreatPerson.Passive.ExtraHoldingAreaSlot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonPassiveHoldingAreaGameTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Player = Test.Active();
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Player->GetMutableHoldingArea().Add(TEXT("Mine"), 3);
	}
	const int32 Sector = SectorWithFarm(Test);

	TestEqual(TEXT("Without the Great Person, a fourth tile is refused"), AcquireFarm(Player, Sector, Sector).Rejection,
		EDoEActionRejection::HoldingAreaFull);

	Player->KeepInPantheon(TEXT("Collector"), PassiveOfKind(EDoEGreatPersonPassiveKind::ExtraHoldingAreaSlot));
	if (!TestTrue(TEXT("With it in the Pantheon, the fourth tile is Acquired"), AcquireFarm(Player, Sector, Sector).IsActivated()))
	{
		return false;
	}
	TestEqual(TEXT("The replicated Holding Area has four slots"), Player->GetHoldingAreaSlots().Num(), 4);
	TestEqual(TEXT("The Farm is in slot 4"), Player->GetHoldingArea().GetSlot(4), FName(TEXT("Farm")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonPassiveGoldenAgeGameTest, "DynastyOfEras.Game.GameMode.GreatPerson.Passive.GoldenAgeAtRoundStartRoll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonPassiveGoldenAgeGameTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Player = Test.Active();
	DoE::Rules::FActionDiceRoll SixAndOne;
	SixAndOne[0] = 6;
	SixAndOne[1] = 1;
	DoE::Rules::FActionDiceRoll TwoAndThree;
	TwoAndThree[0] = 2;
	TwoAndThree[1] = 3;

	Player->ApplyActionDiceRoll(SixAndOne);
	TestFalse(TEXT("Without the Great Person, a 6 and a 1 roll no Golden Age"), FDoEGameTestWorld::HasTag(Player, DoE::Tags::State_GoldenAge_Pending));

	Player->KeepInPantheon(TEXT("Astronomer"), PassiveOfKind(EDoEGreatPersonPassiveKind::GoldenAgeOnNeighboringDice));
	Player->ApplyActionDiceRoll(SixAndOne);
	TestTrue(TEXT("With it in the Pantheon, a 6 and a 1 roll a Golden Age"), FDoEGameTestWorld::HasTag(Player, DoE::Tags::State_GoldenAge_Pending));
	Player->ApplyActionDiceRoll(TwoAndThree);
	TestTrue(TEXT("So do a 2 and a 3"), FDoEGameTestWorld::HasTag(Player, DoE::Tags::State_GoldenAge_Pending));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonPassiveBuildQueryTest, "DynastyOfEras.Game.GameMode.GreatPerson.Passive.BuildableHexesMatchBuild",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonPassiveBuildQueryTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Village = Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Player = Test.Active();
	// (2, -1) is two hexes from the Capital and touches this Farm, Tile Value 1.
	FDoEGameTestWorld::Place(Player, PassiveTestTileOf(Test, TEXT("Farm")), FHex(1, 0));
	const FHex TwoAway(2, -1);
	const DoE::Rules::FTileSpec VillageSpec = Village->ToTileSpec().GetValue();
	DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 1);
	Player->GetMutableHoldingArea().Add(Village->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
	FDoEActionTargetData Build = FDoEGameTestWorld::Die(1);
	Build.HoldingAreaSlot = 1;
	Build.SetTargetHex(TwoAway);

	TestFalse(TEXT("Without the Great Person, the query leaves out the hex"),
		DoE::Rules::FindBuildableHexes(*Player->GetTerritory(), VillageSpec, 1, Player->GetRuleModifiers()).Contains(TwoAway));
	TestEqual(TEXT("And the Build there is refused"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle()).Rejection,
		EDoEActionRejection::SettlementTooClose);

	Player->KeepInPantheon(TEXT("Planner"), PassiveOfKind(EDoEGreatPersonPassiveKind::SettlementsTwoApart));
	TestTrue(TEXT("With it in the Pantheon, the query includes the hex"),
		DoE::Rules::FindBuildableHexes(*Player->GetTerritory(), VillageSpec, 1, Player->GetRuleModifiers()).Contains(TwoAway));
	TestTrue(TEXT("And the Build there is carried out"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle()).IsActivated());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonPassiveTerrainGameTest, "DynastyOfEras.Game.GameMode.GreatPerson.Passive.TerrainException",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonPassiveTerrainGameTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const FHex Hills(2, 0);
	for (FDoEMapHex& Hex : Test.GameMode->TerritoryMap->Hexes)
	{
		if (FHex(Hex.Q, Hex.R) == Hills)
		{
			Hex.Terrain = EDoETerrain::Hills;
		}
	}
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Player = Test.Active();
	const UDoETileDefinition* Farm = PassiveTestTileOf(Test, TEXT("Farm"));
	FDoEGameTestWorld::Place(Player, Farm, FHex(1, 0));
	DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 1);
	Player->GetMutableHoldingArea().Add(Farm->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
	FDoEActionTargetData Build = FDoEGameTestWorld::Die(1);
	Build.HoldingAreaSlot = 1;
	Build.SetTargetHex(Hills);

	TestEqual(TEXT("Without the Great Person, a Farm on Hills is refused"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle()).Rejection, EDoEActionRejection::TerrainNotAllowed);

	FDoEGreatPersonPassive OnHills = PassiveOfKind(EDoEGreatPersonPassiveKind::TerrainException);
	OnHills.TerrainExceptionCategory = EDoETileCategory::Development;
	OnHills.TerrainExceptionTerrain = EDoETerrain::Hills;
	Player->KeepInPantheon(TEXT("Engineer"), OnHills);
	TestTrue(TEXT("With it in the Pantheon, the Farm is Built on Hills"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle()).IsActivated());
	return true;
}

namespace
{
	/** Where a Settlement goes at a corner of the Territory, and its City Ring. */
	const FHex PassiveCornerSettlementHex(3, 0);
	const FHex PassiveCornerRingHexes[] = { FHex(2, 0), FHex(3, -1), FHex(2, 1) };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonPassiveFreeActionTest, "DynastyOfEras.Game.GameMode.GreatPerson.Passive.AppliesToRemainingFreeAction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonPassiveFreeActionTest::RunTest(const FString& Parameters)
{
	for (const bool bKeep : { false, true })
	{
		FDoEGameTestWorld Test(2);
		const UDoETileDefinition* Village = Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
		UDoETileDefinition* Granary = Test.AddTile(TEXT("Granary"), EDoETileCategory::Development);
		Granary->FreeActions = 1;
		Test.AddGreatPerson(TEXT("Merchant"), EDoEGreatPersonPassiveKind::AcquireFromNeighboringSector);
		Test.GameMode->StartDynastyGame();
		ADoEPlayerState* Player = Test.Active();
		const UDoETileDefinition* Farm = PassiveTestTileOf(Test, TEXT("Farm"));

		// The Granary completes the city: the Player earns Merchant and gains a Free Action in the same Build.
		FDoEGameTestWorld::Place(Player, Village, PassiveCornerSettlementHex);
		FDoEGameTestWorld::Place(Player, Farm, PassiveCornerRingHexes[0]);
		FDoEGameTestWorld::Place(Player, Farm, PassiveCornerRingHexes[1]);
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 1);
		Player->GetMutableHoldingArea().Add(Granary->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
		FDoEActionTargetData Build = FDoEGameTestWorld::Die(1);
		Build.HoldingAreaSlot = 1;
		Build.SetTargetHex(PassiveCornerRingHexes[2]);
		if (!TestTrue(TEXT("The Granary completes the city"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle()).IsActivated()))
		{
			return false;
		}
		FDoEActionTargetData Choice;
		Choice.GreatPersonChoice = bKeep ? EDoEGreatPersonChoice::Pantheon : EDoEGreatPersonChoice::Gold;
		if (!TestTrue(TEXT("The Player chooses for Merchant"),
			Player->HandleActionOnServer(DoE::Tags::Event_Action_ChooseGreatPerson, Choice.MakeHandle()).IsActivated()))
		{
			return false;
		}
		TestTrue(TEXT("The Free Action keeps the turn"), Test.Active() == Player);

		const int32 Sector = SectorWithFarm(Test);
		FDoEActionTargetData Acquire;
		Acquire.bFreeAction = true;
		Acquire.FreeActionValue = DoE::Rules::AdjustActionDie(Sector, 1);
		Acquire.MarketSector = Sector;
		Acquire.MarketTile = TEXT("Farm");
		const FDoEActionResult Result = Player->HandleActionOnServer(DoE::Tags::Event_Action_Acquire, Acquire.MakeHandle());
		if (bKeep)
		{
			TestTrue(TEXT("Kept in the Pantheon, Merchant lets the same turn's Free Action Acquire from the neighboring Sector"),
				Result.IsActivated());
		}
		else
		{
			TestEqual(TEXT("Spent for Gold, Merchant does not"), Result.Rejection, EDoEActionRejection::SectorDoesNotMatchDie);
		}
	}
	return true;
}

#endif
