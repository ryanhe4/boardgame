#include "GAS/DoEGameScoring.h"

#include "AbilitySystemComponent.h"
#include "Game/DoEPlayerState.h"
#include "GAS/DoEActionEffects.h"
#include "GAS/DoEActionHost.h"
#include "Rules/DoEEconomy.h"
#include "Rules/DoEScoring.h"

using namespace DoE::Rules;

namespace
{
	/** The Players that have a Territory, which are the ones that can score. */
	TArray<ADoEPlayerState*> ScoringPlayers(TConstArrayView<ADoEPlayerState*> Players)
	{
		return Players.FilterByPredicate([](const ADoEPlayerState* Player) { return Player && Player->GetTerritory(); });
	}

	void AddVictoryPoints(ADoEPlayerState& Player, int32 VictoryPoints)
	{
		FPlayerStock Gain;
		Gain.VictoryPoints = VictoryPoints;
		DoE::GAS::ApplyStockChange(*Player.GetAbilitySystemComponent(), Gain);
	}
}

namespace DoE::GAS
{
	void ApplyEraEndScoring(TConstArrayView<ADoEPlayerState*> Players, const IDoEActionHost& Host)
	{
		const TArray<ADoEPlayerState*> Scoring = ScoringPlayers(Players);
		TArray<const FTerritory*> Territories;
		for (const ADoEPlayerState* Player : Scoring)
		{
			Territories.Add(Player->GetTerritory());
		}
		const TArray<int32> VictoryPoints = EraEndVictoryPoints(Territories, [&Host](FName TileId) { return Host.FindTileSpec(TileId); },
			Host.GetScoringRules());
		for (int32 Index = 0; Index < Scoring.Num(); ++Index)
		{
			AddVictoryPoints(*Scoring[Index], VictoryPoints[Index]);
		}
	}

	void ApplyEraEndProduction(TConstArrayView<ADoEPlayerState*> Players, const IDoEActionHost& Host)
	{
		for (ADoEPlayerState* Player : ScoringPlayers(Players))
		{
			FPlayerStock Production;
			// A learned Technology's extra Production comes with the Player's rule modifiers.
			Production.Resources = TerritoryProduction(*Player->GetTerritory(), [&Host](FName TileId) { return Host.FindTileSpec(TileId); },
				Player->GetRuleModifiers());
			DoE::GAS::ApplyStockChange(*Player->GetAbilitySystemComponent(), Production);
		}
	}

	void ApplyEndGameScoring(TConstArrayView<ADoEPlayerState*> Players, const IDoEActionHost& Host)
	{
		for (ADoEPlayerState* Player : ScoringPlayers(Players))
		{
			const FPlayerStock Stock = GetStock(*Player->GetAbilitySystemComponent());
			AddVictoryPoints(*Player, EndGameVictoryPoints(*Player->GetTerritory(), Stock.Resources,
				[&Host](FName TileId) { return Host.FindTileSpec(TileId); }, Host.GetScoringRules()));
		}
	}

	TArray<ADoEPlayerState*> FindWinners(TConstArrayView<ADoEPlayerState*> Players)
	{
		const TArray<ADoEPlayerState*> Scoring = ScoringPlayers(Players);
		TArray<FFinalStanding> Standings;
		for (const ADoEPlayerState* Player : Scoring)
		{
			const FPlayerStock Stock = GetStock(*Player->GetAbilitySystemComponent());
			Standings.Add(FFinalStanding{ Stock.VictoryPoints, CountCityCompletions(*Player->GetTerritory()), Stock.Resources.Gold });
		}
		TArray<ADoEPlayerState*> Winners;
		for (const int32 Index : DoE::Rules::FindWinners(Standings))
		{
			Winners.Add(Scoring[Index]);
		}
		return Winners;
	}
}
