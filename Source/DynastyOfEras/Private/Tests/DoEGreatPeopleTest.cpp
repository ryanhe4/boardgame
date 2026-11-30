#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEActionTestWorld.h"
#include "DoETestActionHost.h"
#include "Game/DoEPlayerState.h"

using DoE::Test::FDoEActionTestWorld;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGrantGreatPersonTest, "DynastyOfEras.GAS.GreatPeople.Grant",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGrantGreatPersonTest::RunTest(const FString& Parameters)
{
	FDoEActionTestWorld World;
	UDoETestActionHost* Host = NewObject<UDoETestActionHost>();
	Host->AddToRoot();
	Host->AddTile(TEXT("Scientist"), EDoETileCategory::GreatPerson);
	Host->AddTile(TEXT("Farm"));
	ADoEPlayerState& Player = *World.PlayerState;
	Player.SetActionHost(Host);

	TestTrue(TEXT("A Great Person can be granted"), Player.GrantGreatPerson(TEXT("Scientist")));
	TestTrue(TEXT("The same Great Person can be granted again"), Player.GrantGreatPerson(TEXT("Scientist")));
	TestEqual(TEXT("Each grant adds a Great Person"), Player.GetGreatPeople().Num(), 2);
	TestTrue(TEXT("Great People are kept apart from the Holding Area"), Player.GetHoldingArea().GetSlot(1).IsNone());

	TestFalse(TEXT("A tile that is not a Great Person cannot be granted"), Player.GrantGreatPerson(TEXT("Farm")));
	TestFalse(TEXT("An unknown tile cannot be granted"), Player.GrantGreatPerson(TEXT("Nobody")));
	TestEqual(TEXT("Refused grants add nothing"), Player.GetGreatPeople().Num(), 2);

	Host->RemoveFromRoot();
	return true;
}

#endif
