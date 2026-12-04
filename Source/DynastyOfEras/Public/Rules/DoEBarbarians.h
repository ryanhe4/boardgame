#pragma once

#include "CoreMinimal.h"
#include "Rules/DoEActions.h"

/**
 * Barbarians (GLOSSARY "Barbarian", ADR-0009): each Era reveals one Barbarian card; when the Era ends, before its
 * Culture scoring, the Players with the lowest Military lose the card's penalty. Tiles are never lost and no tribute
 * buys the penalty off.
 */
namespace DoE::Rules
{
	/**
	 * Which Players a Barbarian card strikes, by index into Military (each Player's Military, in any order): every
	 * Player with the lowest Military. A tie strikes all of them, and so does no Military anywhere. Ascending; empty for no Players.
	 */
	DYNASTYOFERAS_API TArray<int32> FindBarbarianTargets(TConstArrayView<int32> Military);

	/**
	 * What a struck Player loses of Penalty (Gold, Food, Materials, Luxuries and Victory Points; its Population is
	 * ignored) when holding Stock: each part stops at what they hold, so nothing goes below 0.
	 */
	DYNASTYOFERAS_API FPlayerStock BarbarianLoss(const FPlayerStock& Penalty, const FPlayerStock& Stock);
}
