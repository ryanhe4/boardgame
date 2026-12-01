#include "Data/DoEGameRulesDefinition.h"

UDoEGameRulesDefinition::UDoEGameRulesDefinition()
{
	DefinitionType = TEXT("GameRulesDefinition");
}

DoE::Rules::FGreatPersonRules UDoEGameRulesDefinition::ToGreatPersonRules() const
{
	return DoE::Rules::FGreatPersonRules{ GreatPersonGold, GreatPersonPopulation };
}
