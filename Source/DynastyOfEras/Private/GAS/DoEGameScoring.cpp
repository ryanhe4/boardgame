#include "GAS/DoEGameScoring.h"

#include "AbilitySystemComponent.h"
#include "Data/DoETileDefinition.h"
#include "Game/DoEPlayerState.h"
#include "GAS/DoEActionEffects.h"
#include "GAS/DoEActionHost.h"
#include "Rules/DoEScoring.h"

using namespace DoE::Rules;

namespace
{
	TOptional<FTileSpec> LookUpTile(const IDoEActionHost& Host, FName TileId)
	{
		const UDoETileDefinition* Definition = Host.FindTileDefinition(TileId);
		return Definition ? Definition->ToTileSpec() : TOptional<FTileSpec>();
	}

	/** The Players that have a Territory, which are the ones that can score. */
	TArray<ADoEPlayerState*> ScoringPlayers(TConstArrayView<ADoEPlayerState*> Players)
	{
		return Players.FilterByPredicate([](const ADoEPlayerState* Player) { return Player && Player->GetTerritory(); });
	}

	void AddVictoryPoints(ADoEPlayerState& Player, int32 Points)
	{
		FPlayerStock Score;
		Score.VictoryPoints = Points;
		DoE::GAS::ApplyStockChange(*Player.GetAbilitySystemComponent(), Score);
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
		const TArray<int32> Points = EraEndVictoryPoints(Territories, [&Host](FName TileId) { return LookUpTile(Host, TileId); },
			Host.GetScoringRules());
		for (int32 Index = 0; Index < Scoring.Num(); ++Index)
		{
			AddVictoryPoints(*Scoring[Index], Points[Index]);
		}
	}

	void ApplyEndGameScoring(TConstArrayView<ADoEPlayerState*> Players, const IDoEActionHost& Host)
	{
		for (ADoEPlayerState* Player : ScoringPlayers(Players))
		{
			const FPlayerStock Stock = GetStock(*Player->GetAbilitySystemComponent());
			AddVictoryPoints(*Player, EndGameVictoryPoints(*Player->GetTerritory(), Stock.Resources,
				[&Host](FName TileId) { return LookUpTile(Host, TileId); }, Host.GetScoringRules()));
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
