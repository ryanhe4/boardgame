#include "GAS/DoEAttributeSet.h"

#include "Net/UnrealNetwork.h"

void UDoEAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UDoEAttributeSet, Gold, COND_None, REPNOTIFY_Always);
}

void UDoEAttributeSet::OnRep_Gold(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UDoEAttributeSet, Gold, OldValue);
}
