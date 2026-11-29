#include "DoETestActionAbility.h"

#include "GAS/DoEAttributeSet.h"
#include "GAS/DoEGameplayTags.h"

UDoETestGoldEffect::UDoETestGoldEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FGameplayModifierInfo AddGold;
	AddGold.Attribute = UDoEAttributeSet::GetGoldAttribute();
	AddGold.ModifierOp = EGameplayModOp::Additive;
	AddGold.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(5.f));
	Modifiers.Add(AddGold);
}

UDoETestActionAbility::UDoETestActionAbility()
{
	ActionEventTag = DoE::Tags::Event_Action_Acquire;
}

void UDoETestActionAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	ApplyGameplayEffectToOwner(Handle, ActorInfo, ActivationInfo, GetDefault<UDoETestGoldEffect>(), 1.f);
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

namespace
{
	TOptional<FDoEActionTargetData> GReceivedTargetData;
	int32 GReceivedTargetDataCount = 0;
}

UDoETestTargetDataAbility::UDoETestTargetDataAbility()
{
	ActionEventTag = DoE::Tags::Event_Action_Build;
}

void UDoETestTargetDataAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	GReceivedTargetData.Reset();
	GReceivedTargetDataCount = TriggerEventData ? TriggerEventData->TargetData.Num() : 0;
	if (const FDoEActionTargetData* TargetData = GetActionTargetData(TriggerEventData))
	{
		GReceivedTargetData = *TargetData;
	}
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

const FDoEActionTargetData* UDoETestTargetDataAbility::GetReceived()
{
	return GReceivedTargetData.GetPtrOrNull();
}

int32 UDoETestTargetDataAbility::GetReceivedCount()
{
	return GReceivedTargetDataCount;
}

void UDoETestTargetDataAbility::ResetReceived()
{
	GReceivedTargetData.Reset();
	GReceivedTargetDataCount = 0;
}
