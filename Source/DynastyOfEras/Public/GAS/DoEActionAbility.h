#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "DoEActionAbility.generated.h"

struct FDoEActionTargetData;

/**
 * Base of every action Ability (Acquire, Build, Trade, Grow) (ADR-0004).
 * Runs on the server only, without prediction, instanced per actor, and requires
 * State.Turn.Active, so turn gating is declared here once. A subclass, C++ or Blueprint,
 * only states its ActionEventTag; this base turns it into the Ability's gameplay event trigger.
 */
UCLASS(Abstract, Blueprintable)
class DYNASTYOFERAS_API UDoEActionAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UDoEActionAbility();

	virtual void PostInitProperties() override;
	virtual void PostLoad() override;
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

protected:
	/**
	 * The Event.Action.* tag that triggers this Ability. Set it in a C++ subclass constructor or in a
	 * Blueprint subclass's defaults. Do not add Event.Action.* entries to Ability Triggers yourself:
	 * this base replaces them with this tag.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Action", meta = (Categories = "Event.Action"))
	FGameplayTag ActionEventTag;

	/** The action's arguments as sent to the server action entry point, or null when the event carries none. */
	static const FDoEActionTargetData* GetActionTargetData(const FGameplayEventData* TriggerEventData);

private:
	/** Makes ActionEventTag the only Event.Action.* gameplay event trigger in AbilityTriggers. */
	void ApplyActionEventTrigger();
};
