#pragma once

#include "NativeGameplayTags.h"

/**
 * Native GameplayTags for the GAS layer (ADR-0004). Defined in C++ so typos fail
 * at compile time and tests can reference them.
 */
namespace DoE::Tags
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

	/** Tile categories, one per tile kind in GLOSSARY.md. A tile definition's category maps to one of these. */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tile_Category);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tile_Category_Settlement);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tile_Category_Settlement_Capital);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tile_Category_Development);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tile_Category_Building);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tile_Category_Wonder);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tile_Category_GreatPerson);

	/** Parent of tile trait tags. Its children are content: add them in the project's tag settings, not in C++. */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tile_Trait);
}
