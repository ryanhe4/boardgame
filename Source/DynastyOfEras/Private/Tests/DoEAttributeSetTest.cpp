#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEActionTestWorld.h"
#include "GameplayEffect.h"
#include "GAS/DoEAttributeSet.h"
#include "UObject/Package.h"

using DoE::Test::FDoEActionTestWorld;

namespace
{
	/** Applies a one-modifier instant GameplayEffect to the test Player's own ASC. */
	void ApplyInstant(const FDoEActionTestWorld& Test, const FGameplayAttribute& Attribute, EGameplayModOp::Type Op, float Magnitude)
	{
		UGameplayEffect* Effect = NewObject<UGameplayEffect>(GetTransientPackage());
		Effect->DurationPolicy = EGameplayEffectDurationType::Instant;

		FGameplayModifierInfo Modifier;
		Modifier.Attribute = Attribute;
		Modifier.ModifierOp = Op;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(Magnitude));
		Effect->Modifiers.Add(Modifier);

		Test.Asc().ApplyGameplayEffectToSelf(Effect, 1.f, Test.Asc().MakeEffectContext());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEAttributeSetEffectChangesTest, "DynastyOfEras.GAS.AttributeSet.EffectChangesEachAttribute",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEAttributeSetEffectChangesTest::RunTest(const FString& Parameters)
{
	FDoEActionTestWorld Test;

	struct FCase
	{
		FGameplayAttribute Attribute;
		float Expected;
	};
	// Resources, Population and Victory Points start at 0; the Action Dice start on face 1.
	const FCase Cases[] = {
		{ UDoEAttributeSet::GetGoldAttribute(), 2.f },
		{ UDoEAttributeSet::GetFoodAttribute(), 2.f },
		{ UDoEAttributeSet::GetMaterialsAttribute(), 2.f },
		{ UDoEAttributeSet::GetLuxuriesAttribute(), 2.f },
		{ UDoEAttributeSet::GetPopulationAttribute(), 2.f },
		{ UDoEAttributeSet::GetVictoryPointsAttribute(), 2.f },
		{ UDoEAttributeSet::GetActionDie1Attribute(), 3.f },
		{ UDoEAttributeSet::GetActionDie2Attribute(), 3.f },
	};

	for (const FCase& Case : Cases)
	{
		ApplyInstant(Test, Case.Attribute, EGameplayModOp::Additive, 2.f);
		TestEqual(FString::Printf(TEXT("A GameplayEffect adding 2 changes %s"), *Case.Attribute.GetName()),
			Test.Attribute(Case.Attribute), Case.Expected);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEAttributeSetResourceFloorTest, "DynastyOfEras.GAS.AttributeSet.ResourcesStopAtZero",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEAttributeSetResourceFloorTest::RunTest(const FString& Parameters)
{
	FDoEActionTestWorld Test;

	const FGameplayAttribute Floored[] = {
		UDoEAttributeSet::GetGoldAttribute(),
		UDoEAttributeSet::GetFoodAttribute(),
		UDoEAttributeSet::GetMaterialsAttribute(),
		UDoEAttributeSet::GetLuxuriesAttribute(),
		UDoEAttributeSet::GetPopulationAttribute(),
	};

	for (const FGameplayAttribute& Attribute : Floored)
	{
		ApplyInstant(Test, Attribute, EGameplayModOp::Additive, 3.f);
		ApplyInstant(Test, Attribute, EGameplayModOp::Additive, -10.f);
		TestEqual(FString::Printf(TEXT("%s taken below zero stops at 0"), *Attribute.GetName()), Test.Attribute(Attribute), 0.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEAttributeSetActionDieRangeTest, "DynastyOfEras.GAS.AttributeSet.ActionDieStaysOnFaces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEAttributeSetActionDieRangeTest::RunTest(const FString& Parameters)
{
	FDoEActionTestWorld Test;

	const FGameplayAttribute Dice[] = {
		UDoEAttributeSet::GetActionDie1Attribute(),
		UDoEAttributeSet::GetActionDie2Attribute(),
	};

	for (const FGameplayAttribute& Die : Dice)
	{
		const FString Name = Die.GetName();

		ApplyInstant(Test, Die, EGameplayModOp::Override, 9.f);
		TestEqual(FString::Printf(TEXT("%s set to 9 stays at 6"), *Name), Test.Attribute(Die), 6.f);

		ApplyInstant(Test, Die, EGameplayModOp::Override, 0.f);
		TestEqual(FString::Printf(TEXT("%s set to 0 stays at 1"), *Name), Test.Attribute(Die), 1.f);

		ApplyInstant(Test, Die, EGameplayModOp::Override, 4.f);
		ApplyInstant(Test, Die, EGameplayModOp::Additive, -10.f);
		TestEqual(FString::Printf(TEXT("%s taken 10 below 4 stays at 1"), *Name), Test.Attribute(Die), 1.f);

		ApplyInstant(Test, Die, EGameplayModOp::Additive, 10.f);
		TestEqual(FString::Printf(TEXT("%s raised 10 above 1 stays at 6"), *Name), Test.Attribute(Die), 6.f);
	}
	return true;
}

#endif
