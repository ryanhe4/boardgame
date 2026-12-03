#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Engine/LocalPlayer.h"
#include "Presentation/DoEActionComposer.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	int32 AcquireComposerDieValueOf(const ADoEPlayerState* Player, int32 DieIndex)
	{
		return FMath::RoundToInt32(FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::FindActionDie(DieIndex)->Value));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEAcquireComposerHighlightTest, "DynastyOfEras.Presentation.ActionComposer.Acquire.HighlightsTheSectorOfTheDie",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEAcquireComposerHighlightTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(First));
	const int32 DieValue = AcquireComposerDieValueOf(First, 2);

	TestTrue(TEXT("No Sector is highlighted before Acquire is chosen"), Composer->GetHighlightedMarketSectors().IsEmpty());
	Composer->ChooseDie(2);
	TestTrue(TEXT("Acquire is on"), Composer->GetActionOption(EDoEComposedAction::Acquire).bEnabled);
	TestTrue(TEXT("Acquire is chosen"), Composer->ChooseAction(EDoEComposedAction::Acquire));
	TestEqual(TEXT("The Sector of the die value is highlighted, and only it"), Composer->GetHighlightedMarketSectors(), TArray<int32>{ DieValue });

	Composer->Back();
	TestTrue(TEXT("Stepping back from Acquire drops the highlight"), Composer->GetHighlightedMarketSectors().IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEAcquireComposerOtherSectorTest, "DynastyOfEras.Presentation.ActionComposer.Acquire.RefusesATileOfAnotherSector",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEAcquireComposerOtherSectorTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(First));
	const int32 OtherSector = AcquireComposerDieValueOf(First, 1) % 6 + 1;
	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Acquire);

	const FDoEComposerOption Tile = Composer->GetMarketTileOption(OtherSector, TEXT("Farm"));
	TestFalse(TEXT("A tile of another Sector is off"), Tile.bEnabled);
	TestEqual(TEXT("Because its Sector does not match the die"), Tile.Rejection, EDoEActionRejection::SectorDoesNotMatchDie);
	TestFalse(TEXT("The reason is shown"), UDoEActionComposer::GetOptionReasonText(Tile).IsEmpty());
	TestFalse(TEXT("Choosing it is refused"), Composer->ChooseMarketTile(OtherSector, TEXT("Farm")));
	TestEqual(TEXT("No tile is chosen"), Composer->GetChosenMarketSector(), 0);
	TestEqual(TEXT("The refused click's reason is the one shown"), Composer->GetReasonText().ToString(),
		UDoEActionComposer::GetRejectionText(EDoEActionRejection::SectorDoesNotMatchDie).ToString());
	const FDoEComposerOption Confirm = Composer->GetConfirmOption();
	TestFalse(TEXT("Confirm is off without a tile"), Confirm.bEnabled);
	TestEqual(TEXT("Because no tile is chosen"), Confirm.Block, EDoEComposerBlock::NoMarketTileChosen);
	Composer->ChooseMarketTile(AcquireComposerDieValueOf(First, 1), TEXT("Farm"));
	TestTrue(TEXT("A choice taken drops the refused click's reason"), Composer->GetReasonText().IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEAcquireComposerNoTileTest, "DynastyOfEras.Presentation.ActionComposer.Acquire.IsOffWithNoTileInReach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEAcquireComposerNoTileTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(First));
	const int32 DieValue = AcquireComposerDieValueOf(First, 1);
	const int32 OtherSector = DieValue % 6 + 1;

	// Only a Sector out of the die's reach holds a tile.
	TArray<FDoEMarketSector> Market;
	Market.SetNum(6);
	Market[OtherSector - 1].Tiles.Add(TEXT("Farm"));
	Test.GameState->SetMarket(Market);
	Composer->ChooseDie(1);

	const FDoEComposerOption Acquire = Composer->GetActionOption(EDoEComposedAction::Acquire);
	TestFalse(TEXT("Acquire is off"), Acquire.bEnabled);
	TestEqual(TEXT("Because no tile in reach can be Acquired"), Acquire.Block, EDoEComposerBlock::NoAcquirableTile);
	TestFalse(TEXT("The reason has a text"), UDoEActionComposer::GetOptionReasonText(Acquire).IsEmpty());
	TestTrue(TEXT("The reason is listed under the actions"), Composer->GetActionsReasonText().ToString().Contains(
		UDoEActionComposer::GetBlockText(EDoEComposerBlock::NoAcquirableTile).ToString()));
	TestFalse(TEXT("Clicking Acquire is refused"), Composer->ChooseAction(EDoEComposedAction::Acquire));
	TestEqual(TEXT("No action is chosen"), Composer->GetChosenAction(), EDoEComposedAction::None);

	Market[DieValue - 1].Tiles.Add(TEXT("Farm"));
	Test.GameState->SetMarket(Market);
	TestTrue(TEXT("A tile in the die's Sector turns Acquire on"), Composer->GetActionOption(EDoEComposedAction::Acquire).bEnabled);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEAcquireComposerConfirmTest, "DynastyOfEras.Presentation.ActionComposer.Acquire.ConfirmsAnAcquireOnTheServer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEAcquireComposerConfirmTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(First));
	const int32 Sector = AcquireComposerDieValueOf(First, 1);
	const int32 TilesBefore = Test.GameState->GetMarketSector(Sector).Num();
	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Acquire);

	TestTrue(TEXT("A tile of the highlighted Sector is on"), Composer->GetMarketTileOption(Sector, TEXT("Farm")).bEnabled);
	TestTrue(TEXT("It is chosen"), Composer->ChooseMarketTile(Sector, TEXT("Farm")));
	TestEqual(TEXT("Its Sector is the chosen one"), Composer->GetChosenMarketSector(), Sector);
	TestEqual(TEXT("It is the chosen tile"), Composer->GetChosenMarketTile(), FName(TEXT("Farm")));
	TestTrue(TEXT("With room in the Holding Area no slot is needed"), Composer->GetConfirmOption().bEnabled);

	TestTrue(TEXT("The request is sent"), Composer->Confirm());
	TestEqual(TEXT("The tile goes into the Holding Area"), First->GetHoldingArea().GetSlot(1), FName(TEXT("Farm")));
	TestEqual(TEXT("It leaves the Market"), Test.GameState->GetMarketSector(Sector).Num(), TilesBefore - 1);
	TestEqual(TEXT("The chosen die is cleared"), Composer->GetChosenDie(), 0);
	TestEqual(TEXT("The chosen tile is cleared"), Composer->GetChosenMarketSector(), 0);
	TestTrue(TEXT("The highlight is gone"), Composer->GetHighlightedMarketSectors().IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEAcquireComposerDiscardTest, "DynastyOfEras.Presentation.ActionComposer.Acquire.AsksForADiscardSlotWhenTheHoldingAreaIsFull",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEAcquireComposerDiscardTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(First));
	const int32 NumSlots = First->GetRuleModifiers().HoldingAreaSlots;
	First->GetMutableHoldingArea().Add(TEXT("Temple"), NumSlots);
	First->GetMutableHoldingArea().Add(TEXT("Mine"), NumSlots);
	First->GetMutableHoldingArea().Add(TEXT("Port"), NumSlots);
	const int32 Sector = AcquireComposerDieValueOf(First, 1);

	TestFalse(TEXT("No slot can be chosen before an Acquire"), Composer->ChooseHoldingAreaSlot(2));
	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Acquire);
	TestTrue(TEXT("A tile can still be chosen"), Composer->ChooseMarketTile(Sector, TEXT("Farm")));
	const FDoEComposerOption Confirm = Composer->GetConfirmOption();
	TestFalse(TEXT("Confirm is off without a slot to discard"), Confirm.bEnabled);
	TestEqual(TEXT("Because the full Holding Area needs one"), Confirm.Block, EDoEComposerBlock::NoDiscardSlotChosen);
	TestFalse(TEXT("A slot the Holding Area lacks is refused"), Composer->ChooseHoldingAreaSlot(NumSlots + 1));

	TestTrue(TEXT("Slot 2 is chosen to discard"), Composer->ChooseHoldingAreaSlot(2));
	TestEqual(TEXT("It is the chosen slot"), Composer->GetChosenHoldingAreaSlot(), 2);
	TestTrue(TEXT("Confirm is on"), Composer->GetConfirmOption().bEnabled);
	Composer->Back();
	TestEqual(TEXT("Back drops the slot first"), Composer->GetChosenHoldingAreaSlot(), 0);
	TestEqual(TEXT("And keeps the tile"), Composer->GetChosenMarketTile(), FName(TEXT("Farm")));
	Composer->ChooseHoldingAreaSlot(2);

	TestTrue(TEXT("The request is sent"), Composer->Confirm());
	TestEqual(TEXT("Slot 2's tile is discarded for the new one"), First->GetHoldingArea().GetSlot(2), FName(TEXT("Farm")));
	TestEqual(TEXT("The other slots keep theirs"), First->GetHoldingArea().GetSlot(1), FName(TEXT("Temple")));
	TestEqual(TEXT("The chosen slot is cleared"), Composer->GetChosenHoldingAreaSlot(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEAcquireComposerRoomTest, "DynastyOfEras.Presentation.ActionComposer.Acquire.TakesNoDiscardSlotWithRoom",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEAcquireComposerRoomTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(First));
	First->GetMutableHoldingArea().Add(TEXT("Temple"), First->GetRuleModifiers().HoldingAreaSlots);
	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Acquire);
	Composer->ChooseMarketTile(AcquireComposerDieValueOf(First, 1), TEXT("Farm"));

	const FDoEComposerOption Slot = Composer->GetHoldingAreaSlotOption(1);
	TestFalse(TEXT("A discard slot is off while the Holding Area has room"), Slot.bEnabled);
	TestEqual(TEXT("Because nothing needs discarding"), Slot.Rejection, EDoEActionRejection::InvalidDiscardSlot);
	TestFalse(TEXT("Choosing one is refused"), Composer->ChooseHoldingAreaSlot(1));
	return true;
}

#endif
