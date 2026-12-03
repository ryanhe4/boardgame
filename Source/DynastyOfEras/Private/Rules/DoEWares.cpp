#include "Rules/DoEWares.h"

#include "Rules/DoEActionDie.h"

namespace DoE::Rules
{
	FString FindWareTypesProblem(TConstArrayView<FWareSpec> WareTypes)
	{
		if (WareTypes.Num() != NumWareTypes)
		{
			return FString::Printf(TEXT("there are %d Ware kinds, not %d"), WareTypes.Num(), NumWareTypes);
		}
		TSet<FName> Seen;
		int32 TypesOnNumber[ActionDieMax + 1] = {};
		for (const FWareSpec& Ware : WareTypes)
		{
			bool bAlreadySeen = false;
			Seen.Add(Ware.Type, &bAlreadySeen);
			if (bAlreadySeen)
			{
				return FString::Printf(TEXT("Ware kind %s is listed more than once"), *Ware.Type.ToString());
			}
			if (Ware.Number < ActionDieMin || Ware.Number > ActionDieMax)
			{
				return FString::Printf(TEXT("Ware kind %s has number %d, not 1 to 6"), *Ware.Type.ToString(), Ware.Number);
			}
			if (Ware.Count < 1)
			{
				return FString::Printf(TEXT("Ware kind %s has %d copies, fewer than 1"), *Ware.Type.ToString(), Ware.Count);
			}
			++TypesOnNumber[Ware.Number];
		}
		for (int32 Number = ActionDieMin; Number <= ActionDieMax; ++Number)
		{
			if (TypesOnNumber[Number] != WareTypesPerNumber)
			{
				return FString::Printf(TEXT("number %d has %d Ware kinds, not %d"), Number, TypesOnNumber[Number], WareTypesPerNumber);
			}
		}
		return FString();
	}

	TArray<FWare> FStockpile::ListTypesWith(TConstArrayView<FWare> Incoming) const
	{
		TArray<FWare> Types;
		const auto AddType = [&Types](FName Type, int32 Number)
		{
			if (!Types.ContainsByPredicate([Type](const FWare& Listed) { return Listed.Type == Type; }))
			{
				Types.Add({ Type, Number });
			}
		};
		for (const FStockpileSlot& Slot : Slots)
		{
			if (!Slot.IsEmpty())
			{
				AddType(Slot.Type, Slot.Number);
			}
		}
		for (const FWare& Ware : Incoming)
		{
			AddType(Ware.Type, Ware.Number);
		}
		return Types;
	}

	bool FStockpile::IsValidKept(TConstArrayView<FWare> Incoming, TConstArrayView<FName> Kept) const
	{
		if (!MustChooseKept(Incoming))
		{
			return Kept.IsEmpty();
		}
		if (Kept.Num() != NumSlots)
		{
			return false;
		}
		const TArray<FWare> Types = ListTypesWith(Incoming);
		for (int32 Index = 0; Index < Kept.Num(); ++Index)
		{
			const FName Type = Kept[Index];
			const bool bListed = Types.ContainsByPredicate([Type](const FWare& Listed) { return Listed.Type == Type; });
			if (!bListed || MakeArrayView(Kept.GetData(), Index).Contains(Type))
			{
				return false;
			}
		}
		return true;
	}

	bool FStockpile::Take(TConstArrayView<FWare> Incoming, TConstArrayView<FName> Kept)
	{
		if (!IsValidKept(Incoming, Kept))
		{
			return false;
		}
		const bool bChoosing = !Kept.IsEmpty();
		if (bChoosing)
		{
			for (FStockpileSlot& Slot : Slots)
			{
				if (!Slot.IsEmpty() && !Kept.Contains(Slot.Type))
				{
					Slot = FStockpileSlot();
				}
			}
		}
		for (const FWare& Ware : Incoming)
		{
			if (bChoosing && !Kept.Contains(Ware.Type))
			{
				continue;
			}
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
			// IsValidKept left a slot for every kind taken.
			++Target->Count;
		}
		return true;
	}

	int32 FStockpile::CountOfKind(FName Kind) const
	{
		for (const FStockpileSlot& Slot : Slots)
		{
			if (!Slot.IsEmpty() && Slot.Type == Kind)
			{
				return Slot.Count;
			}
		}
		return 0;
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

	TOptional<int32> FStockpile::FindNumberOfKind(FName Kind) const
	{
		for (const FStockpileSlot& Slot : Slots)
		{
			if (!Slot.IsEmpty() && Slot.Type == Kind)
			{
				return Slot.Number;
			}
		}
		return {};
	}

	int32 FStockpile::TakeKind(FName Kind)
	{
		for (FStockpileSlot& Slot : Slots)
		{
			if (!Slot.IsEmpty() && Slot.Type == Kind)
			{
				const int32 Count = Slot.Count;
				Slot = FStockpileSlot();
				return Count;
			}
		}
		return 0;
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
