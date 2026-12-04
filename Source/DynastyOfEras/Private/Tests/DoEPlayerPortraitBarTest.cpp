#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Engine/LocalPlayer.h"
#include "Presentation/DoEPlayerPortraitBar.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** Makes Controller the controller of a local player and puts up the portrait bar for it. */
	UDoEPlayerPortraitBar* MakePortraitBarFor(ADoEPlayerController* Controller)
	{
		ULocalPlayer* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
		Controller->Player = LocalPlayer;
		LocalPlayer->PlayerController = Controller;
		return CreateWidget<UDoEPlayerPortraitBar>(Controller, UDoEPlayerPortraitBar::StaticClass());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPortraitBarMarksTurnPlayerTest, "DynastyOfEras.Presentation.PortraitBar.MarksThePlayerWhoseTurnItIs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPortraitBarMarksTurnPlayerTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* First = Test.Active();
	ADoEPlayerState* Second = Test.Waiting();
	First->SetPlayerName(TEXT("Ada"));
	Second->SetPlayerName(TEXT("Bo"));
	// The waiting Player's bar, put up mid-game, as for a returning player.
	const UDoEPlayerPortraitBar* Bar = MakePortraitBarFor(Test.ControllerOf(Second));
	TestEqual(TEXT("Both Players have a portrait"), Bar->GetPortraitPlayers().Num(), 2);
	TestEqual(TEXT("The first Player's portrait is marked as taking the turn"), Bar->GetTurnPortraitPlayer(), First);
	const FString FirstLabel = Bar->GetPortraitText(First).ToString();
	const FString SecondLabel = Bar->GetPortraitText(Second).ToString();
	TestTrue(TEXT("The marked portrait reads differently, keeping the name"),
		!FirstLabel.StartsWith(First->GetPlayerName()) && FirstLabel.Contains(First->GetPlayerName()));
	TestTrue(TEXT("Another portrait starts with just the name"), SecondLabel.StartsWith(Second->GetPlayerName()));

	Test.GrowActive();
	TestEqual(TEXT("The mark follows the turn to the next Player"), Bar->GetTurnPortraitPlayer(), Second);
	TestTrue(TEXT("The last Player's portrait starts with just the name again"),
		Bar->GetPortraitText(First).ToString().StartsWith(First->GetPlayerName()));

	Test.GrowActive();
	Test.GrowActive();
	Test.GrowActive();
	TestNull(TEXT("While the next Round's Roll Gathering plays, nobody is marked"), Bar->GetTurnPortraitPlayer());
	Test.FinishRollGathering();
	TestEqual(TEXT("The next Round's first turn is marked"), Bar->GetTurnPortraitPlayer(), Test.Active());
	return true;
}

#endif
