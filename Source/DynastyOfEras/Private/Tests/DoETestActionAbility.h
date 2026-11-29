#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GAS/DoEActionAbility.h"
#include "DoETestActionAbility.generated.h"

/** Test-only instant GameplayEffect: adds 5 Gold. */
UCLASS(NotBlueprintable, HideDropdown)
class UDoETestGoldEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UDoETestGoldEffect();
};

/** Test-only action Ability on Event.Action.Acquire: applies UDoETestGoldEffect to its owner, proving the path end to end. */
UCLASS(NotBlueprintable, HideDropdown)
class UDoETestActionAbility : public UDoEActionAbility
{
	GENERATED_BODY()

public:
	UDoETestActionAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
};
