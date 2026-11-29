#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "DoEAttributeSet.generated.h"

/** The keys of one Action Die: the attribute holding its value and the tag marking it used this turn. */
struct FDoEActionDie
{
	FGameplayAttribute Value;
	FGameplayTag UsedTag;
};

/**
 * Numeric player state of one Player, owned by the PlayerState's ASC (ADR-0004).
 * All attributes replicate to every client: resources are public information.
 *
 * Action Die values are clamped to 1-6 here only as a guard against invalid states; the clamp
 * does not implement the adjustment rule. A die adjustment (spending Population for +-1) must
 * compute the wrapped value with DoE::Rules::AdjustActionDie and apply it with an Override
 * modifier. An Additive +-1 would be clamped at 6 or 1 instead of wrapping around.
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API UDoEAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UDoEAttributeSet();

	ATTRIBUTE_ACCESSORS_BASIC(UDoEAttributeSet, Gold);
	ATTRIBUTE_ACCESSORS_BASIC(UDoEAttributeSet, Food);
	ATTRIBUTE_ACCESSORS_BASIC(UDoEAttributeSet, Materials);
	ATTRIBUTE_ACCESSORS_BASIC(UDoEAttributeSet, Luxuries);
	ATTRIBUTE_ACCESSORS_BASIC(UDoEAttributeSet, Population);
	ATTRIBUTE_ACCESSORS_BASIC(UDoEAttributeSet, VictoryPoints);
	ATTRIBUTE_ACCESSORS_BASIC(UDoEAttributeSet, ActionDie1);
	ATTRIBUTE_ACCESSORS_BASIC(UDoEAttributeSet, ActionDie2);

	/** The attribute and Used tag of Action Die 1 or 2, so callers need not switch on the die index; unset for any other index. */
	static TOptional<FDoEActionDie> FindActionDie(int32 DieIndex);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;

protected:
	/** Keeps NewValue within the legal range of Attribute: never below 0 for resources and Population,
	 * always on a face (1-6) for the Action Dice. */
	void ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const;

	UFUNCTION()
	void OnRep_Gold(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_Food(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_Materials(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_Luxuries(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_Population(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_VictoryPoints(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_ActionDie1(const FGameplayAttributeData& OldValue);
	UFUNCTION()
	void OnRep_ActionDie2(const FGameplayAttributeData& OldValue);

private:
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Gold, Category = "Resources", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Gold;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Food, Category = "Resources", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Food;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Materials, Category = "Resources", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Materials;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Luxuries, Category = "Resources", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Luxuries;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Population, Category = "Population", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Population;

	/** The single score that decides the winner; every scoring path ends here. */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_VictoryPoints, Category = "Score", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData VictoryPoints;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_ActionDie1, Category = "Action Die", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData ActionDie1;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_ActionDie2, Category = "Action Die", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData ActionDie2;
};
