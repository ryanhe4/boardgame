#include "GAS/DoEActionAbility.h"

#include "GAS/DoEActionTargetData.h"
#include "GAS/DoEGameplayTags.h"

UDoEActionAbility::UDoEActionAbility()
{
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	NetSecurityPolicy = EGameplayAbilityNetSecurityPolicy::ServerOnlyExecution;
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	ActivationRequiredTags.AddTag(DoETags::State_Turn_Active);
}

void UDoEActionAbility::SetActionEventTag(const FGameplayTag& EventTag)
{
	FAbilityTriggerData Trigger;
	Trigger.TriggerTag = EventTag;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(Trigger);
}

const FDoEActionTargetData* UDoEActionAbility::GetActionTargetData(const FGameplayEventData* TriggerEventData)
{
	return TriggerEventData ? FDoEActionTargetData::FromHandle(TriggerEventData->TargetData) : nullptr;
}
