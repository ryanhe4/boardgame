#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"
#include "NativeGameplayTags.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	// A Trait only these tests use, so they do not wait on the standard content's Traits.
	UE_DEFINE_GAMEPLAY_TAG_STATIC(ActionBonusTestAnimal, "Tile.Trait.ActionBonusTestAnimal");

	DoE::Rules::FPlayerStock ActionBonusStockOf(const ADoEPlayerState* Player)
	{
		return DoE::GAS::GetStock(*Player->GetAbilitySystemComponent());
	}

	/** An action bonus Passive: VictoryPoints each time its Player takes Action. */
	FDoEPassive ActionBonusOf(EDoEBonusAction Action, int32 VictoryPoints)
	{
		FDoEPassive Passive;
		Passive.Kind = EDoEPassiveKind::ActionBonus;
		Passive.BonusAction = Action;
		Passive.BonusVictoryPoints = VictoryPoints;
		return Passive;
	}

	/** "Build of a tile with the test animal Trait: +1 VP", like a Stable's. */
	FDoEPassive AnimalBuildBonus()
	{
		FDoEPassive Passive = ActionBonusOf(EDoEBonusAction::Build, 1);
		Passive.Condition = EDoEPassiveCondition::Trait;
		Passive.ConditionTrait = ActionBonusTestAnimal;
		return Passive;
	}

	/**
	 * Starts the game with two Toll Houses ("Trade: +1 Gold") on the active Player's Territory, 5 more Food to Trade and a
	 * 2 on Action Die 1. Returns that Player, or nullptr if the game did not start.
	 */
	ADoEPlayerState* StartWithTradeBonus(const FDoEGameTestWorld& Test)
	{
		UDoETileDefinition* TollHouse = Test.AddTile(TEXT("TollHouse"), EDoETileCategory::Building);
		TollHouse->Passive = ActionBonusOf(EDoEBonusAction::Trade, 0);
		TollHouse->Passive.BonusResources.Gold = 1;
		if (!Test.StartGame())
		{
			return nullptr;
		}
		ADoEPlayerState* Player = Test.Active();
		FDoEGameTestWorld::Place(Player, TollHouse, FHex(-1, 0));
		FDoEGameTestWorld::Place(Player, TollHouse, FHex(0, -1));
		FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
		DoE::Rules::FPlayerStock Goods;
		Goods.Resources.Food = 5;
		DoE::GAS::ApplyStockChange(*Player->GetAbilitySystemComponent(), Goods);
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 2);
		return Player;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionBonusBuildTraitTest, "DynastyOfEras.Game.GameMode.Passive.ActionBonus.BuildOfATraitGivesVictoryPoints",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionBonusBuildTraitTest::RunTest(const FString& Parameters)
{
	const auto BuildGain = [this](bool bAnimal, int32 NumStables) -> int32
	{
		FDoEGameTestWorld Test(2);
		Test.ScoreOnlyPassives();
		UDoETileDefinition* Stable = Test.AddTile(TEXT("Stable"), EDoETileCategory::Building);
		Stable->Passive = AnimalBuildBonus();
		UDoETileDefinition* Cattle = Test.AddTile(TEXT("Cattle"), EDoETileCategory::Development);
		Cattle->TraitTags.AddTag(ActionBonusTestAnimal);
		UDoETileDefinition* Quarry = Test.AddTile(TEXT("Quarry"), EDoETileCategory::Development);
		Quarry->TraitTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Tile.Trait.Mining")));
		if (!TestTrue(TEXT("The game starts with an action bonus Passive"), Test.StartGame()))
		{
			return -1;
		}
		ADoEPlayerState* Player = Test.Active();
		const FHex StableHexes[] = { FHex(-1, 0), FHex(0, -1) };
		for (int32 Index = 0; Index < NumStables; ++Index)
		{
			FDoEGameTestWorld::Place(Player, Stable, StableHexes[Index]);
		}
		const int32 Before = ActionBonusStockOf(Player).VictoryPoints;
		TestTrue(TEXT("The Build goes through"), Test.BuildNextToCapital(bAnimal ? Cattle : Quarry).IsActivated());
		return ActionBonusStockOf(Player).VictoryPoints - Before;
	};
	TestEqual(TEXT("Building a tile with the Trait while the Stable is placed gives 1 more Victory Point"), BuildGain(true, 1), 1);
	TestEqual(TEXT("Building a tile without the Trait gives nothing more"), BuildGain(false, 1), 0);
	TestEqual(TEXT("Without the Stable the same Build gives nothing more"), BuildGain(true, 0), 0);
	TestEqual(TEXT("Two Stables, one tile type, give their bonus once"), BuildGain(true, 2), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionBonusOwnBuildTest, "DynastyOfEras.Game.GameMode.Passive.ActionBonus.AppliesFromTheNextActionOn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionBonusOwnBuildTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.ScoreOnlyPassives();
	UDoETileDefinition* Forum = Test.AddTile(TEXT("Forum"), EDoETileCategory::Building);
	Forum->Passive = ActionBonusOf(EDoEBonusAction::Build, 2);
	UDoETileDefinition* Temple = Test.AddTile(TEXT("Temple"), EDoETileCategory::Building);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const int32 Before = ActionBonusStockOf(Player).VictoryPoints;
	// A Free Action left from earlier keeps the turn going after the Forum's Build.
	Player->GetActionHost()->GrantPendingAction(*Player, { DoE::Rules::EPendingActionKind::FreeAction });
	TestTrue(TEXT("The Forum is Built"), Test.BuildNextToCapital(Forum).IsActivated());
	TestEqual(TEXT("Its own Build does not get its bonus"), ActionBonusStockOf(Player).VictoryPoints - Before, 0);
	TestTrue(TEXT("A Temple is Built with a Free Action"), Test.BuildNextToCapital(Temple, /*bFreeAction=*/true, FHex(-1, 0)).IsActivated());
	TestEqual(TEXT("The Free Action Build gets the Forum's 2 Victory Points"), ActionBonusStockOf(Player).VictoryPoints - Before, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionBonusInvalidTest, "DynastyOfEras.Game.GameMode.Passive.ActionBonus.InvalidBonusRefusesStart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionBonusInvalidTest::RunTest(const FString& Parameters)
{
	const auto RefusesStart = [this](const TCHAR* What, TFunctionRef<void(FDoEPassive&)> Break)
	{
		FDoEGameTestWorld Test(2);
		UDoETileDefinition* Market = Test.AddTile(TEXT("Bazaar"), EDoETileCategory::Building);
		Market->Passive = ActionBonusOf(EDoEBonusAction::Sell, 1);
		Break(Market->Passive);
		TestFalse(What, Test.StartGame());
	};
	RefusesStart(TEXT("An action bonus with no reward refuses the start"), [](FDoEPassive& Passive) { Passive.BonusVictoryPoints = 0; });
	RefusesStart(TEXT("A negative reward refuses the start"), [](FDoEPassive& Passive) { Passive.BonusResources.Gold = -1; });
	RefusesStart(TEXT("A tile condition on a Sell, which takes no tile, refuses the start"), [](FDoEPassive& Passive)
	{
		Passive.Condition = EDoEPassiveCondition::TileCategory;
		Passive.ConditionCategory = EDoETileCategory::Development;
	});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionBonusAcquireGrowTest, "DynastyOfEras.Game.GameMode.Passive.ActionBonus.AcquireAndGrowGiveOnlyTheirOwnBonus",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionBonusAcquireGrowTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.ScoreOnlyPassives();
	UDoETileDefinition* Caravan = Test.AddTile(TEXT("Caravan"), EDoETileCategory::Building);
	Caravan->Passive = ActionBonusOf(EDoEBonusAction::Acquire, 0);
	Caravan->Passive.BonusResources.Gold = 3;
	Caravan->Passive.Condition = EDoEPassiveCondition::TileCategory;
	Caravan->Passive.ConditionCategory = EDoETileCategory::Development;
	UDoETileDefinition* Shrine = Test.AddTile(TEXT("BonusShrine"), EDoETileCategory::Building);
	Shrine->Passive = ActionBonusOf(EDoEBonusAction::Grow, 2);
	if (!TestTrue(TEXT("The game starts with Acquire and Grow bonus Passives"), Test.StartGame()))
	{
		return false;
	}
	ADoEPlayerState* Player = Test.Active();
	FDoEGameTestWorld::Place(Player, Caravan, FHex(-1, 0));
	FDoEGameTestWorld::Place(Player, Shrine, FHex(0, -1));
	FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
	const DoE::Rules::FPlayerStock Before = ActionBonusStockOf(Player);

	const int32 DieValue = FMath::RoundToInt32(FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetActionDie1Attribute()));
	FDoEActionTargetData Acquire = FDoEGameTestWorld::Die(1);
	Acquire.MarketSector = DieValue;
	Acquire.MarketTile = TEXT("Farm");
	if (!TestTrue(TEXT("Acquiring a Farm goes through"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Acquire, Acquire.MakeHandle()).IsActivated()))
	{
		return false;
	}
	const DoE::Rules::FPlayerStock AfterAcquire = ActionBonusStockOf(Player);
	TestEqual(TEXT("Acquiring a Development gives the Caravan's 3 Gold"), AfterAcquire.Resources.Gold - Before.Resources.Gold, 3);
	TestEqual(TEXT("but not the Shrine's Grow bonus"), AfterAcquire.VictoryPoints, Before.VictoryPoints);

	// Acquiring ended the turn; come back to the Player for a Grow.
	while (Test.Active() != Player)
	{
		Test.GrowActive();
	}
	FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
	const DoE::Rules::FPlayerStock BeforeGrow = ActionBonusStockOf(Player);
	TestTrue(TEXT("The Grow goes through"), Test.GrowActive().IsActivated());
	const DoE::Rules::FPlayerStock AfterGrow = ActionBonusStockOf(Player);
	TestEqual(TEXT("Growing gives the Shrine's 2 Victory Points"), AfterGrow.VictoryPoints - BeforeGrow.VictoryPoints, 2);
	TestEqual(TEXT("but not the Caravan's Acquire bonus"), AfterGrow.Resources.Gold, BeforeGrow.Resources.Gold);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionBonusSellTest, "DynastyOfEras.Game.GameMode.Passive.ActionBonus.SellGivesGoldAndPopulation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionBonusSellTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.ScoreOnlyPassives();
	Test.GameMode->GameRules->SellVictoryPointsTwoPlayers = 3;
	UDoETileDefinition* PrintingPress = Test.AddTile(TEXT("PrintingPress"), EDoETileCategory::Building);
	PrintingPress->Passive = ActionBonusOf(EDoEBonusAction::Sell, 0);
	PrintingPress->Passive.BonusResources.Gold = 1;
	UDoETileDefinition* University = Test.AddTile(TEXT("University"), EDoETileCategory::Building);
	University->Passive = ActionBonusOf(EDoEBonusAction::Sell, 0);
	University->Passive.BonusPopulation = 1;
	UDoETileDefinition* Stable = Test.AddTile(TEXT("Stable"), EDoETileCategory::Building);
	Stable->Passive = ActionBonusOf(EDoEBonusAction::Build, 5);
	if (!TestTrue(TEXT("The game starts with Sell bonus Passives"), Test.StartGame()))
	{
		return false;
	}
	ADoEPlayerState* Player = Test.Active();
	FDoEGameTestWorld::Place(Player, PrintingPress, FHex(-1, 0));
	FDoEGameTestWorld::Place(Player, University, FHex(0, -1));
	FDoEGameTestWorld::Place(Player, Stable, FHex(0, 1));
	FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
	const DoE::Rules::FWare Ware{ TEXT("Ware4A"), 4 };
	Player->GetMutableStockpile() = DoE::Rules::FStockpile();
	Player->GetMutableStockpile().Take(TArray<DoE::Rules::FWare>{ Ware });
	Player->PublishPlayerMirrors();
	DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, Ware.Number);
	const DoE::Rules::FPlayerStock Before = ActionBonusStockOf(Player);

	FDoEActionTargetData Sell = FDoEGameTestWorld::Die(1);
	Sell.SoldWareKind = Ware.Type;
	if (!TestTrue(TEXT("The Sell goes through"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Sell, Sell.MakeHandle()).IsActivated()))
	{
		return false;
	}
	const DoE::Rules::FPlayerStock After = ActionBonusStockOf(Player);
	TestEqual(TEXT("1 Gold for the Sell and 1 more from the Printing Press"), After.Resources.Gold - Before.Resources.Gold, 2);
	TestEqual(TEXT("1 Population from the University"), After.Population - Before.Population, 1);
	TestEqual(TEXT("3 Victory Points for the Ware; the Stable's Build bonus does not apply to a Sell"),
		After.VictoryPoints - Before.VictoryPoints, 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionBonusTradeTest, "DynastyOfEras.Game.GameMode.Passive.ActionBonus.TradeGivesGoldOnlyWhenItGoesThrough",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionBonusTradeTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ADoEPlayerState* Player = StartWithTradeBonus(Test);
	if (!TestNotNull(TEXT("The game starts with a Trade bonus Passive"), Player))
	{
		return false;
	}
	const DoE::Rules::FPlayerStock Before = ActionBonusStockOf(Player);

	FDoEActionTargetData Trade = FDoEGameTestWorld::Die(1);
	Trade.TradeFood = 3;
	TestEqual(TEXT("A Trade of 3 goods with a 2 is refused"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Trade, Trade.MakeHandle()).Rejection,
		EDoEActionRejection::TradeExceedsActionDie);
	TestTrue(TEXT("The refused Trade gives no bonus"), ActionBonusStockOf(Player) == Before);

	Trade.TradeFood = 2;
	TestTrue(TEXT("A Trade of 2 goods goes through"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Trade, Trade.MakeHandle()).IsActivated());
	TestEqual(TEXT("2 Gold for the goods and 1 more from the two Toll Houses, one tile type"),
		ActionBonusStockOf(Player).Resources.Gold - Before.Resources.Gold, 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionBonusFreeTradeTest, "DynastyOfEras.Game.GameMode.Passive.ActionBonus.FreeActionTradeGivesGold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionBonusFreeTradeTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ADoEPlayerState* Player = StartWithTradeBonus(Test);
	if (!TestNotNull(TEXT("The game starts with a Trade bonus Passive"), Player))
	{
		return false;
	}
	Player->GetActionHost()->GrantPendingAction(*Player, { DoE::Rules::EPendingActionKind::FreeAction });
	const int32 Before = ActionBonusStockOf(Player).Resources.Gold;
	FDoEActionTargetData FreeTrade = FDoEGameTestWorld::Die(1);
	FreeTrade.bFreeAction = true;
	FreeTrade.FreeActionValue = 1;
	FreeTrade.TradeFood = 1;
	TestTrue(TEXT("A Free Action Trade goes through"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Trade, FreeTrade.MakeHandle()).IsActivated());
	TestEqual(TEXT("1 Gold for the good and 1 more from the Toll Houses"), ActionBonusStockOf(Player).Resources.Gold - Before, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionBonusFreeGrowTest, "DynastyOfEras.Game.GameMode.Passive.ActionBonus.FreeActionGrowInTheSameTurnGivesPopulation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionBonusFreeGrowTest::RunTest(const FString& Parameters)
{
	// The Population a Free Action Grow gives right after Building a tile with or without the Grow bonus.
	const auto FreeGrowGain = [this](bool bBonus) -> int32
	{
		FDoEGameTestWorld Test(2);
		UDoETileDefinition* Shrine = Test.AddTile(TEXT("BonusShrine"), EDoETileCategory::Building);
		if (bBonus)
		{
			Shrine->Passive = ActionBonusOf(EDoEBonusAction::Grow, 0);
			Shrine->Passive.BonusPopulation = 1;
		}
		if (!TestTrue(TEXT("The game starts"), Test.StartGame()))
		{
			return -1;
		}
		ADoEPlayerState* Player = Test.Active();
		Player->GetActionHost()->GrantPendingAction(*Player, { DoE::Rules::EPendingActionKind::FreeAction });
		TestTrue(TEXT("The Shrine is Built"), Test.BuildNextToCapital(Shrine).IsActivated());
		const int32 Before = ActionBonusStockOf(Player).Population;
		FDoEActionTargetData Grow = FDoEGameTestWorld::Die(1);
		Grow.bFreeAction = true;
		Grow.FreeActionValue = 1;
		TestTrue(TEXT("The Free Action Grow goes through"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Grow, Grow.MakeHandle()).IsActivated());
		return ActionBonusStockOf(Player).Population - Before;
	};
	TestEqual(TEXT("A Shrine placed this turn adds 1 Population to the Free Action Grow"), FreeGrowGain(true) - FreeGrowGain(false), 1);
	return true;
}

#endif
