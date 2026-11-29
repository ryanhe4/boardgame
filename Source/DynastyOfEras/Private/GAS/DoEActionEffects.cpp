#include "GAS/DoEActionEffects.h"

#include "AbilitySystemComponent.h"
#include "GAS/DoEAttributeSet.h"
#include "GAS/DoEGameplayTags.h"

namespace
{
	FGameplayModifierInfo MakeSetByCallerModifier(const FGameplayAttribute& Attribute, EGameplayModOp::Type Op, const FGameplayTag& DataTag)
	{
		FSetByCallerFloat SetByCaller;
		SetByCaller.DataTag = DataTag;

		FGameplayModifierInfo Modifier;
		Modifier.Attribute = Attribute;
		Modifier.ModifierOp = Op;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);
		return Modifier;
	}

	void MakeSetActionDie(UGameplayEffect& Effect, const FGameplayAttribute& Die)
	{
		Effect.DurationPolicy = EGameplayEffectDurationType::Instant;
		// Override, not Additive: the wrap-around is computed by the rules (see UDoEAttributeSet).
		Effect.Modifiers.Add(MakeSetByCallerModifier(Die, EGameplayModOp::Override, DoE::Tags::SetByCaller_ActionDie));
	}
}

UDoEStockChangeEffect::UDoEStockChangeEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	Modifiers.Add(MakeSetByCallerModifier(UDoEAttributeSet::GetGoldAttribute(), EGameplayModOp::Additive, DoE::Tags::SetByCaller_Gold));
	Modifiers.Add(MakeSetByCallerModifier(UDoEAttributeSet::GetFoodAttribute(), EGameplayModOp::Additive, DoE::Tags::SetByCaller_Food));
	Modifiers.Add(MakeSetByCallerModifier(UDoEAttributeSet::GetMaterialsAttribute(), EGameplayModOp::Additive, DoE::Tags::SetByCaller_Materials));
	Modifiers.Add(MakeSetByCallerModifier(UDoEAttributeSet::GetLuxuriesAttribute(), EGameplayModOp::Additive, DoE::Tags::SetByCaller_Luxuries));
	Modifiers.Add(MakeSetByCallerModifier(UDoEAttributeSet::GetPopulationAttribute(), EGameplayModOp::Additive, DoE::Tags::SetByCaller_Population));
	Modifiers.Add(MakeSetByCallerModifier(UDoEAttributeSet::GetVictoryPointsAttribute(), EGameplayModOp::Additive, DoE::Tags::SetByCaller_VictoryPoints));
}

UDoESetActionDie1Effect::UDoESetActionDie1Effect()
{
	MakeSetActionDie(*this, UDoEAttributeSet::GetActionDie1Attribute());
}

UDoESetActionDie2Effect::UDoESetActionDie2Effect()
{
	MakeSetActionDie(*this, UDoEAttributeSet::GetActionDie2Attribute());
}

namespace DoE::GAS
{
	using DoE::Rules::FPlayerStock;

	FPlayerStock GetStock(const UAbilitySystemComponent& Asc)
	{
		auto Read = [&Asc](const FGameplayAttribute& Attribute)
		{
			return FMath::RoundToInt32(Asc.GetNumericAttribute(Attribute));
		};

		FPlayerStock Stock;
		Stock.Resources.Gold = Read(UDoEAttributeSet::GetGoldAttribute());
		Stock.Resources.Food = Read(UDoEAttributeSet::GetFoodAttribute());
		Stock.Resources.Materials = Read(UDoEAttributeSet::GetMaterialsAttribute());
		Stock.Resources.Luxuries = Read(UDoEAttributeSet::GetLuxuriesAttribute());
		Stock.Population = Read(UDoEAttributeSet::GetPopulationAttribute());
		Stock.VictoryPoints = Read(UDoEAttributeSet::GetVictoryPointsAttribute());
		return Stock;
	}

	void ApplyStockChange(UAbilitySystemComponent& Asc, const FPlayerStock& Change, int32 Sign)
	{
		if (Change == FPlayerStock())
		{
			return;
		}
		const FGameplayEffectSpecHandle Spec = Asc.MakeOutgoingSpec(UDoEStockChangeEffect::StaticClass(), 1.f, Asc.MakeEffectContext());
		// Every SetByCaller magnitude must be set, or the effect warns and treats it as 0.
		Spec.Data->SetSetByCallerMagnitude(DoE::Tags::SetByCaller_Gold, Sign * Change.Resources.Gold);
		Spec.Data->SetSetByCallerMagnitude(DoE::Tags::SetByCaller_Food, Sign * Change.Resources.Food);
		Spec.Data->SetSetByCallerMagnitude(DoE::Tags::SetByCaller_Materials, Sign * Change.Resources.Materials);
		Spec.Data->SetSetByCallerMagnitude(DoE::Tags::SetByCaller_Luxuries, Sign * Change.Resources.Luxuries);
		Spec.Data->SetSetByCallerMagnitude(DoE::Tags::SetByCaller_Population, Sign * Change.Population);
		Spec.Data->SetSetByCallerMagnitude(DoE::Tags::SetByCaller_VictoryPoints, Sign * Change.VictoryPoints);
		Asc.ApplyGameplayEffectSpecToSelf(*Spec.Data);
	}

	bool SetActionDie(UAbilitySystemComponent& Asc, int32 DieIndex, int32 Value)
	{
		if (Value < DoE::Rules::ActionDieMin || Value > DoE::Rules::ActionDieMax)
		{
			return false;
		}
		TSubclassOf<UGameplayEffect> Effect;
		switch (DieIndex)
		{
		case 1:
			Effect = UDoESetActionDie1Effect::StaticClass();
			break;
		case 2:
			Effect = UDoESetActionDie2Effect::StaticClass();
			break;
		default:
			return false;
		}
		const FGameplayEffectSpecHandle Spec = Asc.MakeOutgoingSpec(Effect, 1.f, Asc.MakeEffectContext());
		Spec.Data->SetSetByCallerMagnitude(DoE::Tags::SetByCaller_ActionDie, Value);
		Asc.ApplyGameplayEffectSpecToSelf(*Spec.Data);
		return true;
	}
}
