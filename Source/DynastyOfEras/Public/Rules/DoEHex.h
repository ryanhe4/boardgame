#pragma once

#include "CoreMinimal.h"

namespace DoE::Rules
{
	/** A hex on a Territory, in axial coordinates (Q, R). The implicit cube coordinate is S = -Q - R. */
	struct FHex
	{
		int32 Q = 0;
		int32 R = 0;

		FHex() = default;
		FHex(int32 InQ, int32 InR) : Q(InQ), R(InR) {}

		int32 S() const { return -Q - R; }

		bool operator==(const FHex& Other) const = default;
		FHex operator+(const FHex& Other) const { return FHex(Q + Other.Q, R + Other.R); }

		/** The six axial direction offsets, clockwise starting from the north-east neighbor. */
		static const TStaticArray<FHex, 6>& Directions()
		{
			static const TStaticArray<FHex, 6> Offsets = { FHex(1, -1), FHex(1, 0), FHex(0, 1), FHex(-1, 1), FHex(-1, 0), FHex(0, -1) };
			return Offsets;
		}

		/** The six hexes around this one, whether or not they lie on any Territory. */
		TArray<FHex> Neighbors() const
		{
			TArray<FHex> Result;
			Result.Reserve(6);
			for (const FHex& Dir : Directions())
			{
				Result.Add(*this + Dir);
			}
			return Result;
		}

		/** Number of steps between two hexes (cube distance). */
		static int32 Distance(const FHex& A, const FHex& B)
		{
			const int32 DQ = FMath::Abs(A.Q - B.Q);
			const int32 DR = FMath::Abs(A.R - B.R);
			const int32 DS = FMath::Abs(A.S() - B.S());
			return FMath::Max3(DQ, DR, DS);
		}

		static bool AreAdjacent(const FHex& A, const FHex& B) { return Distance(A, B) == 1; }

		friend uint32 GetTypeHash(const FHex& Hex) { return HashCombineFast(::GetTypeHash(Hex.Q), ::GetTypeHash(Hex.R)); }
	};
}
