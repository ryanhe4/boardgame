#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "Rules/DoEActions.h"
#include "DoEActionEffects.generated.h"

class UAbilitySystemComponent;

/**
 * Instant GameplayEffect that adds a SetByCaller amount (SetByCaller.<Attribute>, negative to pay) to Gold, Food,
 * Materials, Luxuries, Population and Victory Points. Action costs and gains go through it (ADR-0004); use
 * DoE::GAS::ApplyStockChange rather than building the spec by hand.
 */
UCLASS(NotBlueprintable)
class DYNASTYOFERAS_API UDoEStockChangeEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UDoEStockChangeEffect();
};

/** Instant GameplayEffect that overrides Action Die 1 with the SetByCaller.ActionDie value. */
UCLASS(NotBlueprintable)
class DYNASTYOFERAS_API UDoESetActionDie1Effect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UDoESetActionDie1Effect();
};

/** Instant GameplayEffect that overrides Action Die 2 with the SetByCaller.ActionDie value. */
UCLASS(NotBlueprintable)
class DYNASTYOFERAS_API UDoESetActionDie2Effect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UDoESetActionDie2Effect();
};

namespace DoE::GAS
{
	/** The Player's current stock, read from the attributes. */
	DYNASTYOFERAS_API DoE::Rules::FPlayerStock GetStock(const UAbilitySystemComponent& Asc);

	/** Adds Change (Sign +1) or subtracts it (Sign -1) through UDoEStockChangeEffect. */
	DYNASTYOFERAS_API void ApplyStockChange(UAbilitySystemComponent& Asc, const DoE::Rules::FPlayerStock& Change, int32 Sign = 1);

	/** Sets Action Die 1 or 2 to Value (1-6) through its Set Action Die effect. Returns false, changing nothing, for any other die or value. */
	DYNASTYOFERAS_API bool SetActionDie(UAbilitySystemComponent& Asc, int32 DieIndex, int32 Value);
}
