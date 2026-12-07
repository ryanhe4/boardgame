#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Engine/LocalPlayer.h"
#include "GAS/DoEActionEffects.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoETerritoryBoard.h"
#include "Rules/DoEActions.h"
#include "DoERulesTestUtils.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	UDoETileDefinition* BuildComposerFarmOf(const FDoEGameTestWorld& Test)
	{
		return Test.GameMode->Eras[0]->MarketTiles[0].Tile;
	}

	/** Puts TileId into the Player's lowest empty Holding Area slot and publishes it, as an Acquire does. */
	void BuildComposerHold(ADoEPlayerState* Player, FName TileId)
	{
		Player->GetMutableHoldingArea().Add(TileId, Player->GetRuleModifiers().HoldingAreaSlots);
		Player->PublishPlayerMirrors();
	}

	TSet<FIntPoint> BuildComposerHexSet(const TArray<FIntPoint>& Hexes)
	{
		return TSet<FIntPoint>(Hexes);
	}

	bool BuildComposerHasHangul(const FString& Text)
	{
		for (const TCHAR Character : Text)
		{
			if (Character >= 0xAC00 && Character <= 0xD7A3)
			{
				return true;
			}
		}
		return false;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerBuildEmptyHoldingTest, "DynastyOfEras.Presentation.ActionComposer.Build.IsOffWithAnEmptyHoldingArea",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerBuildEmptyHoldingTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Test.Active()));
	Composer->ChooseDie(1);

	const FDoEComposerOption Build = Composer->GetActionOption(EDoEComposedAction::Build);
	TestFalse(TEXT("Build is off with nothing in the Holding Area"), Build.bEnabled);
	TestEqual(TEXT("Because the Holding Area is empty"), Build.Block, EDoEComposerBlock::HoldingAreaEmpty);
	TestTrue(TEXT("The reason is shown in Korean"), BuildComposerHasHangul(UDoEActionComposer::GetOptionReasonText(Build).ToString()));
	TestFalse(TEXT("Choosing Build is refused"), Composer->ChooseAction(EDoEComposedAction::Build));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerBuildHighlightTest, "DynastyOfEras.Presentation.ActionComposer.Build.HighlightsTheBuildableHexes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerBuildHighlightTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
	const UDoETileDefinition* Farm = BuildComposerFarmOf(Test);
	BuildComposerHold(Player, Farm->GetTileId());
	// A Farm next to a placed Farm of Tile Value 1 at (2, 0): with a 4, only the Capital's neighbors connect.
	FDoEGameTestWorld::Place(Player, Farm, DoE::Rules::FHex(2, 0));
	Player->PublishPlayerMirrors();
	DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 4);

	TestTrue(TEXT("Action Die 1 is chosen"), Composer->ChooseDie(1));
	TestTrue(TEXT("Build is on with a tile in the Holding Area"), Composer->GetActionOption(EDoEComposedAction::Build).bEnabled);
	TestTrue(TEXT("Build is chosen"), Composer->ChooseAction(EDoEComposedAction::Build));
	TestEqual(TEXT("No hex is highlighted before a tile is chosen"), Composer->GetHighlightedHexes().Num(), 0);
	TestEqual(TEXT("Confirm waits for the tile"), Composer->GetConfirmOption().Block, EDoEComposerBlock::NoBuildTileChosen);
	TestFalse(TEXT("An empty Holding Area slot cannot be chosen"), Composer->ChooseHoldingAreaSlot(2));

	TestTrue(TEXT("The Farm's slot is chosen"), Composer->ChooseHoldingAreaSlot(1));
	TestEqual(TEXT("It is the chosen slot"), Composer->GetChosenHoldingAreaSlot(), 1);
	const TSet<FIntPoint> Highlighted = BuildComposerHexSet(Composer->GetHighlightedHexes());
	const TSet<FIntPoint> CapitalNeighbors = { { 1, 0 }, { 1, -1 }, { 0, -1 }, { -1, 0 }, { -1, 1 }, { 0, 1 } };
	TestTrue(TEXT("The Capital's six neighbors are highlighted, not the hexes by the Farm"),
		Highlighted.Num() == CapitalNeighbors.Num() && Highlighted.Includes(CapitalNeighbors));

	TSet<FIntPoint> Buildable;
	for (const DoE::Rules::FHex& Hex : DoE::Rules::FindBuildableHexes(*Player->GetTerritory(), Farm->ToTileSpec().GetValue(), 4, Player->GetRuleModifiers(), DoE::Test::NoTileSpec))
	{
		Buildable.Add(FIntPoint(Hex.Q, Hex.R));
	}
	TestTrue(TEXT("The highlight is what FindBuildableHexes allows"), Highlighted.Num() == Buildable.Num() && Highlighted.Includes(Buildable));

	TestEqual(TEXT("Confirm waits for a hex"), Composer->GetConfirmOption().Block, EDoEComposerBlock::NoHexChosen);
	TestFalse(TEXT("A hex that is not highlighted cannot be chosen"), Composer->ChooseHex(3, 0));
	TestFalse(TEXT("Nor the Capital's"), Composer->ChooseHex(0, 0));
	TestEqual(TEXT("The Capital's hex is off because it is taken"), Composer->GetHexOption(0, 0).Rejection, EDoEActionRejection::HexOccupied);
	TestEqual(TEXT("The refused click's reason is the one shown"), Composer->GetReasonText().ToString(),
		UDoEActionComposer::GetRejectionText(EDoEActionRejection::HexOccupied).ToString());
	TestTrue(TEXT("A highlighted hex is chosen"), Composer->ChooseHex(1, 0));
	TestEqual(TEXT("It is the chosen hex"), Composer->GetChosenHex(), FIntPoint(1, 0));
	TestTrue(TEXT("Confirm is on"), Composer->GetConfirmOption().bEnabled);

	Composer->Back();
	TestFalse(TEXT("Back drops the hex"), Composer->GetConfirmOption().bEnabled);
	TestEqual(TEXT("Back keeps the tile"), Composer->GetChosenHoldingAreaSlot(), 1);
	Composer->Back();
	TestEqual(TEXT("Back again drops the tile"), Composer->GetChosenHoldingAreaSlot(), 0);
	TestEqual(TEXT("And its highlight"), Composer->GetHighlightedHexes().Num(), 0);
	TestEqual(TEXT("Build stays chosen"), Composer->GetChosenAction(), EDoEComposedAction::Build);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerBuildNoHexTest, "DynastyOfEras.Presentation.ActionComposer.Build.ShowsWhyNoHexIsBuildable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerBuildNoHexTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoETileDefinition* Farm = BuildComposerFarmOf(Test);
	// The test Territory is all Plains.
	Farm->AllowedTerrain = { EDoETerrain::Mountain };
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
	BuildComposerHold(Player, Farm->GetTileId());

	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Build);
	TestTrue(TEXT("The tile can still be chosen"), Composer->ChooseHoldingAreaSlot(1));
	TestEqual(TEXT("No hex is highlighted"), Composer->GetHighlightedHexes().Num(), 0);
	const FDoEComposerOption Confirm = Composer->GetConfirmOption();
	TestFalse(TEXT("Confirm is off"), Confirm.bEnabled);
	TestEqual(TEXT("Because the tile has nowhere to go"), Confirm.Block, EDoEComposerBlock::NoBuildableHex);
	TestTrue(TEXT("The reason is shown in Korean"), BuildComposerHasHangul(UDoEActionComposer::GetOptionReasonText(Confirm).ToString()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerBuildConfirmTest, "DynastyOfEras.Presentation.ActionComposer.Build.ConfirmsABuildOnTheServer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerBuildConfirmTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
	const UDoETileDefinition* Farm = BuildComposerFarmOf(Test);
	BuildComposerHold(Player, Farm->GetTileId());

	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Build);
	Composer->ChooseHoldingAreaSlot(1);
	Composer->ChooseHex(0, 1);
	TestTrue(TEXT("The request is sent"), Composer->Confirm());

	const DoE::Rules::FPlacedTile* Built = Player->GetTerritory()->GetTile(DoE::Rules::FHex(0, 1));
	if (TestNotNull(TEXT("The server Builds the tile on the chosen hex"), Built))
	{
		TestEqual(TEXT("It is the Farm"), Built->TileId, Farm->GetTileId());
	}
	TestTrue(TEXT("The Holding Area slot is emptied"), Player->GetHoldingArea().GetSlot(1).IsNone());
	TestTrue(TEXT("Action Die 1 is used"), FDoEGameTestWorld::HasTag(Player, DoE::Tags::State_ActionDie_1_Used));
	TestEqual(TEXT("The chosen die is cleared"), Composer->GetChosenDie(), 0);
	TestEqual(TEXT("The chosen slot is cleared"), Composer->GetChosenHoldingAreaSlot(), 0);
	TestEqual(TEXT("The highlight is cleared"), Composer->GetHighlightedHexes().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETerritoryBoardHighlightTest, "DynastyOfEras.Presentation.TerritoryBoard.HighlightsTheHexesItIsGiven",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETerritoryBoardHighlightTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoETerritoryBoard* Board = Test.World->SpawnActor<ADoETerritoryBoard>();
	Board->ShowTerritoryOf(Test.Active());
	TestEqual(TEXT("Nothing is highlighted at first"), Board->GetNumHighlightedHexes(), 0);

	Board->SetHighlightedHexes({ FIntPoint(1, 0), FIntPoint(0, 1) });
	TestEqual(TEXT("Both hexes are highlighted"), Board->GetNumHighlightedHexes(), 2);
	TestTrue(TEXT("(1, 0) is highlighted"), Board->IsHexHighlighted(1, 0));
	TestTrue(TEXT("(0, 1) is highlighted"), Board->IsHexHighlighted(0, 1));
	TestFalse(TEXT("(-1, 0) is not"), Board->IsHexHighlighted(-1, 0));

	Board->SetHighlightedHexes({ FIntPoint(-1, 0) });
	TestFalse(TEXT("A new list replaces the old one"), Board->IsHexHighlighted(1, 0));
	TestTrue(TEXT("The new hex is highlighted"), Board->IsHexHighlighted(-1, 0));
	Board->SetHighlightedHexes({});
	TestEqual(TEXT("An empty list clears the highlight"), Board->GetNumHighlightedHexes(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETerritoryBoardChosenHexTest, "DynastyOfEras.Presentation.TerritoryBoard.MarksTheChosenHex",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETerritoryBoardChosenHexTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoETerritoryBoard* Board = Test.World->SpawnActor<ADoETerritoryBoard>();
	Board->ShowTerritoryOf(Test.Active());
	TestFalse(TEXT("No hex is marked at first"), Board->GetChosenHex().IsSet());

	Board->SetChosenHex(FIntPoint(1, 0));
	TestEqual(TEXT("The chosen hex is marked"), Board->GetChosenHex().Get(FIntPoint::ZeroValue), FIntPoint(1, 0));
	Board->SetChosenHex(FIntPoint(0, 1));
	TestEqual(TEXT("A new hex replaces it"), Board->GetChosenHex().Get(FIntPoint::ZeroValue), FIntPoint(0, 1));
	Board->SetChosenHex(TOptional<FIntPoint>());
	TestFalse(TEXT("Unset clears the mark"), Board->GetChosenHex().IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETerritoryBoardHexUnderRayTest, "DynastyOfEras.Presentation.TerritoryBoard.FindsTheHexUnderARay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETerritoryBoardHexUnderRayTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoETerritoryBoard* Board = Test.World->SpawnActor<ADoETerritoryBoard>();
	Board->ShowTerritoryOf(Test.Active());
	Board->SetActorLocationAndRotation(FVector(500.0, -300.0, 20.0), FRotator(0.0, 90.0, 0.0));

	FIntPoint Hex;
	const FVector Above = Board->GetHexWorldLocation(1, -1) + FVector(-300.0, 100.0, 1000.0);
	TestTrue(TEXT("A ray onto a hex finds it"), Board->FindHexUnderRay(Above, Board->GetHexWorldLocation(1, -1) - Above, Hex));
	TestEqual(TEXT("It is that hex"), Hex, FIntPoint(1, -1));
	const FVector OffBoard = Board->GetHexWorldLocation(10, 0);
	TestFalse(TEXT("A ray onto the table beside the Territory finds none"),
		Board->FindHexUnderRay(OffBoard + FVector(0.0, 0.0, 1000.0), FVector(0.0, 0.0, -1.0), Hex));
	TestFalse(TEXT("A ray pointing up finds none"), Board->FindHexUnderRay(Above, FVector(0.0, 0.0, 1.0), Hex));
	return true;
}

#endif
