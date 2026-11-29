#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "GAS/DoEAttributeSet.h"
#include "GAS/DoEGameplayTags.h"
#include "Game/DoEPlayerState.h"
#include "DoETestActionAbility.h"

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

	FDoEActionTestWorld(const FDoEActionTestWorld&) = delete;
	FDoEActionTestWorld& operator=(const FDoEActionTestWorld&) = delete;

	UAbilitySystemComponent& Asc() const { return *PlayerState->GetAbilitySystemComponent(); }

	float Attribute(const FGameplayAttribute& InAttribute) const { return Asc().GetNumericAttribute(InAttribute); }

	float Gold() const { return Attribute(UDoEAttributeSet::GetGoldAttribute()); }

	void StartTurn() const { Asc().AddLooseGameplayTag(DoETags::State_Turn_Active); }

	UWorld* World = nullptr;
	ADoEPlayerState* PlayerState = nullptr;
};

#endif
