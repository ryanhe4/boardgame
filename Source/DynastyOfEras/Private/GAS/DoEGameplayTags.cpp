#include "GAS/DoEGameplayTags.h"

namespace DoETags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Action, "Event.Action", "Parent of all action events sent to a Player's ASC");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Action_Acquire, "Event.Action.Acquire", "Triggers the Acquire action Ability");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Action_Build, "Event.Action.Build", "Triggers the Build action Ability");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Action_Trade, "Event.Action.Trade", "Triggers the Trade action Ability");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Action_Grow, "Event.Action.Grow", "Triggers the Grow action Ability");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Turn_Active, "State.Turn.Active", "It is this Player's turn; action Abilities may activate");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_ActionDie_1_Used, "State.ActionDie.1.Used", "Action Die 1 has already paid for an action this turn");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_ActionDie_2_Used, "State.ActionDie.2.Used", "Action Die 2 has already paid for an action this turn");
}
