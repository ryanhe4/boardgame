#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "OnlineSubsystemTypes.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	FUniqueNetIdRepl MakeNetId(const TCHAR* Id)
	{
		const TSharedRef<const FUniqueNetId> NetId = FUniqueNetIdString::Create(FString(Id), FName(TEXT("Test")));
		return FUniqueNetIdRepl(NetId);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEReconnectRestoresPlayerTest, "DynastyOfEras.Game.Reconnect.RestoresPlayerStateForSameId",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEReconnectRestoresPlayerTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Leaver = Test.Waiting();
	const float StartingPopulation = Test.Attribute(Leaver, UDoEAttributeSet::GetPopulationAttribute());
	Leaver->SetUniqueId(MakeNetId(TEXT("leaver")));
	Test.ControllerOf(Leaver)->Destroy();

	TestTrue(TEXT("A disconnected Player's PlayerState is kept during the game"), IsValid(Leaver));
	TestTrue(TEXT("It is marked inactive"), Leaver->IsInactive());
	TestTrue(TEXT("It stays in the play order"), Test.GameState->GetPlayOrder().Contains(Leaver));

	// The game goes on: the active Player acts, then the disconnected Player's turn times out.
	Test.GrowActive();
	TestTrue(TEXT("The disconnected Player's turn still comes"), Test.Active() == Leaver);
	Test.GameMode->HandleTurnTimeout();
	TestTrue(TEXT("Their turn passes by timeout"), Test.Active() != Leaver);

	ADoEPlayerController* Stranger = Test.AddController();
	Test.PlayerOf(Stranger)->SetUniqueId(MakeNetId(TEXT("stranger")));
	TestFalse(TEXT("A different id restores nothing"), Test.GameMode->RestoreDisconnectedPlayer(Stranger));

	ADoEPlayerController* Returning = Test.AddController();
	ADoEPlayerState* FreshState = Test.PlayerOf(Returning);
	FreshState->SetUniqueId(MakeNetId(TEXT("leaver")));
	TestTrue(TEXT("The same id restores the Player"), Test.GameMode->RestoreDisconnectedPlayer(Returning));
	TestTrue(TEXT("The returning controller gets the kept PlayerState"), Test.PlayerOf(Returning) == Leaver);
	TestFalse(TEXT("It is active again"), Leaver->IsInactive());
	TestTrue(TEXT("The returning controller owns it"), Leaver->GetOwner() == Returning);
	TestFalse(TEXT("The fresh PlayerState is discarded"), IsValid(FreshState));
	TestEqual(TEXT("The kept state is intact"), Test.Attribute(Leaver, UDoEAttributeSet::GetPopulationAttribute()), StartingPopulation + 2.f);

	Test.GrowActive();
	if (TestTrue(TEXT("The restored Player's turn comes"), Test.Active() == Leaver))
	{
		Returning->ServerRequestAction(DoE::Tags::Event_Action_Grow, Test.Die(2).MakeHandle());
		TestEqual(TEXT("The restored Player acts through the new controller"),
			Test.Attribute(Leaver, UDoEAttributeSet::GetPopulationAttribute()), StartingPopulation + 4.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEReconnectBeforeStartTest, "DynastyOfEras.Game.Reconnect.LeavingBeforeStartDropsPlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEReconnectBeforeStartTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ADoEPlayerController* Leaving = Test.Controllers[0];
	ADoEPlayerState* Leaver = Test.PlayerOf(Leaving);
	Leaving->Destroy();
	TestFalse(TEXT("Before the game starts a leaving Player's PlayerState is destroyed"), IsValid(Leaver));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEReconnectKeepsSeatTest, "DynastyOfEras.Game.Reconnect.KeepsSeatAndPlayerColor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEReconnectKeepsSeatTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* Leaver = Test.GameState->GetPlayOrder()[2];
	Leaver->SetUniqueId(MakeNetId(TEXT("leaver")));
	Test.ControllerOf(Leaver)->Destroy();
	Test.GrowActive();

	ADoEPlayerController* Returning = Test.AddController();
	Test.PlayerOf(Returning)->SetUniqueId(MakeNetId(TEXT("leaver")));
	if (!TestTrue(TEXT("The same id restores the Player"), Test.GameMode->RestoreDisconnectedPlayer(Returning)))
	{
		return false;
	}
	ADoEPlayerState* Restored = Test.PlayerOf(Returning);
	// The test palette: red, green, blue, yellow (FDoEGameTestWorld).
	TestEqual(TEXT("The returning Player keeps the Seat of their place in the starting play order"), Restored->GetSeat(), 2);
	TestEqual(TEXT("and its Player Color"), Restored->GetPlayerColor(), FLinearColor::Blue);
	return true;
}

#endif
