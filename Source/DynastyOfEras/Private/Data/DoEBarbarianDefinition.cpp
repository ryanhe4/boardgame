#include "Data/DoEBarbarianDefinition.h"

UDoEBarbarianDefinition::UDoEBarbarianDefinition()
{
	DefinitionType = TEXT("BarbarianDefinition");
}

TOptional<DoE::Rules::FPlayerStock> UDoEBarbarianDefinition::ToPenalty() const
{
	const DoE::Rules::FPlayerStock Penalty = Loss.ToRules();
	const int32 Parts[] = { Penalty.Resources.Gold, Penalty.Resources.Food, Penalty.Resources.Materials, Penalty.Resources.Luxuries,
		Penalty.VictoryPoints };
	bool bTakesSomething = false;
	for (const int32 Part : Parts)
	{
		if (Part < 0)
		{
			return {};
		}
		bTakesSomething |= Part > 0;
	}
	return bTakesSomething ? Penalty : TOptional<DoE::Rules::FPlayerStock>();
}
