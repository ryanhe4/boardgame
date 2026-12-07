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

		/**
		 * Sorts Hexes by Q, then R: the one fixed order the rules walk hexes in where the order matters (a seeded draw
		 * per hex, a list shown to the Player), since map and Territory containers keep no order.
		 */
		static void SortByQThenR(TArray<FHex>& Hexes)
		{
			Hexes.Sort([](const FHex& A, const FHex& B) { return A.Q != B.Q ? A.Q < B.Q : A.R < B.R; });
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

		/** The hex holding fractional axial coordinates (Q, R) (cube rounding). */
		static FHex Round(double FractionalQ, double FractionalR)
		{
			const double FractionalS = -FractionalQ - FractionalR;
			double RoundQ = FMath::RoundToDouble(FractionalQ);
			double RoundR = FMath::RoundToDouble(FractionalR);
			const double RoundS = FMath::RoundToDouble(FractionalS);
			const double DiffQ = FMath::Abs(RoundQ - FractionalQ);
			const double DiffR = FMath::Abs(RoundR - FractionalR);
			const double DiffS = FMath::Abs(RoundS - FractionalS);
			if (DiffQ > DiffR && DiffQ > DiffS)
			{
				RoundQ = -RoundR - RoundS;
			}
			else if (DiffR > DiffS)
			{
				RoundR = -RoundQ - RoundS;
			}
			return FHex(FMath::RoundToInt(RoundQ), FMath::RoundToInt(RoundR));
		}

		/** The hexes on the straight (cube) line from From to To, each a neighbor of the one before: From left out, To last. */
		static TArray<FHex> Line(const FHex& From, const FHex& To)
		{
			const int32 Steps = Distance(From, To);
			TArray<FHex> Result;
			Result.Reserve(Steps);
			for (int32 Step = 1; Step <= Steps; ++Step)
			{
				const double Alpha = static_cast<double>(Step) / Steps;
				// Nudged off the hex edges, so a line along an edge always picks the same side.
				Result.Add(Round(FMath::Lerp<double>(From.Q, To.Q, Alpha) + 1e-6, FMath::Lerp<double>(From.R, To.R, Alpha) + 2e-6));
			}
			return Result;
		}

		friend uint32 GetTypeHash(const FHex& Hex) { return HashCombineFast(::GetTypeHash(Hex.Q), ::GetTypeHash(Hex.R)); }
	};
}
