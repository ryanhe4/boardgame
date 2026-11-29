#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "DoEAttributeSet.generated.h"

/**
 * Numeric player state of one Player, owned by the PlayerState's ASC (ADR-0004).
 * All attributes replicate to every client: resources are public information.
 * Only Gold exists so far; the rest of the attributes and their clamps come in #27.
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API UDoEAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	ATTRIBUTE_ACCESSORS_BASIC(UDoEAttributeSet, Gold);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UFUNCTION()
	void OnRep_Gold(const FGameplayAttributeData& OldValue);

private:
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Gold, Category = "Resources", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Gold;
};
