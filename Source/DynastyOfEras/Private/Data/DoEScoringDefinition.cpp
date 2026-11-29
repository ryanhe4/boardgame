#include "Data/DoEScoringDefinition.h"

UDoEScoringDefinition::UDoEScoringDefinition()
{
	DefinitionType = TEXT("ScoringDefinition");
	CityCompletionVictoryPoints = { 10, 8, 6, 4, 2 };
	EraPioneerVictoryPoints = { 5, 2 };
	CultureRankVictoryPoints = { 3, 2, 1 };
	ScienceRankVictoryPoints = { 3, 2, 1 };
}

DoE::Rules::FScoringRules UDoEScoringDefinition::ToScoringRules() const
{
	DoE::Rules::FScoringRules Rules;
	Rules.CityCompletionVictoryPoints = CityCompletionVictoryPoints;
	Rules.EraPioneerVictoryPoints = EraPioneerVictoryPoints;
	Rules.CultureRankVictoryPoints = CultureRankVictoryPoints;
	Rules.ScienceRankVictoryPoints = ScienceRankVictoryPoints;
	Rules.LeaderAdjacencyVictoryPoints = LeaderAdjacencyVictoryPoints;
	Rules.ResourcesPerVictoryPoint = ResourcesPerVictoryPoint;
	return Rules;
}
