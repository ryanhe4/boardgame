#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoEBoardView.h"
#include "Presentation/DoEMarketBoard.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	/**
	 * Adds the Temple (a Building) to the Ancient Market, many copies, and a Library, a Building outside every dealt
	 * Market whose Build Effect is a limited Acquire of a Building. Returns the Library. Call before StartGame.
	 */
	UDoETileDefinition* LimitedComposerAddContent(const FDoEGameTestWorld& Test)
	{
		Test.AddTile(TEXT("Temple"), EDoETileCategory::Building);
		Test.GameMode->Eras[0]->MarketTiles.Last().Count = 12;
		UDoETileDefinition* Library = Test.AddTile(TEXT("Library"), EDoETileCategory::Building);
		Test.GameMode->Eras.Last()->MarketTiles.Add(Test.GameMode->Eras[0]->MarketTiles.Pop());
		Library->LimitedAcquireCategories = { EDoETileCategory::Building };
		return Library;
	}

	/** The Market Sectors holding TileId, ascending. */
	TArray<int32> LimitedComposerSectorsOf(const FDoEGameTestWorld& Test, FName TileId)
	{
		TArray<int32> Sectors;
		for (int32 Sector = 1; Sector <= 6; ++Sector)
		{
			if (Test.GameState->GetMarketSector(Sector).Contains(TileId))
			{
				Sectors.Add(Sector);
			}
		}
		return Sectors;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedAcquireComposerTakeTest,
	"DynastyOfEras.Presentation.ActionComposer.LimitedAcquire.ChoosesItAndOnlyItsTargets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedAcquireComposerTakeTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Library = LimitedComposerAddContent(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
	const FDoEComposerOption Before = Composer->GetLimitedActionOption(1);
	TestFalse(TEXT("No limited action can be chosen before one is pending"), Before.bEnabled);
	TestEqual(TEXT("Because none waits"), Before.Rejection, EDoEActionRejection::NotALimitedAction);

	const TArray<int32> TempleSectors = LimitedComposerSectorsOf(Test, TEXT("Temple"));
	const TArray<int32> FarmSectors = LimitedComposerSectorsOf(Test, TEXT("Farm"));
	if (!TestTrue(TEXT("The Market offers a Temple and a Farm"), !TempleSectors.IsEmpty() && !FarmSectors.IsEmpty())
		|| !TestTrue(TEXT("The Player Builds the Library"), Test.BuildNextToCapital(Library).IsActivated()))
	{
		return false;
	}
	TestTrue(TEXT("The limited Acquire can be chosen"), Composer->GetLimitedActionOption(1).bEnabled);
	TestFalse(TEXT("There is none at place 2"), Composer->GetLimitedActionOption(2).bEnabled);
	TestFalse(TEXT("Market tiles are not highlighted before it is chosen"),
		Composer->GetHighlightedMarketTiles(TempleSectors[0]).Contains(FName(TEXT("Temple"))));
	if (!TestTrue(TEXT("The Player chooses the limited Acquire"), Composer->ChooseLimitedAction(1)))
	{
		return false;
	}
	TestEqual(TEXT("It is the chosen place"), Composer->GetChosenLimitedAction(), 1);
	TestEqual(TEXT("It is an Acquire"), Composer->GetChosenAction(), EDoEComposedAction::Acquire);
	TestEqual(TEXT("The Sectors holding a target are highlighted, whatever the dice"), Composer->GetHighlightedMarketSectors(), TempleSectors);
	TestEqual(TEXT("A Temple is highlighted"), Composer->GetHighlightedMarketTiles(TempleSectors[0]), TArray<FName>{ TEXT("Temple") });
	TestTrue(TEXT("A Farm is not"), !Composer->GetHighlightedMarketTiles(FarmSectors[0]).Contains(FName(TEXT("Farm"))));
	const FDoEComposerOption Farm = Composer->GetMarketTileOption(FarmSectors[0], TEXT("Farm"));
	TestFalse(TEXT("A Farm cannot be chosen"), Farm.bEnabled);
	TestEqual(TEXT("Because the limited Acquire does not allow it"), Farm.Rejection, EDoEActionRejection::TileNotAllowed);
	TestFalse(TEXT("Choosing it is refused"), Composer->ChooseMarketTile(FarmSectors[0], TEXT("Farm")));
	TestTrue(TEXT("A Temple is chosen"), Composer->ChooseMarketTile(TempleSectors[0], TEXT("Temple")));

	ADoEMarketBoard* Board = Test.World->SpawnActor<ADoEMarketBoard>();
	Board->ShowMarketOf(Test.GameState);
	Board->SetHighlightedTiles(TempleSectors[0], Composer->GetHighlightedMarketTiles(TempleSectors[0]));
	const int32 TempleIndex = Board->GetSectorTilesShown(TempleSectors[0]).IndexOfByKey(FName(TEXT("Temple")));
	TestTrue(TEXT("The board raises a highlighted tile"), Board->IsTileHighlighted(TempleSectors[0], TempleIndex));
	const int32 FarmIndex = Board->GetSectorTilesShown(FarmSectors[0]).IndexOfByKey(FName(TEXT("Farm")));
	TestFalse(TEXT("and leaves the others"), Board->IsTileHighlighted(FarmSectors[0], FarmIndex));

	TestTrue(TEXT("Confirm is on"), Composer->GetConfirmOption().bEnabled);
	TestTrue(TEXT("Confirm sends it"), Composer->Confirm());
	TestEqual(TEXT("The Temple is in the Holding Area"), Player->GetHoldingArea().GetSlot(1), FName(TEXT("Temple")));
	TestFalse(TEXT("Action Die 2 is not used"), FDoEGameTestWorld::HasTag(Player, DoE::Tags::State_ActionDie_2_Used));
	TestFalse(TEXT("The turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELimitedAcquireComposerDeclineTest,
	"DynastyOfEras.Presentation.ActionComposer.LimitedAcquire.DeclinesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELimitedAcquireComposerDeclineTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoETileDefinition* Library = LimitedComposerAddContent(Test);
	Library->FreeActions = 1;
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
	if (!TestTrue(TEXT("The Player Builds the Library"), Test.BuildNextToCapital(Library).IsActivated()))
	{
		return false;
	}
	TestEqual(TEXT("The Free Action is a task of its own"), Composer->GetTask(), EDoEComposerTask::FreeAction);
	const FDoEComposerOption FreeAction = Composer->GetLimitedActionOption(1);
	TestFalse(TEXT("A Free Action is not a limited action"), FreeAction.bEnabled);
	TestEqual(TEXT("So place 1 is refused"), FreeAction.Rejection, EDoEActionRejection::NotALimitedAction);
	TestFalse(TEXT("Nothing to decline before one is chosen"), Composer->GetDeclineLimitedActionOption().bEnabled);
	TestTrue(TEXT("The limited Acquire at place 2 is chosen before the Free Action"), Composer->ChooseLimitedAction(2));
	TestTrue(TEXT("It can be declined"), Composer->DeclineLimitedAction());
	TestEqual(TEXT("Only the Free Action is left"), Test.GameState->GetProgress().PendingActions.Num(), 1);
	TestEqual(TEXT("The choice is done with"), Composer->GetChosenLimitedAction(), 0);
	TestTrue(TEXT("The Holding Area stays empty"), Player->GetHoldingArea().GetSlot(1).IsNone());
	TestTrue(TEXT("The turn stays for the Free Action"), Test.Active() == Player);
	return true;
}

#endif
