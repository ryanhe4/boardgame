#include "Rules/DoEWares.h"

#include "Rules/DoEActionDie.h"

namespace DoE::Rules
{
	FString FindWareTypesProblem(TConstArrayView<FWareSpec> WareTypes)
	{
		if (WareTypes.Num() != NumWareTypes)
		{
			return FString::Printf(TEXT("there are %d Ware types, not %d"), WareTypes.Num(), NumWareTypes);
		}
		TSet<FName> Seen;
		int32 TypesOnNumber[ActionDieMax + 1] = {};
		for (const FWareSpec& Ware : WareTypes)
		{
			bool bAlreadySeen = false;
			Seen.Add(Ware.Type, &bAlreadySeen);
			if (bAlreadySeen)
			{
				return FString::Printf(TEXT("Ware type %s is listed more than once"), *Ware.Type.ToString());
			}
			if (Ware.Number < ActionDieMin || Ware.Number > ActionDieMax)
			{
				return FString::Printf(TEXT("Ware type %s has number %d, not 1 to 6"), *Ware.Type.ToString(), Ware.Number);
			}
			if (Ware.Count < 1)
			{
				return FString::Printf(TEXT("Ware type %s has %d copies, fewer than 1"), *Ware.Type.ToString(), Ware.Count);
			}
			++TypesOnNumber[Ware.Number];
		}
		for (int32 Number = ActionDieMin; Number <= ActionDieMax; ++Number)
		{
			if (TypesOnNumber[Number] != WareTypesPerNumber)
			{
				return FString::Printf(TEXT("number %d has %d Ware types, not %d"), Number, TypesOnNumber[Number], WareTypesPerNumber);
			}
		}
		return FString();
	}
}
