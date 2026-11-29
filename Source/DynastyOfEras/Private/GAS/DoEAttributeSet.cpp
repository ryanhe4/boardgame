#include "GAS/DoEAttributeSet.h"

#include "GAS/DoEGameplayTags.h"
#include "Net/UnrealNetwork.h"
#include "Rules/DoEActionDie.h"

UDoEAttributeSet::UDoEAttributeSet()
{
	// A die is never off its faces, not even before the first roll.
	InitActionDie1(DoE::Rules::ActionDieMin);
	InitActionDie2(DoE::Rules::ActionDieMin);
}

TOptional<FDoEActionDie> UDoEAttributeSet::FindActionDie(int32 DieIndex)
{
	switch (DieIndex)
	{
	case 1:
		return FDoEActionDie{ GetActionDie1Attribute(), DoE::Tags::State_ActionDie_1_Used };
	case 2:
		return FDoEActionDie{ GetActionDie2Attribute(), DoE::Tags::State_ActionDie_2_Used };
	default:
		return {};
	}
}

void UDoEAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UDoEAttributeSet, Gold, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDoEAttributeSet, Food, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDoEAttributeSet, Materials, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDoEAttributeSet, Luxuries, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDoEAttributeSet, Population, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDoEAttributeSet, VictoryPoints, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDoEAttributeSet, ActionDie1, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDoEAttributeSet, ActionDie2, COND_None, REPNOTIFY_Always);
}

void UDoEAttributeSet::OnRep_Gold(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UDoEAttributeSet, Gold, OldValue);
}

void UDoEAttributeSet::OnRep_Food(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UDoEAttributeSet, Food, OldValue);
}

void UDoEAttributeSet::OnRep_Materials(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UDoEAttributeSet, Materials, OldValue);
}

void UDoEAttributeSet::OnRep_Luxuries(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UDoEAttributeSet, Luxuries, OldValue);
}

void UDoEAttributeSet::OnRep_Population(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UDoEAttributeSet, Population, OldValue);
}

void UDoEAttributeSet::OnRep_VictoryPoints(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UDoEAttributeSet, VictoryPoints, OldValue);
}

void UDoEAttributeSet::OnRep_ActionDie1(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UDoEAttributeSet, ActionDie1, OldValue);
}

void UDoEAttributeSet::OnRep_ActionDie2(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UDoEAttributeSet, ActionDie2, OldValue);
}

void UDoEAttributeSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UDoEAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UDoEAttributeSet::ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const
{
	if (Attribute == GetGoldAttribute() || Attribute == GetFoodAttribute() || Attribute == GetMaterialsAttribute()
		|| Attribute == GetLuxuriesAttribute() || Attribute == GetPopulationAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.f);
	}
	else if (Attribute == GetActionDie1Attribute() || Attribute == GetActionDie2Attribute())
	{
		NewValue = FMath::Clamp(NewValue, static_cast<float>(DoE::Rules::ActionDieMin), static_cast<float>(DoE::Rules::ActionDieMax));
	}
}
