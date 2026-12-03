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
}
