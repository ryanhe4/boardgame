#include "GAS/DoEGameplayTags.h"

namespace DoE::Tags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Action, "Event.Action", "Parent of all action events sent to a Player's ASC");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Action_Acquire, "Event.Action.Acquire", "Triggers the Acquire action Ability");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Action_Build, "Event.Action.Build", "Triggers the Build action Ability");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Action_Trade, "Event.Action.Trade", "Triggers the Trade action Ability");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Action_Grow, "Event.Action.Grow", "Triggers the Grow action Ability");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Action_ClaimGoldenAge, "Event.Action.ClaimGoldenAge", "Takes a pending Golden Age as Gold or a Bonus Lap turn");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Action_DeclineFreeAction, "Event.Action.DeclineFreeAction", "Discards one Free Action without using it");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Action_LimitedBuild, "Event.Action.LimitedBuild",
		"Triggers the limited Build Ability: Builds a Holding Area tile without the Tile Value condition, with a chosen Tile Value");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Action_DeclineLimitedBuild, "Event.Action.DeclineLimitedBuild", "Discards one limited Build without using it");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Action_ChooseGreatPerson, "Event.Action.ChooseGreatPerson", "Decides what to do with a Great Person just earned");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Action_ChooseTechnology, "Event.Action.ChooseTechnology", "Learns a Technology after reaching a Science threshold");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Action_Purchase, "Event.Action.Purchase", "Purchases a Black Market tile for Gold, keeping the turn");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Action_Sell, "Event.Action.Sell", "Triggers the Sell action Ability: sells the Stockpile's Wares of the die value's number");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Action_Chop, "Event.Action.Chop", "Triggers the Chop action Ability: clears a Forest of the die value's Chop number for Materials");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Turn_Active, "State.Turn.Active", "It is this Player's turn; action Abilities may activate");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_ActionDie_1_Used, "State.ActionDie.1.Used", "Action Die 1 has already paid for an action this turn");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_ActionDie_2_Used, "State.ActionDie.2.Used", "Action Die 2 has already paid for an action this turn");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_GoldenAge_Pending, "State.GoldenAge.Pending", "This Player rolled a Golden Age and has not claimed it");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_GoldenAge_BonusLap, "State.GoldenAge.BonusLap", "This Player took this Round's Golden Age as a Bonus Lap turn");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_BonusLap_Turn, "State.BonusLap.Turn", "This Player is taking a Bonus Lap turn: one new Action Die, and no Acquire");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Tile_Built, "GameplayCue.Tile.Built", "A tile was Built; Location holds its hex (Q, R)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_City_Completed, "GameplayCue.City.Completed", "A City Completion; Location holds the Settlement's hex (Q, R)");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SetByCaller_Gold, "SetByCaller.Gold", "Gold change of an action GameplayEffect");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SetByCaller_Food, "SetByCaller.Food", "Food change of an action GameplayEffect");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SetByCaller_Materials, "SetByCaller.Materials", "Materials change of an action GameplayEffect");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SetByCaller_Luxuries, "SetByCaller.Luxuries", "Luxuries change of an action GameplayEffect");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SetByCaller_Population, "SetByCaller.Population", "Population change of an action GameplayEffect");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SetByCaller_VictoryPoints, "SetByCaller.VictoryPoints", "Victory Points change of an action GameplayEffect");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SetByCaller_ActionDie, "SetByCaller.ActionDie", "New value of an Action Die");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Tile_Category, "Tile.Category", "Parent of all tile categories");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Tile_Category_Settlement, "Tile.Category.Settlement", "A tile that founds a city with its own City Ring");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Tile_Category_Settlement_Capital, "Tile.Category.Settlement.Capital", "The Settlement every Player starts with");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Tile_Category_Development, "Tile.Category.Development", "A tile that produces resources");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Tile_Category_Building, "Tile.Category.Building", "A tile that grants culture, science or commerce effects");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Tile_Category_Wonder, "Tile.Category.Wonder", "A unique, powerful tile");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Tile_Category_GreatPerson, "Tile.Category.GreatPerson", "A one-use tile with an immediate effect");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Tile_Category_Ship, "Tile.Category.Ship", "A tile Built on River or Coast that takes a Storehouse Sector's Wares");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Tile_Trait, "Tile.Trait", "Parent of tile trait tags; children are defined as content");
}
