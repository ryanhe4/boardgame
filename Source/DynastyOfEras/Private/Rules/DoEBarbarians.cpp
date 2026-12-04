#include "Rules/DoEBarbarians.h"

namespace DoE::Rules
{
	TArray<int32> FindBarbarianTargets(TConstArrayView<int32> Military)
	{
		TArray<int32> Targets;
		if (Military.IsEmpty())
		{
			return Targets;
		}
		int32 Lowest = Military[0];
		for (const int32 Value : Military)
		{
			Lowest = FMath::Min(Lowest, Value);
		}
		for (int32 Index = 0; Index < Military.Num(); ++Index)
		{
			if (Military[Index] == Lowest)
			{
				Targets.Add(Index);
			}
		}
		return Targets;
	}

	FPlayerStock BarbarianLoss(const FPlayerStock& Penalty, const FPlayerStock& Stock)
	{
		const auto Part = [](int32 Lost, int32 Held) { return FMath::Clamp(Lost, 0, FMath::Max(Held, 0)); };
		FPlayerStock Loss;
		Loss.Resources.Gold = Part(Penalty.Resources.Gold, Stock.Resources.Gold);
		Loss.Resources.Food = Part(Penalty.Resources.Food, Stock.Resources.Food);
		Loss.Resources.Materials = Part(Penalty.Resources.Materials, Stock.Resources.Materials);
		Loss.Resources.Luxuries = Part(Penalty.Resources.Luxuries, Stock.Resources.Luxuries);
		Loss.VictoryPoints = Part(Penalty.VictoryPoints, Stock.VictoryPoints);
		return Loss;
	}
}
