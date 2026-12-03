#pragma once

#include "CoreMinimal.h"

namespace DoE::Rules
{
	/** A game has exactly this many Ware kinds (GLOSSARY: Wares). */
	constexpr int32 NumWareTypes = 12;
	/** Each die number, 1 to 6, belongs to exactly this many Ware kinds. */
	constexpr int32 WareTypesPerNumber = 2;

	/** The Storehouse has this many Storehouse Sectors, numbered 1 to 6 like the Action Die faces (GLOSSARY: Storehouse Sector). */
	constexpr int32 NumStorehouseSectors = 6;

	/** Whether Sector names a Storehouse Sector, 1 to NumStorehouseSectors. */
	constexpr bool IsStorehouseSector(int32 Sector) { return Sector >= 1 && Sector <= NumStorehouseSectors; }

	/** One Ware: its kind and the die number it is Sold with, fixed by its kind. */
	struct FWare
	{
		FName Type;
		/** 1 to 6. */
		int32 Number = 0;

		bool operator==(const FWare& Other) const { return Type == Other.Type && Number == Other.Number; }
	};

	/** The rules-relevant definition of a Ware kind: its id, its die number and how many copies the Ware pile holds. */
	struct FWareSpec
	{
		FName Type;
		/** 1 to 6. */
		int32 Number = 0;
		/** Copies in the Ware pile; at least 1. */
		int32 Count = 0;
	};

	/**
	 * Why a game cannot be played with these Ware kinds, for the log; empty if it can: exactly NumWareTypes kinds, all
	 * different, WareTypesPerNumber of them on each number 1 to 6, each with at least one copy.
	 */
	DYNASTYOFERAS_API FString FindWareTypesProblem(TConstArrayView<FWareSpec> WareTypes);

	/** One Stockpile slot: the Ware kind it holds, that kind's number, and how many; empty (Count 0, no kind) otherwise. */
	struct FStockpileSlot
	{
		FName Type;
		int32 Number = 0;
		int32 Count = 0;

		bool IsEmpty() const { return Count == 0; }
		bool operator==(const FStockpileSlot& Other) const = default;
	};

	/**
	 * A Player's Stockpile (GLOSSARY): NumSlots slots, each holding any number of Wares of one kind. A Ware of a kind
	 * already held stacks on that kind's slot; a Ware of a new kind takes the lowest empty slot.
	 */
	class DYNASTYOFERAS_API FStockpile
	{
	public:
		static constexpr int32 NumSlots = 3;

		/** Slot 1 to NumSlots; an empty slot for any other. */
		FStockpileSlot GetSlot(int32 Slot) const { return Slot >= 1 && Slot <= NumSlots ? Slots[Slot - 1] : FStockpileSlot(); }

		/**
		 * Every Ware kind held or in Incoming, once each: the held ones in slot order, then the incoming ones in the order
		 * they come. When there are more than NumSlots, the Player keeps NumSlots of them (MustChooseKept).
		 */
		TArray<FWare> ListTypesWith(TConstArrayView<FWare> Incoming) const;

		/** How many Ware kinds it would hold after taking every Ware of Incoming. */
		int32 CountTypesAfterTaking(TConstArrayView<FWare> Incoming) const { return ListTypesWith(Incoming).Num(); }

		/** Whether taking Incoming makes more than NumSlots kinds, so the Player must choose the NumSlots kinds to keep. */
		bool MustChooseKept(TConstArrayView<FWare> Incoming) const { return CountTypesAfterTaking(Incoming) > NumSlots; }

		/**
		 * Whether Kept is a valid choice of kinds to keep when taking Incoming (GLOSSARY: Stockpile): empty when every kind
		 * fits; otherwise exactly NumSlots different kinds, each held or in Incoming.
		 */
		bool IsValidKept(TConstArrayView<FWare> Incoming, TConstArrayView<FName> Kept) const;

		/**
		 * Takes Incoming, keeping only the kinds of Kept when they do not all fit: every Ware of another kind, held or
		 * incoming, is dropped for nothing, and an incoming kept kind takes the lowest empty slot. Returns false, changing
		 * nothing, unless Kept is valid (IsValidKept).
		 */
		bool Take(TConstArrayView<FWare> Incoming, TConstArrayView<FName> Kept = {});

		/** How many Wares of kind Kind it holds; 0 for a kind it does not hold. */
		int32 CountOfKind(FName Kind) const;

		/** How many Wares of number Number (1 to 6) it holds, over every slot. */
		int32 CountNumbered(int32 Number) const;

		/** The die number of kind Kind as held; unset for a kind it does not hold. */
		TOptional<int32> FindNumberOfKind(FName Kind) const;

		/** Empties the slot holding Wares of kind Kind (a Sell) and returns how many Wares it held; 0 for a kind it does not hold. */
		int32 TakeKind(FName Kind);

		/** A Stockpile holding InSlots[0] in slot 1, and so on; slots past NumSlots are ignored. */
		static FStockpile FromSlots(TConstArrayView<FStockpileSlot> InSlots);

	private:
		TStaticArray<FStockpileSlot, NumSlots> Slots;
	};
}
