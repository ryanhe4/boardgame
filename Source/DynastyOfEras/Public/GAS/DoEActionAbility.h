#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "DoEActionAbility.generated.h"

struct FDoEActionTargetData;

/**
 * Base of every action Ability (Acquire, Build, Trade, Grow) (ADR-0004).
 * Runs on the server only, without prediction, instanced per actor, and requires
 * State.Turn.Active, so turn gating is declared here once. A subclass is triggered
 * by its own Event.Action.* tag: C++ subclasses call SetActionEventTag in their
 * constructor, Blueprint subclasses add the entry to Ability Triggers.
 */
UCLASS(Abstract, Blueprintable)
class DYNASTYOFERAS_API UDoEActionAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UDoEActionAbility();

protected:
	/** Makes this Ability trigger on the given action event. Call from a subclass constructor. */
	void SetActionEventTag(const FGameplayTag& EventTag);

	/** The action's arguments as sent to the server action entry point, or null when the event carries none. */
	static const FDoEActionTargetData* GetActionTargetData(const FGameplayEventData* TriggerEventData);
};
