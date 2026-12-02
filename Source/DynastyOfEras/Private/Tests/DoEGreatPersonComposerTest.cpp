#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Data/DoEGameRulesDefinition.h"
#include "DoEGameTestWorld.h"
#include "Engine/LocalPlayer.h"
#include "GAS/DoEActionEffects.h"
#include "Presentation/DoEActionComposer.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	constexpr int32 GreatPersonComposerGold = 4;
	constexpr int32 GreatPersonComposerPopulation = 3;

	/** Makes Controller the controller of a local player, as on the machine of the human it belongs to, and returns its composer. */
	UDoEActionComposer* GreatPersonComposerOf(ADoEPlayerController* Controller)
	{
		ULocalPlayer* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
		Controller->Player = LocalPlayer;
		LocalPlayer->PlayerController = Controller;
		return Controller->GetActionComposer();
	}

	/** A game ready to start, with a Settlement type and rules data giving fixed Gold or Population for a spent Great Person. */
	void SetUpGreatPersonComposerGame(const FDoEGameTestWorld& Test)
	{
		Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
		Test.GameMode->GameRules->GreatPersonGold = GreatPersonComposerGold;
		Test.GameMode->GameRules->GreatPersonPopulation = GreatPersonComposerPopulation;
	}

	UDoETileDefinition* GreatPersonComposerTileOf(const FDoEGameTestWorld& Test, const TCHAR* Name)
	{
		for (const FDoEEraMarketEntry& Entry : Test.GameMode->Eras[0]->MarketTiles)
		{
			if (Entry.Tile->GetTileId() == Name)
			{
				return Entry.Tile;
			}
		}
		return nullptr;
	}

	/**
	 * The active Player Builds a Farm with Action Die 1 on BuildHex, the last empty hex of the City Ring of each
	 * Settlement given (the rest of each ring filled first), so the Build completes that many cities.
	 */
	bool GreatPersonComposerCompleteCities(const FDoEGameTestWorld& Test, const TArray<FHex>& Settlements, const TArray<FHex>& RingHexes,
		const FHex& BuildHex)
	{
		ADoEPlayerState* Player = Test.Active();
		const UDoETileDefinition* Farm = GreatPersonComposerTileOf(Test, TEXT("Farm"));
		for (const FHex& Settlement : Settlements)
		{
			FDoEGameTestWorld::Place(Player, GreatPersonComposerTileOf(Test, TEXT("Village")), Settlement);
		}
		for (const FHex& RingHex : RingHexes)
		{
			FDoEGameTestWorld::Place(Player, Farm, RingHex);
		}
		DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 1);
		Player->GetMutableHoldingArea().Add(Farm->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);

		FDoEActionTargetData Build = FDoEGameTestWorld::Die(1);
		Build.HoldingAreaSlot = 1;
		Build.SetTargetHex(BuildHex);
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle()).IsActivated();
	}

	/** Completes one city: a Settlement at a corner of the Territory, whose City Ring is three hexes. */
	bool GreatPersonComposerCompleteCity(const FDoEGameTestWorld& Test)
	{
		return GreatPersonComposerCompleteCities(Test, { FHex(3, 0) }, { FHex(2, 0), FHex(2, 1) }, FHex(3, -1));
	}

	/** Completes two cities with one Build: FHex(3, -1) is in the City Ring of both Settlements. */
	bool GreatPersonComposerCompleteTwoCities(const FDoEGameTestWorld& Test)
	{
		return GreatPersonComposerCompleteCities(Test, { FHex(3, 0), FHex(3, -2) },
			{ FHex(2, 0), FHex(2, 1), FHex(2, -2), FHex(3, -3), FHex(2, -1) }, FHex(3, -1));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonComposerFirstTest, "DynastyOfEras.Presentation.ActionComposer.GreatPerson.ComesBeforeEveryAction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonComposerFirstTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	SetUpGreatPersonComposerGame(Test);
	UDoETileDefinition* Scholar = Test.AddGreatPerson(TEXT("Scholar"));
	Scholar->DisplayName = FText::FromString(TEXT("학자"));
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = GreatPersonComposerOf(Test.ControllerOf(Player));
	TestEqual(TEXT("Before a City Completion the Player acts with an Action Die"), Composer->GetTask(), EDoEComposerTask::ActionDie);
	TestEqual(TEXT("No Great Person waits"), Composer->GetGreatPersonToChoose(), FName());

	if (!TestTrue(TEXT("The Build completes a city"), GreatPersonComposerCompleteCity(Test)))
	{
		return false;
	}
	TestEqual(TEXT("The Great Person choice comes first"), Composer->GetTask(), EDoEComposerTask::GreatPerson);
	TestEqual(TEXT("It is for the Great Person earned"), Composer->GetGreatPersonToChoose(), FName(TEXT("Scholar")));
	TestEqual(TEXT("Its name is shown"), Composer->GetGreatPersonName().ToString(), FString(TEXT("학자")));
	TestEqual(TEXT("One Great Person waits"), Composer->GetGreatPeopleLeftToChoose(), 1);

	const FDoEComposerOption Die = Composer->GetDieOption(2);
	TestFalse(TEXT("The unused Action Die is off"), Die.bEnabled);
	TestEqual(TEXT("Because a Great Person waits"), Die.Rejection, EDoEActionRejection::GreatPersonChoicePending);
	TestFalse(TEXT("Choosing it is refused"), Composer->ChooseDie(2));
	const FDoEComposerOption Grow = Composer->GetActionOption(EDoEComposedAction::Grow);
	TestFalse(TEXT("Grow is off"), Grow.bEnabled);
	TestEqual(TEXT("Because a Great Person waits"), Grow.Rejection, EDoEActionRejection::GreatPersonChoicePending);
	TestEqual(TEXT("Confirm waits for a choice"), Composer->GetConfirmOption().Block, EDoEComposerBlock::NoChoiceMade);

	TestEqual(TEXT("The other Player's composer takes no input"),
		GreatPersonComposerOf(Test.ControllerOf(Test.Waiting()))->GetTask(), EDoEComposerTask::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonComposerOptionsTest, "DynastyOfEras.Presentation.ActionComposer.GreatPerson.OffersWhatTheServerAllows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonComposerOptionsTest::RunTest(const FString& Parameters)
{
	const EDoEGreatPersonChoice AllChoices[] = { EDoEGreatPersonChoice::Gold, EDoEGreatPersonChoice::Population,
		EDoEGreatPersonChoice::Pantheon, EDoEGreatPersonChoice::UseNow };
	struct FCase
	{
		const TCHAR* Name;
		EDoEGreatPersonPassiveKind Passive;
		bool bOneShot;
		bool bFullPantheon;
		EDoEActionRejection Expected[4];
	};
	const FCase Cases[] = {
		{ TEXT("Neither a Passive nor a one-time effect"), EDoEGreatPersonPassiveKind::None, false, false,
			{ EDoEActionRejection::None, EDoEActionRejection::None, EDoEActionRejection::GreatPersonChoiceNotAllowed,
				EDoEActionRejection::GreatPersonChoiceNotAllowed } },
		{ TEXT("A Passive"), EDoEGreatPersonPassiveKind::ExtraHoldingAreaSlot, false, false,
			{ EDoEActionRejection::None, EDoEActionRejection::None, EDoEActionRejection::None,
				EDoEActionRejection::GreatPersonChoiceNotAllowed } },
		{ TEXT("A Passive with a full Pantheon"), EDoEGreatPersonPassiveKind::ExtraHoldingAreaSlot, false, true,
			{ EDoEActionRejection::None, EDoEActionRejection::None, EDoEActionRejection::PantheonFull,
				EDoEActionRejection::GreatPersonChoiceNotAllowed } },
		{ TEXT("A one-time effect"), EDoEGreatPersonPassiveKind::None, true, false,
			{ EDoEActionRejection::None, EDoEActionRejection::None, EDoEActionRejection::GreatPersonChoiceNotAllowed,
				EDoEActionRejection::None } },
	};
	for (const FCase& Case : Cases)
	{
		FDoEGameTestWorld Test(2);
		SetUpGreatPersonComposerGame(Test);
		if (Case.bOneShot)
		{
			Test.AddOneShotGreatPerson(TEXT("Admiral"));
		}
		else
		{
			Test.AddGreatPerson(TEXT("Scholar"), Case.Passive);
		}
		Test.StartGame();
		ADoEPlayerState* Player = Test.Active();
		UDoEActionComposer* Composer = GreatPersonComposerOf(Test.ControllerOf(Player));
		TestEqual(FString::Printf(TEXT("%s: no choice is on before a Great Person is earned"), Case.Name),
			Composer->GetGreatPersonOption(EDoEGreatPersonChoice::Gold).Block, EDoEComposerBlock::NoInput);
		if (Case.bFullPantheon)
		{
			Player->KeepInPantheon(TEXT("Polymath"));
			Player->KeepInPantheon(TEXT("MasterBuilder"));
		}
		if (!TestTrue(FString::Printf(TEXT("%s: the Build completes a city"), Case.Name), GreatPersonComposerCompleteCity(Test)))
		{
			continue;
		}
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(AllChoices); ++Index)
		{
			const EDoEGreatPersonChoice Choice = AllChoices[Index];
			const FString ChoiceName = StaticEnum<EDoEGreatPersonChoice>()->GetNameStringByValue(static_cast<int64>(Choice));
			const FDoEComposerOption Option = Composer->GetGreatPersonOption(Choice);
			const bool bExpectedOn = Case.Expected[Index] == EDoEActionRejection::None;
			TestEqual(FString::Printf(TEXT("%s: %s is %s"), Case.Name, *ChoiceName, bExpectedOn ? TEXT("on") : TEXT("off")),
				Option.bEnabled, bExpectedOn);
			TestEqual(FString::Printf(TEXT("%s: the reason %s is off"), Case.Name, *ChoiceName), Option.Rejection, Case.Expected[Index]);
			TestEqual(FString::Printf(TEXT("%s: choosing %s"), Case.Name, *ChoiceName), Composer->ChooseGreatPerson(Choice), bExpectedOn);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonComposerConfirmTest, "DynastyOfEras.Presentation.ActionComposer.GreatPerson.ConfirmsOneAtATime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonComposerConfirmTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	SetUpGreatPersonComposerGame(Test);
	Test.AddGreatPerson(TEXT("Scholar"));
	Test.AddGreatPerson(TEXT("Sage"));
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = GreatPersonComposerOf(Test.ControllerOf(Player));
	if (!TestTrue(TEXT("One Build completes two cities"), GreatPersonComposerCompleteTwoCities(Test)))
	{
		return false;
	}
	const TArray<FName> Earned = Test.GameState->GetProgress().GreatPersonChoices;
	if (!TestEqual(TEXT("Two Great People wait"), Composer->GetGreatPeopleLeftToChoose(), 2))
	{
		return false;
	}
	TestEqual(TEXT("The first one earned is shown first"), Composer->GetGreatPersonToChoose(), Earned[0]);

	const DoE::Rules::FPlayerStock Before = DoE::GAS::GetStock(*Player->GetAbilitySystemComponent());
	TestTrue(TEXT("Gold is chosen"), Composer->ChooseGreatPerson(EDoEGreatPersonChoice::Gold));
	TestEqual(TEXT("It is the chosen one"), Composer->GetChosenGreatPersonChoice(), EDoEGreatPersonChoice::Gold);
	TestTrue(TEXT("Confirm is on"), Composer->GetConfirmOption().bEnabled);
	TestTrue(TEXT("The request is sent"), Composer->Confirm());
	const DoE::Rules::FPlayerStock AfterGold = DoE::GAS::GetStock(*Player->GetAbilitySystemComponent());
	TestEqual(TEXT("The server gives the Gold"), AfterGold.Resources.Gold, Before.Resources.Gold + GreatPersonComposerGold);
	TestEqual(TEXT("The choice is cleared"), Composer->GetChosenGreatPersonChoice(), EDoEGreatPersonChoice::None);
	TestFalse(TEXT("No request is in flight"), Composer->IsAwaitingResult());
	TestEqual(TEXT("The next Great Person's choice follows"), Composer->GetTask(), EDoEComposerTask::GreatPerson);
	TestEqual(TEXT("It is the second one earned"), Composer->GetGreatPersonToChoose(), Earned[1]);
	TestEqual(TEXT("One Great Person waits"), Composer->GetGreatPeopleLeftToChoose(), 1);
	TestEqual(TEXT("Confirm waits for a new choice"), Composer->GetConfirmOption().Block, EDoEComposerBlock::NoChoiceMade);

	TestTrue(TEXT("Population is chosen"), Composer->ChooseGreatPerson(EDoEGreatPersonChoice::Population));
	TestTrue(TEXT("The request is sent"), Composer->Confirm());
	TestEqual(TEXT("The server gives the Population"), DoE::GAS::GetStock(*Player->GetAbilitySystemComponent()).Population,
		AfterGold.Population + GreatPersonComposerPopulation);
	TestFalse(TEXT("With every choice made, the turn passes"), Test.Active() == Player);
	TestEqual(TEXT("So there is nothing to do"), Composer->GetTask(), EDoEComposerTask::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonComposerRejectedTest, "DynastyOfEras.Presentation.ActionComposer.GreatPerson.KeepsTheChoiceWhenRejected",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonComposerRejectedTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	SetUpGreatPersonComposerGame(Test);
	Test.AddGreatPerson(TEXT("Scholar"), EDoEGreatPersonPassiveKind::ExtraHoldingAreaSlot);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = GreatPersonComposerOf(Test.ControllerOf(Player));
	GreatPersonComposerCompleteCity(Test);
	ADoEPlayerController* Controller = Test.ControllerOf(Player);
	// Holds the request on its way to the server, as the network would.
	TArray<TPair<FGameplayTag, FGameplayAbilityTargetDataHandle>> InFlight;
	Composer->SetRequestSender([&InFlight](FGameplayTag EventTag, const FGameplayAbilityTargetDataHandle& TargetData)
	{
		InFlight.Emplace(EventTag, TargetData);
	});
	TestTrue(TEXT("Pantheon is chosen while there is room"), Composer->ChooseGreatPerson(EDoEGreatPersonChoice::Pantheon));
	TestTrue(TEXT("The request is sent"), Composer->Confirm());
	if (!TestEqual(TEXT("One request is on its way"), InFlight.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("It asks to choose for the Great Person"), InFlight[0].Key == DoE::Tags::Event_Action_ChooseGreatPerson);
	TestFalse(TEXT("No other choice is taken meanwhile"), Composer->ChooseGreatPerson(EDoEGreatPersonChoice::Gold));
	// The Pantheon fills before the request arrives: a refusal the composer could not foresee.
	Player->KeepInPantheon(TEXT("Polymath"));
	Player->KeepInPantheon(TEXT("MasterBuilder"));
	Controller->ServerRequestAction(InFlight[0].Key, InFlight[0].Value);
	Composer->SetRequestSender(nullptr);

	TestEqual(TEXT("The server's reason is kept"), Composer->GetLastRejection(), EDoEActionRejection::PantheonFull);
	TestEqual(TEXT("The choice stays"), Composer->GetChosenGreatPersonChoice(), EDoEGreatPersonChoice::Pantheon);
	TestEqual(TEXT("The Great Person still waits"), Composer->GetGreatPersonToChoose(), FName(TEXT("Scholar")));
	TestEqual(TEXT("Confirm is off now the Pantheon is full"), Composer->GetConfirmOption().Rejection, EDoEActionRejection::PantheonFull);

	Composer->Back();
	TestEqual(TEXT("Back drops the choice"), Composer->GetChosenGreatPersonChoice(), EDoEGreatPersonChoice::None);
	TestTrue(TEXT("Gold is chosen instead"), Composer->ChooseGreatPerson(EDoEGreatPersonChoice::Gold));
	TestTrue(TEXT("The request is sent"), Composer->Confirm());
	TestFalse(TEXT("This time it goes through and the turn passes"), Test.Active() == Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEGreatPersonComposerTimeoutTest, "DynastyOfEras.Presentation.ActionComposer.GreatPerson.ClearsTheChoiceOnTimeout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEGreatPersonComposerTimeoutTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	SetUpGreatPersonComposerGame(Test);
	Test.AddGreatPerson(TEXT("Scholar"));
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = GreatPersonComposerOf(Test.ControllerOf(Player));
	GreatPersonComposerCompleteCity(Test);
	Composer->ChooseGreatPerson(EDoEGreatPersonChoice::Population);

	Test.TimeOutActive();
	TestEqual(TEXT("The choice is cleared"), Composer->GetChosenGreatPersonChoice(), EDoEGreatPersonChoice::None);
	TestEqual(TEXT("No Great Person waits"), Composer->GetGreatPersonToChoose(), FName());
	return true;
}

#endif
