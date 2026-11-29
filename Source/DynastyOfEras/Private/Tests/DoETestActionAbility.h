#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GAS/DoEActionAbility.h"
#include "GAS/DoEActionTargetData.h"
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

/**
 * Test-only action Ability on Event.Action.Build: records the action target data it was
 * triggered with, so tests can check what arrived inside the Ability.
 */
UCLASS(NotBlueprintable, HideDropdown)
class UDoETestTargetDataAbility : public UDoEActionAbility
{
	GENERATED_BODY()

public:
	UDoETestTargetDataAbility();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	/** The target data of the last activation, or null if it carried none (or nothing activated since ResetReceived). */
	static const FDoEActionTargetData* GetReceived();
	/** How many target data entries of any type the last activation's event carried. */
	static int32 GetReceivedCount();
	static void ResetReceived();
};
