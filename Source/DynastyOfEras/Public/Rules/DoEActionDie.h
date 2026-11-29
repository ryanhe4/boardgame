#pragma once

#include "CoreMinimal.h"

namespace DoE::Rules
{
	/** Lowest and highest face of an Action Die. */
	inline constexpr int32 ActionDieMin = 1;
	inline constexpr int32 ActionDieMax = 6;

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
