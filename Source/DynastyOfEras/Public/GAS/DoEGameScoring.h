#pragma once

#include "CoreMinimal.h"
#include "Game/DoEReplicatedTypes.h"
#include "Rules/DoEActions.h"

class ADoEPlayerState;
class IDoEActionHost;

/**
 * Scoring and production that happen outside an action (#8, #15, ADR-0004): the pure rule core computes them, and
 * each Player's share is added to their attributes with one stock-change GameplayEffect. The GameMode calls these when an Era
 * or the game ends. Players without a Territory score nothing and take no place.
 */
namespace DoE::GAS
{
	/** One Player a Barbarian card struck, with what they lost. */
	struct FBarbarianLoss
	{
		ADoEPlayerState* Player = nullptr;
		DoE::Rules::FPlayerStock Loss;
	};

	/**
	 * Takes Penalty from every Player with the lowest Military on their Territory (DoE::Rules::FindBarbarianTargets),
	 * each part stopped at what they hold (DoE::Rules::BarbarianLoss). Returns who was struck and what they lost, in
	 * the order given. Server only.
	 */
	DYNASTYOFERAS_API TArray<FBarbarianLoss> ApplyBarbarianPenalty(TConstArrayView<ADoEPlayerState*> Players, const IDoEActionHost& Host,
		const DoE::Rules::FPlayerStock& Penalty);

	/** Adds every Player's Culture place points (DoE::Rules::EraEndVictoryPoints). Server only. */
	DYNASTYOFERAS_API void ApplyEraEndScoring(TConstArrayView<ADoEPlayerState*> Players, const IDoEActionHost& Host);

	/**
	 * Pays every Player what the tiles on their Territory produce (DoE::Rules::TerritoryProduction) and what their Era-end
	 * income Passives add (DoE::Rules::EraEndIncome). Server only.
	 */
	DYNASTYOFERAS_API void ApplyEraEndProduction(TConstArrayView<ADoEPlayerState*> Players, const IDoEActionHost& Host);

	/** Adds every Player's end-game points: end-game scoring Passives and leftover Gold (DoE::Rules::EndGameVictoryPoints). Server only. */
	DYNASTYOFERAS_API void ApplyEndGameScoring(TConstArrayView<ADoEPlayerState*> Players, const IDoEActionHost& Host);

	/**
	 * Every Player's final line once all scoring is applied, best place first and tied Players in the order given. The
	 * place is decided from the VictoryPoints attribute, ties broken by City Completions, then by Gold (DoE::Rules::FinalPlaces).
	 */
	DYNASTYOFERAS_API TArray<FDoEFinalResult> FinalResults(TConstArrayView<ADoEPlayerState*> Players);
}
