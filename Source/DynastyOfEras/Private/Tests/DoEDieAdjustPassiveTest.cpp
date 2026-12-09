#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "NativeGameplayTags.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	// A Trait only these tests use.
	UE_DEFINE_GAMEPLAY_TAG_STATIC(DieAdjustTestAnimal, "Tile.Trait.DieAdjustTestAnimal");

	/** A die-adjust Passive: Action's Action Die may move Steps for free. */
	FDoEPassive DieAdjustOf(EDoEBonusAction Action, int32 Steps = 1)
	{
		FDoEPassive Passive;
		Passive.Kind = EDoEPassiveKind::DieAdjust;
		Passive.BonusAction = Action;
		Passive.DieSteps = Steps;
		return Passive;
	}

	/** A die-adjust Passive for Building a tile of Category, like a Quarry's "Development Build ±1". */
	FDoEPassive BuildOfCategory(EDoETileCategory Category)
	{
		FDoEPassive Passive = DieAdjustOf(EDoEBonusAction::Build);
		Passive.Condition = EDoEPassiveCondition::TileCategory;
		Passive.ConditionCategory = Category;
		return Passive;
	}

	/** A two-Player game with a Development (Farm) to Build; Start rolls the first Player's dice and sets their Population. */
	struct FDieAdjustGame
	{
		FDoEGameTestWorld Test{ 2 };
		UDoETileDefinition* Farm = nullptr;
		ADoEPlayerState* Player = nullptr;

		FDieAdjustGame()
		{
			Test.ScoreOnlyPassives();
			Farm = Test.AddTile(TEXT("AdjustFarm"), EDoETileCategory::Development);
		}

		bool Start(int32 Die1, int32 Die2, int32 Population)
		{
			if (!Test.StartGame())
			{
				return false;
			}
			Player = Test.Active();
			DoE::Rules::FActionDiceRoll Roll;
			Roll[0] = Die1;
			Roll[1] = Die2;
			Player->ApplyActionDiceRoll(Roll);
			Player->GetAbilitySystemComponent()->SetNumericAttributeBase(UDoEAttributeSet::GetPopulationAttribute(), Population);
			return true;
		}

		/** Places Tile on the Player's Territory at Hex with Tile Value Value, as if Built earlier. */
		void Place(const UDoETileDefinition* Tile, const FHex& Hex, int32 Value = 1) const
		{
			Player->GetMutableTerritory()->PlaceTile(Hex, DoE::Rules::FPlacedTile(Tile->GetTileId(), DoE::Data::ToRules(Tile->Category), Value));
		}

		/**
		 * Builds Tile from the Holding Area with Action Die 1 adjusted by Steps at (2, -1), which touches only (2, 0) of
		 * the Player's tiles: a neighbor placed there with Tile Value NeighborValue decides which die values connect.
		 */
		FDoEActionResult BuildAdjusted(const UDoETileDefinition* Tile, int32 Steps, int32 NeighborValue) const
		{
			if (Player->GetTerritory()->GetTile(FHex(2, 0)) == nullptr)
			{
				Place(Farm, FHex(2, 0), NeighborValue);
			}
			const TOptional<int32> Slot = Player->GetMutableHoldingArea().Add(Tile->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
			Player->PublishPlayerMirrors();
			FDoEActionTargetData Build = FDoEGameTestWorld::Die(1);
			Build.DieSteps = Steps;
			Build.HoldingAreaSlot = Slot.Get(1);
			Build.SetTargetHex(FHex(2, -1));
			return Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle());
		}

		float Population() const
		{
			return FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetPopulationAttribute());
		}

		int32 BuiltTileValue() const
		{
			const DoE::Rules::FPlacedTile* Built = Player->GetTerritory()->GetTile(FHex(2, -1));
			return Built ? Built->TileValue.Get(0) : 0;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEDieAdjustFreeStepTest, "DynastyOfEras.Game.GameMode.Passive.DieAdjust.FreeStepCostsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEDieAdjustFreeStepTest::RunTest(const FString& Parameters)
{
	const auto BuildDownOne = [this](bool bWithQuarry, EDoEActionRejection Expected)
	{
		FDieAdjustGame Game;
		UDoETileDefinition* Quarry = Game.Test.AddTile(TEXT("AdjustQuarry"), EDoETileCategory::Building);
		Quarry->Passive = BuildOfCategory(EDoETileCategory::Development);
		if (!TestTrue(TEXT("The game starts with a die-adjust Passive"), Game.Start(3, 5, 0)))
		{
			return;
		}
		if (bWithQuarry)
		{
			Game.Place(Quarry, FHex(-1, 0));
		}
		// The neighbor's Tile Value 1 connects 6, 1 and 2: the rolled 3 needs one step down.
		const FDoEActionResult Result = Game.BuildAdjusted(Game.Farm, -1, 1);
		TestEqual(bWithQuarry ? TEXT("With the Quarry the step down is free") : TEXT("Without it the step needs Population the Player lacks"),
			Result.Rejection, Expected);
		if (Expected == EDoEActionRejection::None)
		{
			TestEqual(TEXT("No Population is spent"), Game.Population(), 0.f);
			TestEqual(TEXT("The Built tile takes the adjusted value"), Game.BuiltTileValue(), 2);
		}
	};
	BuildDownOne(true, EDoEActionRejection::None);
	BuildDownOne(false, EDoEActionRejection::CannotAfford);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEDieAdjustWrapTest, "DynastyOfEras.Game.GameMode.Passive.DieAdjust.SixUpOneWrapsToOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEDieAdjustWrapTest::RunTest(const FString& Parameters)
{
	FDieAdjustGame Game;
	UDoETileDefinition* Quarry = Game.Test.AddTile(TEXT("AdjustQuarry"), EDoETileCategory::Building);
	Quarry->Passive = BuildOfCategory(EDoETileCategory::Development);
	if (!TestTrue(TEXT("The game starts"), Game.Start(6, 4, 0)))
	{
		return false;
	}
	Game.Place(Quarry, FHex(-1, 0));
	// Tile Value 2 connects 1, 2 and 3: the rolled 6 does not, 6 up one wraps to 1, which does.
	TestTrue(TEXT("A 6 moved up one for free wraps to 1 and connects to a 2"), Game.BuildAdjusted(Game.Farm, 1, 2).IsActivated());
	TestEqual(TEXT("The Built tile's Tile Value is 1"), Game.BuiltTileValue(), 1);
	TestEqual(TEXT("No Population is spent"), Game.Population(), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEDieAdjustWithPopulationTest, "DynastyOfEras.Game.GameMode.Passive.DieAdjust.FreeStepLowersThePopulationCost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEDieAdjustWithPopulationTest::RunTest(const FString& Parameters)
{
	FDieAdjustGame Game;
	UDoETileDefinition* Quarry = Game.Test.AddTile(TEXT("AdjustQuarry"), EDoETileCategory::Building);
	Quarry->Passive = BuildOfCategory(EDoETileCategory::Development);
	if (!TestTrue(TEXT("The game starts"), Game.Start(5, 1, 3)))
	{
		return false;
	}
	Game.Place(Quarry, FHex(-1, 0));
	// Tile Value 2 connects 1, 2 and 3: the rolled 5 needs two steps down, one free and one paid.
	TestTrue(TEXT("Two steps down go through"), Game.BuildAdjusted(Game.Farm, -2, 2).IsActivated());
	TestEqual(TEXT("The Built tile's Tile Value is 3"), Game.BuiltTileValue(), 3);
	TestEqual(TEXT("Only the paid step costs Population"), Game.Population(), 2.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEDieAdjustConditionTest, "DynastyOfEras.Game.GameMode.Passive.DieAdjust.OtherActionOrTargetGetsNoFreeStep",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEDieAdjustConditionTest::RunTest(const FString& Parameters)
{
	const auto BuildFarmDownOne = [this](const TCHAR* What, const FDoEPassive& Passive)
	{
		FDieAdjustGame Game;
		UDoETileDefinition* Owner = Game.Test.AddTile(TEXT("AdjustOwner"), EDoETileCategory::Building);
		Owner->Passive = Passive;
		if (!TestTrue(TEXT("The game starts"), Game.Start(3, 5, 0)))
		{
			return;
		}
		Game.Place(Owner, FHex(-1, 0));
		TestEqual(What, Game.BuildAdjusted(Game.Farm, -1, 1).Rejection, EDoEActionRejection::CannotAfford);
		TestNull(TEXT("Nothing is Built"), Game.Player->GetTerritory()->GetTile(FHex(2, -1)));
	};
	BuildFarmDownOne(TEXT("A Building Build Passive gives no free step to Building a Development"), BuildOfCategory(EDoETileCategory::Building));
	BuildFarmDownOne(TEXT("An Acquire Passive gives no free step to a Build"), DieAdjustOf(EDoEBonusAction::Acquire));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEDieAdjustStackTest, "DynastyOfEras.Game.GameMode.Passive.DieAdjust.DifferentTileTypesAddUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEDieAdjustStackTest::RunTest(const FString& Parameters)
{
	const auto BuildDownTwo = [this](bool bTwoTypes) -> EDoEActionRejection
	{
		FDieAdjustGame Game;
		UDoETileDefinition* Quarry = Game.Test.AddTile(TEXT("AdjustQuarry"), EDoETileCategory::Building);
		Quarry->Passive = BuildOfCategory(EDoETileCategory::Development);
		UDoETileDefinition* Workshop = Game.Test.AddTile(TEXT("AdjustWorkshop"), EDoETileCategory::Building);
		Workshop->Passive = DieAdjustOf(EDoEBonusAction::Build);
		if (!Game.Start(5, 1, 0))
		{
			return EDoEActionRejection::GameNotReady;
		}
		Game.Place(Quarry, FHex(-1, 0));
		Game.Place(bTwoTypes ? Workshop : Quarry, FHex(0, -1));
		// Tile Value 2 connects 1, 2 and 3: the rolled 5 needs two steps down.
		return Game.BuildAdjusted(Game.Farm, -2, 2).Rejection;
	};
	TestEqual(TEXT("Two tile types' free steps add up to two"), BuildDownTwo(true), EDoEActionRejection::None);
	TestEqual(TEXT("Two tiles of one type give their step once"), BuildDownTwo(false), EDoEActionRejection::CannotAfford);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEDieAdjustAlsoTraitTest, "DynastyOfEras.Game.GameMode.Passive.DieAdjust.AlsoTargetTraitsWiden",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEDieAdjustAlsoTraitTest::RunTest(const FString& Parameters)
{
	// Like an Observatory's "Ship or Livestock Build ±1": a category, and also a Trait.
	FDieAdjustGame Game;
	UDoETileDefinition* Observatory = Game.Test.AddTile(TEXT("AdjustObservatory"), EDoETileCategory::Building);
	Observatory->Passive = BuildOfCategory(EDoETileCategory::Ship);
	Observatory->Passive.AlsoTargetTraits.AddTag(DieAdjustTestAnimal);
	UDoETileDefinition* Cattle = Game.Test.AddTile(TEXT("AdjustCattle"), EDoETileCategory::Development);
	Cattle->TraitTags.AddTag(DieAdjustTestAnimal);
	if (!TestTrue(TEXT("The game starts"), Game.Start(3, 5, 0)))
	{
		return false;
	}
	Game.Place(Observatory, FHex(-1, 0));
	TestEqual(TEXT("A tile without the Trait gets no free step"), Game.BuildAdjusted(Game.Farm, -1, 1).Rejection, EDoEActionRejection::CannotAfford);
	TestTrue(TEXT("A tile with the Trait gets the free step"), Game.BuildAdjusted(Cattle, -1, 1).IsActivated());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEDieAdjustAcquireTest, "DynastyOfEras.Game.GameMode.Passive.DieAdjust.AcquireFromTheNextSector",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEDieAdjustAcquireTest::RunTest(const FString& Parameters)
{
	FDieAdjustGame Game;
	UDoETileDefinition* Library = Game.Test.AddTile(TEXT("AdjustLibrary"), EDoETileCategory::Building);
	Library->Passive = DieAdjustOf(EDoEBonusAction::Acquire);
	if (!TestTrue(TEXT("The game starts"), Game.Start(1, 3, 0)))
	{
		return false;
	}
	Game.Place(Library, FHex(-1, 0));
	const IDoEActionHost& Host = *Game.Player->GetActionHost();
	int32 Sector = 0;
	for (int32 Candidate = 1; Candidate <= 6 && Sector == 0; ++Candidate)
	{
		Sector = Host.GetMarketSector(Candidate).IsEmpty() ? 0 : Candidate;
	}
	if (!TestTrue(TEXT("The Market holds a tile"), Sector != 0))
	{
		return false;
	}
	// A roll one above the Sector, without a Golden Age.
	const int32 Rolled = Sector % 6 + 1;
	DoE::Rules::FActionDiceRoll Roll;
	Roll[0] = Rolled;
	Roll[1] = Rolled % 6 + 1;
	Game.Player->ApplyActionDiceRoll(Roll);
	FDoEActionTargetData Acquire = FDoEGameTestWorld::Die(1);
	Acquire.DieSteps = -1;
	Acquire.MarketSector = Sector;
	Acquire.MarketTile = Host.GetMarketSector(Sector)[0];
	TestTrue(TEXT("The Library's free step down takes from the Sector below the roll"),
		Game.Player->HandleActionOnServer(DoE::Tags::Event_Action_Acquire, Acquire.MakeHandle()).IsActivated());
	TestEqual(TEXT("No Population is spent"), Game.Population(), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEDieAdjustInvalidTest, "DynastyOfEras.Game.GameMode.Passive.DieAdjust.InvalidPassiveRefusesStart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEDieAdjustInvalidTest::RunTest(const FString& Parameters)
{
	const auto RefusesStart = [this](const TCHAR* What, TFunctionRef<void(FDoEPassive&)> Break)
	{
		FDoEGameTestWorld Test(2);
		UDoETileDefinition* Owner = Test.AddTile(TEXT("AdjustOwner"), EDoETileCategory::Building);
		Owner->Passive = DieAdjustOf(EDoEBonusAction::Build);
		Break(Owner->Passive);
		TestFalse(What, Test.StartGame());
	};
	RefusesStart(TEXT("No free step refuses the start"), [](FDoEPassive& Passive) { Passive.DieSteps = 0; });
	RefusesStart(TEXT("A Grow, which reads no die value, refuses the start"), [](FDoEPassive& Passive) { Passive.BonusAction = EDoEBonusAction::Grow; });
	RefusesStart(TEXT("A Sell, which reads no die value, refuses the start"), [](FDoEPassive& Passive) { Passive.BonusAction = EDoEBonusAction::Sell; });
	RefusesStart(TEXT("A tile condition on a Trade, which takes no tile, refuses the start"), [](FDoEPassive& Passive)
	{
		Passive.BonusAction = EDoEBonusAction::Trade;
		Passive.Condition = EDoEPassiveCondition::TileCategory;
	});
	RefusesStart(TEXT("A tag outside Tile.Trait among the also-target Traits refuses the start"), [](FDoEPassive& Passive)
	{
		Passive.AlsoTargetTraits.AddTag(DoE::Tags::Tile_Trait);
	});
	return true;
}

#endif
