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

	int32 FStockpile::CountTypesAfterTaking(TConstArrayView<FWare> Incoming) const
	{
		TSet<FName> Types;
		for (const FStockpileSlot& Slot : Slots)
		{
			if (!Slot.IsEmpty())
			{
				Types.Add(Slot.Type);
			}
		}
		for (const FWare& Ware : Incoming)
		{
			Types.Add(Ware.Type);
		}
		return Types.Num();
	}

	bool FStockpile::Take(TConstArrayView<FWare> Incoming)
	{
		if (!CanTake(Incoming))
		{
			return false;
		}
		for (const FWare& Ware : Incoming)
		{
			FStockpileSlot* Target = nullptr;
			for (FStockpileSlot& Slot : Slots)
			{
				if (!Slot.IsEmpty() && Slot.Type == Ware.Type)
				{
					Target = &Slot;
					break;
				}
			}
			for (int32 Index = 0; Target == nullptr && Index < NumSlots; ++Index)
			{
				if (Slots[Index].IsEmpty())
				{
					Target = &Slots[Index];
					Target->Type = Ware.Type;
					Target->Number = Ware.Number;
				}
			}
			// CanTake left a slot for every type.
			++Target->Count;
		}
		return true;
	}

	int32 FStockpile::CountNumbered(int32 Number) const
	{
		int32 Count = 0;
		for (const FStockpileSlot& Slot : Slots)
		{
			if (!Slot.IsEmpty() && Slot.Number == Number)
			{
				Count += Slot.Count;
			}
		}
		return Count;
	}

	int32 FStockpile::TakeNumbered(int32 Number)
	{
		const int32 Count = CountNumbered(Number);
		for (FStockpileSlot& Slot : Slots)
		{
			if (!Slot.IsEmpty() && Slot.Number == Number)
			{
				Slot = FStockpileSlot();
			}
		}
		return Count;
	}

	FStockpile FStockpile::FromSlots(TConstArrayView<FStockpileSlot> InSlots)
	{
		FStockpile Stockpile;
		for (int32 Index = 0; Index < NumSlots && Index < InSlots.Num(); ++Index)
		{
			Stockpile.Slots[Index] = InSlots[Index].Count > 0 ? InSlots[Index] : FStockpileSlot();
		}
		return Stockpile;
	}
}
