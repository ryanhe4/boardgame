#pragma once

#include "NativeGameplayTags.h"

/**
 * Native GameplayTags for the GAS layer (ADR-0004). Defined in C++ so typos fail
 * at compile time and tests can reference them.
 */
namespace DoETags
{
	/** Parent of every action event. Only its children are accepted by the server action entry point. */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Action);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Action_Acquire);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Action_Build);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Action_Trade);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Action_Grow);

	/** Owned by a Player's ASC while it is that Player's turn. Action Abilities require it. */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Turn_Active);

	/** Owned by a Player's ASC once that Action Die has paid for an action this turn. */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_ActionDie_1_Used);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_ActionDie_2_Used);
}
