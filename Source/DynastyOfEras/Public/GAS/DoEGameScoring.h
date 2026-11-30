#pragma once

#include "CoreMinimal.h"

class ADoEPlayerState;
class IDoEActionHost;

/**
 * Scoring and production that happen outside an action (#8, #15, ADR-0004): the pure rule core computes them, and
 * each Player's share is added to their attributes with one stock-change GameplayEffect. The GameMode calls these when an Era
 * or the game ends. Players without a Territory score nothing and take no place.
 */
namespace DoE::GAS
{
	/** Adds every Player's Culture and Science place points (DoE::Rules::EraEndVictoryPoints). Server only. */
	DYNASTYOFERAS_API void ApplyEraEndScoring(TConstArrayView<ADoEPlayerState*> Players, const IDoEActionHost& Host);

	/** Pays every Player what the tiles on their Territory produce (DoE::Rules::TerritoryProduction). Server only. */
	DYNASTYOFERAS_API void ApplyEraEndProduction(TConstArrayView<ADoEPlayerState*> Players, const IDoEActionHost& Host);

	/** Adds every Player's end-game points: end-game scoring Passives and leftover resources (DoE::Rules::EndGameVictoryPoints). Server only. */
	DYNASTYOFERAS_API void ApplyEndGameScoring(TConstArrayView<ADoEPlayerState*> Players, const IDoEActionHost& Host);

	/**
	 * The winners once all scoring is applied, in the order given: decided from the VictoryPoints attribute, ties broken
	 * by City Completions, then by Gold (DoE::Rules::FindWinners). Every Player still tied wins.
	 */
	DYNASTYOFERAS_API TArray<ADoEPlayerState*> FindWinners(TConstArrayView<ADoEPlayerState*> Players);
}
