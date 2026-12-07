#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"
#include "Presentation/DoEActionComposer.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoECityRingBuildingGameTest, "DynastyOfEras.Game.GameMode.CityRing.OneBuildingOfATypePerCityRing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoECityRingBuildingGameTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Library = Test.AddTile(TEXT("Library"), EDoETileCategory::Building);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	// A Library, Tile Value 1, in the Capital's City Ring east of the Capital.
	FDoEGameTestWorld::Place(Player, Library, FHex(1, 0));
	const FHex WestOfCapital(-1, 0);

	TestEqual(TEXT("An Action Die Build of a second Library in the Capital's City Ring is refused"),
		Test.BuildNextToCapital(Library, false, WestOfCapital).Rejection, EDoEActionRejection::BuildingAlreadyInCityRing);
	Test.GameMode->GrantPendingAction(*Player, { DoE::Rules::EPendingActionKind::FreeAction });
	TestEqual(TEXT("So is a Free Action Build"), Test.BuildNextToCapital(Library, true, WestOfCapital).Rejection,
		EDoEActionRejection::BuildingAlreadyInCityRing);
	TestTrue(TEXT("A hex in no City Ring takes the Library, next to the first"),
		Test.BuildNextToCapital(Library, true, FHex(2, 0)).IsActivated());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoECityRingBuildingComposerTest, "DynastyOfEras.Presentation.ActionComposer.Build.LeavesOutCityRingsHoldingTheBuilding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoECityRingBuildingComposerTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Library = Test.AddTile(TEXT("Library"), EDoETileCategory::Building);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
	FDoEGameTestWorld::Place(Player, Library, FHex(1, 0));
	Player->GetMutableHoldingArea().Add(Library->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
	Player->PublishPlayerMirrors();
	DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 1);

	TestTrue(TEXT("Action Die 1 is chosen"), Composer->ChooseDie(1));
	TestTrue(TEXT("Build is chosen"), Composer->ChooseAction(EDoEComposedAction::Build));
	TestTrue(TEXT("The Library's slot is chosen"), Composer->ChooseHoldingAreaSlot(1));

	const TSet<FIntPoint> Highlighted(Composer->GetHighlightedHexes());
	const TSet<FIntPoint> OutsideTheRing = { { 2, -1 }, { 2, 0 }, { 1, 1 } };
	TestTrue(TEXT("Only the Library's neighbors outside the Capital's City Ring are highlighted"),
		Highlighted.Num() == OutsideTheRing.Num() && Highlighted.Includes(OutsideTheRing));
	TestEqual(TEXT("A hex in the Capital's City Ring shows why"), Composer->GetHexOption(-1, 0).Rejection,
		EDoEActionRejection::BuildingAlreadyInCityRing);
	return true;
}

#endif
