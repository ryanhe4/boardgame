#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "GAS/DoEAttributeSet.h"
#include "GAS/DoEGameplayTags.h"
#include "Game/DoEPlayerState.h"
#include "DoETestActionAbility.h"

namespace DoE::Test
{
	/** A game world without networking, begun play, holding one PlayerState that is granted the given Abilities (by default the test Abilities). */
	class FDoEActionTestWorld
	{
	public:
		FDoEActionTestWorld()
			: FDoEActionTestWorld({ UDoETestActionAbility::StaticClass(), UDoETestTargetDataAbility::StaticClass() })
		{
		}

		explicit FDoEActionTestWorld(const TArray<TSubclassOf<UDoEActionAbility>>& Abilities)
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
			PlayerState->ActionAbilities = Abilities;
			PlayerState->FinishSpawning(FTransform::Identity);
		}

		~FDoEActionTestWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		UAbilitySystemComponent& Asc() const { return *PlayerState->GetAbilitySystemComponent(); }

		float Attribute(const FGameplayAttribute& InAttribute) const { return Asc().GetNumericAttribute(InAttribute); }

		float Gold() const { return Attribute(UDoEAttributeSet::GetGoldAttribute()); }

		void SetAttribute(const FGameplayAttribute& InAttribute, float Value) const { Asc().SetNumericAttributeBase(InAttribute, Value); }

		bool HasTag(const FGameplayTag& Tag) const { return Asc().HasMatchingGameplayTag(Tag); }

		void StartTurn() const { PlayerState->SetTurnActive(true); }

		UWorld* World = nullptr;
		ADoEPlayerState* PlayerState = nullptr;
	};
}

#endif
