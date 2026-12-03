#pragma once

#include "CoreMinimal.h"

namespace DoE::Rules
{
	/** A game has exactly this many Ware types (GLOSSARY: Wares). */
	constexpr int32 NumWareTypes = 12;
	/** Each die number, 1 to 6, belongs to exactly this many Ware types. */
	constexpr int32 WareTypesPerNumber = 2;

	/** One Ware: its type and the die number it is Sold with, fixed by its type. */
	struct FWare
	{
		FName Type;
		/** 1 to 6. */
		int32 Number = 0;

		bool operator==(const FWare& Other) const { return Type == Other.Type && Number == Other.Number; }
	};

	/** The rules-relevant definition of a Ware type: its id, its die number and how many copies the Ware pile holds. */
	struct FWareSpec
	{
		FName Type;
		/** 1 to 6. */
		int32 Number = 0;
		/** Copies in the Ware pile; at least 1. */
		int32 Count = 0;
	};

	/**
	 * Why a game cannot be played with these Ware types, for the log; empty if it can: exactly NumWareTypes types, all
	 * different, WareTypesPerNumber of them on each number 1 to 6, each with at least one copy.
	 */
	DYNASTYOFERAS_API FString FindWareTypesProblem(TConstArrayView<FWareSpec> WareTypes);

	/** One Stockpile slot: the Ware type it holds, that type's number, and how many; empty (Count 0, no type) otherwise. */
	struct FStockpileSlot
	{
		FName Type;
		int32 Number = 0;
		int32 Count = 0;

		bool IsEmpty() const { return Count == 0; }
		bool operator==(const FStockpileSlot& Other) const = default;
	};

	/**
	 * A Player's Stockpile (GLOSSARY): NumSlots slots, each holding any number of Wares of one type. A Ware of a type
	 * already held stacks on that type's slot; a Ware of a new type takes the lowest empty slot.
	 */
	class DYNASTYOFERAS_API FStockpile
	{
	public:
		static constexpr int32 NumSlots = 3;

		/** Slot 1 to NumSlots; an empty slot for any other. */
		FStockpileSlot GetSlot(int32 Slot) const { return Slot >= 1 && Slot <= NumSlots ? Slots[Slot - 1] : FStockpileSlot(); }

		/**
		 * Every Ware type held or in Incoming, once each: the held ones in slot order, then the incoming ones in the order
		 * they come. When there are more than NumSlots, the Player keeps NumSlots of them (MustChooseKept).
		 */
		TArray<FWare> ListTypesWith(TConstArrayView<FWare> Incoming) const;

		/** How many Ware types it would hold after taking every Ware of Incoming. */
		int32 CountTypesAfterTaking(TConstArrayView<FWare> Incoming) const { return ListTypesWith(Incoming).Num(); }

		/** Whether taking Incoming makes more than NumSlots types, so the Player must choose the NumSlots types to keep. */
		bool MustChooseKept(TConstArrayView<FWare> Incoming) const { return CountTypesAfterTaking(Incoming) > NumSlots; }

		/**
		 * Whether Kept is a valid choice of types to keep when taking Incoming (GLOSSARY: Stockpile): empty when every type
		 * fits; otherwise exactly NumSlots different types, each held or in Incoming.
		 */
		bool IsValidKept(TConstArrayView<FWare> Incoming, TConstArrayView<FName> Kept) const;

		/**
		 * Takes Incoming, keeping only the types of Kept when they do not all fit: every Ware of another type, held or
		 * incoming, is dropped for nothing, and an incoming kept type takes the lowest empty slot. Returns false, changing
		 * nothing, unless Kept is valid (IsValidKept).
		 */
		bool Take(TConstArrayView<FWare> Incoming, TConstArrayView<FName> Kept = {});

		/** How many Wares of number Number (1 to 6) it holds, over every slot. */
		int32 CountNumbered(int32 Number) const;

		/** Empties every slot holding Wares of number Number (a Sell) and returns how many Wares they held. */
		int32 TakeNumbered(int32 Number);

		/** A Stockpile holding InSlots[0] in slot 1, and so on; slots past NumSlots are ignored. */
		static FStockpile FromSlots(TConstArrayView<FStockpileSlot> InSlots);

	private:
		TStaticArray<FStockpileSlot, NumSlots> Slots;
	};
}
