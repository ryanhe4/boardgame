#include "GAS/DoEActionAbility.h"

#include "GAS/DoEActionTargetData.h"
#include "GAS/DoEGameplayTags.h"

UDoEActionAbility::UDoEActionAbility()
{
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	NetSecurityPolicy = EGameplayAbilityNetSecurityPolicy::ServerOnlyExecution;
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	ActivationRequiredTags.AddTag(DoE::Tags::State_Turn_Active);
}

void UDoEActionAbility::PostInitProperties()
{
	// Runs after every subclass constructor, so a C++ subclass's ActionEventTag is already set.
	Super::PostInitProperties();
	ApplyActionEventTrigger();
}

void UDoEActionAbility::PostLoad()
{
	// A Blueprint subclass's ActionEventTag arrives with its serialized defaults, after PostInitProperties.
	Super::PostLoad();
	ApplyActionEventTrigger();
}

#if WITH_EDITOR
void UDoEActionAbility::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	ApplyActionEventTrigger();
}
#endif

void UDoEActionAbility::ApplyActionEventTrigger()
{
	// Idempotent: drop every action event trigger (stale or duplicated), then add the current one.
	AbilityTriggers.RemoveAll([](const FAbilityTriggerData& Trigger)
	{
		return Trigger.TriggerSource == EGameplayAbilityTriggerSource::GameplayEvent
			&& Trigger.TriggerTag.MatchesTag(DoE::Tags::Event_Action);
	});

	if (ActionEventTag.IsValid())
	{
		FAbilityTriggerData Trigger;
		Trigger.TriggerTag = ActionEventTag;
		Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
		AbilityTriggers.Add(Trigger);
	}
}

const FDoEActionTargetData* UDoEActionAbility::GetActionTargetData(const FGameplayEventData* TriggerEventData)
{
	return TriggerEventData ? FDoEActionTargetData::FromHandle(TriggerEventData->TargetData) : nullptr;
}
