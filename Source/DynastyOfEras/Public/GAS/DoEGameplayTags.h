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
	/** Takes a pending Golden Age as Gold or as a turn in the Round's Bonus Lap. Not one of the five actions: it spends no Action Die. */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Action_ClaimGoldenAge);
	/** Discards one of the active Player's Free Actions without using it. Spends no Action Die. */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Action_DeclineFreeAction);
	/** Drops one of the active Player's limited actions (ADR-0010) without taking it. Spends no Action Die. */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Action_DeclineLimitedAction);
	/** Decides what to do with the Great Person the active Player has to choose for. Spends no Action Die. */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Action_ChooseGreatPerson);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Action_ChooseTechnology);
	/** Purchases a tile from the Black Market for Gold. Not an action: it spends no Action Die and keeps the turn. */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Action_Purchase);
	/** Sells every Ware of the Action Die value's number from the Stockpile. Needs a real Action Die, not a Free Action. */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Action_Sell);
	/** Chops a Forest next to the Player's tiles whose Chop number is the Action Die value. Needs a real Action Die, not a Free Action. */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Action_Chop);

	/** Owned by a Player's ASC while it is that Player's turn. Action Abilities require it. */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Turn_Active);

	/** Owned by a Player's ASC once that Action Die has paid for an action this turn. */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_ActionDie_1_Used);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_ActionDie_2_Used);

	/** Owned by a Player's ASC from a Golden Age roll until the Player claims it. */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_GoldenAge_Pending);
	/** Owned by a Player's ASC who took this Round's Golden Age as a Bonus Lap turn, until the next Round's roll. */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_GoldenAge_BonusLap);
	/** Owned by a Player's ASC from the start of their Bonus Lap turn until the next Round's roll. */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_BonusLap_Turn);

	/** Executed on the Builder's ASC when a tile is Built, with DoE::GAS::MakeHexCueParameters. */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Tile_Built);
	/** Executed on the Builder's ASC for each City Completion, with the Settlement's hex. */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_City_Completed);

	/** SetByCaller magnitudes of the action GameplayEffects (GAS/DoEActionEffects.h). */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(SetByCaller_Gold);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(SetByCaller_Food);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(SetByCaller_Materials);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(SetByCaller_Luxuries);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(SetByCaller_Population);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(SetByCaller_VictoryPoints);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(SetByCaller_ActionDie);

	/** Tile categories, one per tile kind in GLOSSARY.md. A tile definition's category maps to one of these. */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tile_Category);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tile_Category_Settlement);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tile_Category_Settlement_Capital);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tile_Category_Development);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tile_Category_Building);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tile_Category_Wonder);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tile_Category_GreatPerson);
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tile_Category_Ship);

	/** Parent of tile trait tags. Its children are content: add them in the project's tag settings, not in C++. */
	DYNASTYOFERAS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tile_Trait);
}
