#pragma once

#include "CoreMinimal.h"

namespace DoE::Rules
{
	/** Lowest and highest face of an Action Die. */
	inline constexpr int32 ActionDieMin = 1;
	inline constexpr int32 ActionDieMax = 6;

	/** Every Player holds two Action Dice, numbered 1 and 2. */
	inline constexpr int32 ActionDicePerPlayer = 2;

	/** One Player's rolled Action Die values for a Round; element 0 is die 1. */
	using FActionDiceRoll = TStaticArray<int32, ActionDicePerPlayer>;

	/**
	 * Which of one Player's Action Dice have paid for an action this Round. The GAS layer owns this state
	 * (State.ActionDie.<n>.Used, ADR-0004); rules that need it take it as input.
	 */
	struct FUsedActionDice
	{
		static_assert(ActionDicePerPlayer == 2, "The constructor names one flag per Action Die.");

		FUsedActionDice() = default;
		FUsedActionDice(bool bDie1Used, bool bDie2Used) : bUsed{ bDie1Used, bDie2Used } {}

		/** Whether Action Die 1 or 2 is used; false for any other die. */
		bool IsUsed(int32 DieIndex) const { return DieIndex >= 1 && DieIndex <= ActionDicePerPlayer && bUsed[DieIndex - 1]; }

		/** The lowest-numbered unused Action Die; unset if both are used. */
		TOptional<int32> FirstUnused() const
		{
			for (int32 Die = 1; Die <= ActionDicePerPlayer; ++Die)
			{
				if (!IsUsed(Die))
				{
					return Die;
				}
			}
			return {};
		}

		int32 NumUsed() const
		{
			int32 Count = 0;
			for (bool bDieUsed : bUsed)
			{
				Count += bDieUsed ? 1 : 0;
			}
			return Count;
		}

	private:
		bool bUsed[ActionDicePerPlayer] = {};
	};

	/**
	 * Adjusts an Action Die value by Delta (normally +1 or -1), wrapping around the faces:
	 * 6 + 1 becomes 1 and 1 - 1 becomes 6.
	 */
	inline int32 AdjustActionDie(int32 Value, int32 Delta)
	{
		constexpr int32 Faces = ActionDieMax - ActionDieMin + 1;
		const int32 Offset = ((Value - ActionDieMin + Delta) % Faces + Faces) % Faces;
		return ActionDieMin + Offset;
	}
}
