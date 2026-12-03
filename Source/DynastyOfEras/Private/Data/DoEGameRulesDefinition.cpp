#include "Data/DoEGameRulesDefinition.h"

UDoEGameRulesDefinition::UDoEGameRulesDefinition()
{
	DefinitionType = TEXT("GameRulesDefinition");
}

DoE::Rules::FGreatPersonRules UDoEGameRulesDefinition::ToGreatPersonRules() const
{
	return DoE::Rules::FGreatPersonRules{ GreatPersonGold, GreatPersonPopulation };
}

DoE::Rules::FSellRules UDoEGameRulesDefinition::ToSellRules() const
{
	return DoE::Rules::FSellRules{ SellVictoryPointsTwoPlayers, SellVictoryPointsThreePlayers, SellVictoryPointsFourPlayers };
}
