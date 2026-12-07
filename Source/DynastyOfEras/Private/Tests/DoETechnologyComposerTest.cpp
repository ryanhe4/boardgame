#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoEHudWidget.h"
#include "Presentation/DoEPlayerPortraitBar.h"
#include "Presentation/DoETechnologyChoiceWidget.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	/**
	 * A game with Pottery (Ancient, named "도기"), Writing (Ancient, after Pottery) and Bronze Working (Classical), and a
	 * Library tile with 3 Science, started. Returns the first active Player.
	 */
	ADoEPlayerState* StartTechnologyComposerGame(const FDoEGameTestWorld& Test, int32 LibraryScience = 3)
	{
		UDoETechnologyDefinition* Pottery = Test.AddTechnology(TEXT("Pottery"));
		Pottery->DisplayName = FText::FromString(TEXT("도기"));
		Test.AddTechnology(TEXT("Writing"), EDoEEra::Ancient, Pottery);
		Test.AddTechnology(TEXT("BronzeWorking"), EDoEEra::Classical);
		Test.AddTile(TEXT("Library"), EDoETileCategory::Building)->Science = LibraryScience;
		Test.StartGame();
		return Test.Active();
	}

	const UDoETileDefinition* LibraryOf(const FDoEGameTestWorld& Test)
	{
		return Test.GameMode->FindTileDefinition(TEXT("Library"));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyComposerFirstTest, "DynastyOfEras.Presentation.ActionComposer.Technology.WaitingChoiceBlocksActions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyComposerFirstTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ADoEPlayerState* Player = StartTechnologyComposerGame(Test);
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
	FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
	TestEqual(TEXT("Before a threshold the Player acts with an Action Die"), Composer->GetTask(), EDoEComposerTask::ActionDie);

	if (!TestTrue(TEXT("The Library is Built"), Test.BuildNextToCapital(LibraryOf(Test)).IsActivated()))
	{
		return false;
	}
	TestEqual(TEXT("The Technology choice comes first"), Composer->GetTask(), EDoEComposerTask::Technology);
	TestEqual(TEXT("One Technology waits"), Composer->GetTechnologiesLeftToChoose(), 1);

	const FDoEComposerOption Die = Composer->GetDieOption(2);
	TestFalse(TEXT("The unused Action Die is off"), Die.bEnabled);
	TestEqual(TEXT("Because a Technology waits"), Die.Rejection, EDoEActionRejection::TechnologyChoicePending);
	const FDoEComposerOption Grow = Composer->GetActionOption(EDoEComposedAction::Grow);
	TestEqual(TEXT("Grow is off for the same reason"), Grow.Rejection, EDoEActionRejection::TechnologyChoicePending);
	TestEqual(TEXT("So is a Purchase"), Composer->GetActionOption(EDoEComposedAction::Purchase).Rejection,
		EDoEActionRejection::TechnologyChoicePending);
	TestTrue(TEXT("The reason is written out for the dice"), Composer->GetActionsReasonText().ToString().Contains(
		UDoEActionComposer::GetRejectionText(EDoEActionRejection::TechnologyChoicePending).ToString()));
	TestEqual(TEXT("Confirm waits for a choice"), Composer->GetConfirmOption().Block, EDoEComposerBlock::NoChoiceMade);

	TestEqual(TEXT("The Technologies of this Era not yet learned are shown, in the game's order"), Composer->GetTechnologiesShown(),
		TArray<FName>({ TEXT("Pottery"), TEXT("Writing") }));
	TestEqual(TEXT("With their names"), Composer->GetTechnologyName(TEXT("Pottery")).ToString(), FString(TEXT("도기")));
	TestTrue(TEXT("Pottery can be chosen"), Composer->GetTechnologyOption(TEXT("Pottery")).bEnabled);
	const FDoEComposerOption Writing = Composer->GetTechnologyOption(TEXT("Writing"));
	TestFalse(TEXT("Writing cannot"), Writing.bEnabled);
	TestEqual(TEXT("Because its prerequisite is not learned"), Writing.Rejection, EDoEActionRejection::TechnologyPrerequisiteNotLearned);
	TestFalse(TEXT("Choosing it is refused"), Composer->ChooseTechnology(TEXT("Writing")));

	TestEqual(TEXT("The other Player's composer takes no input"),
		FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Test.Waiting()))->GetTask(), EDoEComposerTask::None);

	TestTrue(TEXT("Pottery is chosen"), Composer->ChooseTechnology(TEXT("Pottery")));
	TestEqual(TEXT("It is the choice"), Composer->GetChosenTechnology(), FName(TEXT("Pottery")));
	TestTrue(TEXT("Confirm is on"), Composer->GetConfirmOption().bEnabled);
	TestTrue(TEXT("Confirm sends it"), Composer->Confirm());
	TestEqual(TEXT("The Technology is learned"), Player->GetLearnedTechnologies(), TArray<FName>{ TEXT("Pottery") });
	TestFalse(TEXT("And the turn passes"), Test.Active() == Player);
	TestEqual(TEXT("The composer has nothing chosen"), Composer->GetChosenTechnology(), FName());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyPanelTest, "DynastyOfEras.Presentation.TechnologyChoice.PanelShowsChoices",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyPanelTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ADoEPlayerState* Player = StartTechnologyComposerGame(Test);
	ADoEPlayerController* Controller = Test.ControllerOf(Player);
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Controller);
	UDoETechnologyChoiceWidget* Panel = CreateWidget<UDoETechnologyChoiceWidget>(Controller, UDoETechnologyChoiceWidget::StaticClass());
	Panel->SetActionComposer(Composer);
	TestFalse(TEXT("The panel is hidden while no Technology waits"), Panel->IsChoiceShown());

	Test.BuildNextToCapital(LibraryOf(Test));
	TestTrue(TEXT("It shows once one waits"), Panel->IsChoiceShown());
	TestEqual(TEXT("With a button for each Technology shown"), Panel->GetShownTechnologies(), TArray<FName>({ TEXT("Pottery"), TEXT("Writing") }));
	TestTrue(TEXT("Pottery's is on"), Panel->IsTechnologyEnabled(TEXT("Pottery")));
	TestFalse(TEXT("Writing's is off"), Panel->IsTechnologyEnabled(TEXT("Writing")));
	TestEqual(TEXT("Saying why"), Panel->GetShownTechnologyReason(TEXT("Writing")).ToString(),
		UDoEActionComposer::GetRejectionText(EDoEActionRejection::TechnologyPrerequisiteNotLearned).ToString());
	TestFalse(TEXT("The timeout is announced"), Panel->GetShownTimeoutNotice().IsEmpty());
	TestFalse(TEXT("The title is shown"), Panel->GetShownTitle().IsEmpty());

	Panel->ClickTechnology(TEXT("Pottery"));
	TestEqual(TEXT("A click chooses it"), Composer->GetChosenTechnology(), FName(TEXT("Pottery")));
	Panel->ClickConfirm();
	TestEqual(TEXT("Confirm learns it"), Player->GetLearnedTechnologies(), TArray<FName>{ TEXT("Pottery") });
	TestFalse(TEXT("The panel hides again"), Panel->IsChoiceShown());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyHudTest, "DynastyOfEras.Presentation.Hud.ShowsTechnologiesAndScienceToNext",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyHudTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ADoEPlayerState* Player = StartTechnologyComposerGame(Test, 4);
	ADoEPlayerController* Controller = Test.ControllerOf(Player);
	FDoEGameTestWorld::MakeLocal(Controller);
	UDoEHudWidget* Hud = CreateWidget<UDoEHudWidget>(Controller, UDoEHudWidget::StaticClass());
	Hud->AddToViewport();
	TestEqual(TEXT("No Technology learned yet"), Hud->GetShownTechnologies(), TArray<FName>());
	TestEqual(TEXT("With no Science, the first threshold is 3 away"), Hud->GetShownScienceToNext(), 3);

	Test.BuildNextToCapital(LibraryOf(Test));
	FDoEGameTestWorld::ChooseTechnology(Player, TEXT("Pottery"));
	TestEqual(TEXT("The learned Technology is listed"), Hud->GetShownTechnologies(), TArray<FName>{ TEXT("Pottery") });
	TestTrue(TEXT("By name"), Hud->GetTechnologiesText().ToString().Contains(TEXT("도기")));
	TestEqual(TEXT("Science 4: the next threshold, 6, is 2 away"), Hud->GetShownScienceToNext(), 2);
	const FString ScienceLine = Hud->GetScienceText().ToString();
	TestTrue(TEXT("The Science line shows what is left to the next threshold"), ScienceLine.Contains(TEXT("2")));
	TestTrue(TEXT("And says it leads to a Technology (기술)"), ScienceLine.Contains(TEXT("기술")));
	TestFalse(TEXT("Not to points (점)"), ScienceLine.Contains(TEXT("점")));
	Hud->RemoveFromParent();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyPortraitTest, "DynastyOfEras.Presentation.PortraitBar.ShowsEachPlayersTechnologies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyPortraitTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ADoEPlayerState* Learner = StartTechnologyComposerGame(Test);
	ADoEPlayerState* Viewer = Test.Waiting();
	FDoEGameTestWorld::MakeLocal(Test.ControllerOf(Viewer));
	const UDoEPlayerPortraitBar* Bar = CreateWidget<UDoEPlayerPortraitBar>(Test.ControllerOf(Viewer), UDoEPlayerPortraitBar::StaticClass());
	TestFalse(TEXT("No Technology shows before one is learned"), Bar->GetPortraitToolTipText(Learner).ToString().Contains(TEXT("도기")));

	Test.BuildNextToCapital(LibraryOf(Test));
	if (!TestTrue(TEXT("Another Player learns Pottery"), FDoEGameTestWorld::ChooseTechnology(Learner, TEXT("Pottery")).IsActivated()))
	{
		return false;
	}
	// No frame passes: the portrait follows the learned Technologies as they change (and arrive on a client).
	const FString Shown = Bar->GetPortraitToolTipText(Learner).ToString();
	TestTrue(TEXT("Their portrait shows it by name"), Shown.Contains(TEXT("도기")));
	TestTrue(TEXT("Labelled as Technologies (기술)"), Shown.Contains(TEXT("기술")));
	TestFalse(TEXT("The viewer's own portrait does not"), Bar->GetPortraitToolTipText(Viewer).ToString().Contains(TEXT("도기")));
	return true;
}

#endif
