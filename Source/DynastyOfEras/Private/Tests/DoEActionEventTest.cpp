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

#endif
