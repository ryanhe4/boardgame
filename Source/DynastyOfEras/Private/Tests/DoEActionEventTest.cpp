#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "GAS/DoEAttributeSet.h"
#include "GAS/DoEGameplayTags.h"
#include "Game/DoEPlayerState.h"
#include "DoETestActionAbility.h"

namespace
{
	/** A game world without networking, begun play, holding one PlayerState that is granted the test Ability. */
	class FDoEActionTestWorld
	{
	public:
		FDoEActionTestWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false);
			FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext.SetCurrentWorld(World);

			const FURL URL;
			World->InitializeActorsForPlay(URL);
			World->BeginPlay();
			// No GameMode in this world, so start actor play directly; actors spawned afterwards get BeginPlay.
			World->GetWorldSettings()->NotifyBeginPlay();

			PlayerState = World->SpawnActorDeferred<ADoEPlayerState>(ADoEPlayerState::StaticClass(), FTransform::Identity);
			PlayerState->ActionAbilities.Add(UDoETestActionAbility::StaticClass());
			PlayerState->FinishSpawning(FTransform::Identity);
		}

		~FDoEActionTestWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		UAbilitySystemComponent& Asc() const { return *PlayerState->GetAbilitySystemComponent(); }

		float Gold() const { return Asc().GetNumericAttribute(UDoEAttributeSet::GetGoldAttribute()); }

		void StartTurn() const { Asc().AddLooseGameplayTag(DoETags::State_Turn_Active); }

		UWorld* World = nullptr;
		ADoEPlayerState* PlayerState = nullptr;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionEventOnTurnTest, "DynastyOfEras.GAS.ActionEvent.RunsAbilityOnTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionEventOnTurnTest::RunTest(const FString& Parameters)
{
	FDoEActionTestWorld Test;
	Test.StartTurn();
	const float GoldBefore = Test.Gold();

	const FDoEActionResult Result = Test.PlayerState->ServerHandleAction(DoETags::Event_Action_Acquire);

	TestTrue(TEXT("The action event activates the test Ability"), Result.bActivated);
	TestEqual(TEXT("A successful action has no rejection reason"), Result.Rejection, EDoEActionRejection::None);
	TestEqual(TEXT("The test Ability's GameplayEffect adds 5 Gold"), Test.Gold(), GoldBefore + 5.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionEventOffTurnTest, "DynastyOfEras.GAS.ActionEvent.RejectedOffTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionEventOffTurnTest::RunTest(const FString& Parameters)
{
	FDoEActionTestWorld Test;
	const float GoldBefore = Test.Gold();

	const FDoEActionResult Result = Test.PlayerState->ServerHandleAction(DoETags::Event_Action_Acquire);

	TestFalse(TEXT("Without State.Turn.Active no Ability activates"), Result.bActivated);
	TestEqual(TEXT("The rejection names the inactive turn"), Result.Rejection, EDoEActionRejection::TurnNotActive);
	TestEqual(TEXT("Gold is unchanged"), Test.Gold(), GoldBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionEventNonActionTagTest, "DynastyOfEras.GAS.ActionEvent.RejectsNonActionTag",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionEventNonActionTagTest::RunTest(const FString& Parameters)
{
	FDoEActionTestWorld Test;
	Test.StartTurn();
	const float GoldBefore = Test.Gold();

	const FDoEActionResult NotAnEvent = Test.PlayerState->ServerHandleAction(DoETags::State_Turn_Active);
	TestFalse(TEXT("A non-action tag activates nothing"), NotAnEvent.bActivated);
	TestEqual(TEXT("A non-action tag is rejected as such"), NotAnEvent.Rejection, EDoEActionRejection::NotActionEvent);

	const FDoEActionResult ParentOnly = Test.PlayerState->ServerHandleAction(DoETags::Event_Action);
	TestFalse(TEXT("The bare Event.Action parent activates nothing"), ParentOnly.bActivated);
	TestEqual(TEXT("The bare Event.Action parent is not an action"), ParentOnly.Rejection, EDoEActionRejection::NotActionEvent);

	const FDoEActionResult NoTag = Test.PlayerState->ServerHandleAction(FGameplayTag());
	TestEqual(TEXT("An empty tag is not an action"), NoTag.Rejection, EDoEActionRejection::NotActionEvent);

	TestEqual(TEXT("Gold is unchanged"), Test.Gold(), GoldBefore);
	return true;
}

#endif
