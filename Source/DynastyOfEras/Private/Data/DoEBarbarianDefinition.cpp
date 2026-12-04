#include "Data/DoEBarbarianDefinition.h"

UDoEBarbarianDefinition::UDoEBarbarianDefinition()
{
	DefinitionType = TEXT("BarbarianDefinition");
}

TOptional<DoE::Rules::FPlayerStock> UDoEBarbarianDefinition::ToPenalty() const
{
	DoE::Rules::FPlayerStock Penalty;
	Penalty.Resources.Gold = GoldLoss;
	Penalty.Resources.Food = FoodLoss;
	Penalty.Resources.Materials = MaterialsLoss;
	Penalty.Resources.Luxuries = LuxuriesLoss;
	Penalty.VictoryPoints = VictoryPointsLoss;
	const int32 Losses[] = { GoldLoss, FoodLoss, MaterialsLoss, LuxuriesLoss, VictoryPointsLoss };
	bool bTakesSomething = false;
	for (const int32 Loss : Losses)
	{
		if (Loss < 0)
		{
			return {};
		}
		bTakesSomething |= Loss > 0;
	}
	return bTakesSomething ? Penalty : TOptional<DoE::Rules::FPlayerStock>();
}
