#include "GAS/DoEGameScoring.h"

#include "AbilitySystemComponent.h"
#include "Game/DoEPlayerState.h"
#include "GAS/DoEActionEffects.h"
#include "GAS/DoEActionHost.h"
#include "Rules/DoEBarbarians.h"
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

	void AddVictoryPoints(ADoEPlayerState& Player, EDoEVictoryPointSource Source, int32 VictoryPoints)
	{
		FPlayerStock Gain;
		Gain.VictoryPoints = VictoryPoints;
		DoE::GAS::ApplyStockChange(*Player.GetAbilitySystemComponent(), Gain);
		Player.RecordVictoryPoints(Source, VictoryPoints);
	}
}

namespace DoE::GAS
{
	TArray<FBarbarianLoss> ApplyBarbarianPenalty(TConstArrayView<ADoEPlayerState*> Players, const IDoEActionHost& Host,
		const FPlayerStock& Penalty)
	{
		const TArray<ADoEPlayerState*> Scoring = ScoringPlayers(Players);
		TArray<int32> Military;
		for (const ADoEPlayerState* Player : Scoring)
		{
			Military.Add(TerritoryMilitary(*Player->GetTerritory(), [&Host](FName TileId) { return Host.FindTileSpec(TileId); },
				Player->GetRuleModifiers()));
		}
		TArray<FBarbarianLoss> Struck;
		for (const int32 Index : FindBarbarianTargets(Military))
		{
			ADoEPlayerState* Player = Scoring[Index];
			UAbilitySystemComponent& Asc = *Player->GetAbilitySystemComponent();
			const FPlayerStock Loss = BarbarianLoss(Penalty, GetStock(Asc));
			ApplyStockChange(Asc, Loss, -1);
			Player->RecordVictoryPoints(EDoEVictoryPointSource::Barbarians, -Loss.VictoryPoints);
			Struck.Add({ Player, Loss });
		}
		return Struck;
	}

	void ApplyEraEndScoring(TConstArrayView<ADoEPlayerState*> Players, const IDoEActionHost& Host)
	{
		const TArray<ADoEPlayerState*> Scoring = ScoringPlayers(Players);
		TArray<const FTerritory*> Territories;
		TArray<FRuleModifiers> Modifiers;
		for (const ADoEPlayerState* Player : Scoring)
		{
			Territories.Add(Player->GetTerritory());
			// Learned Technologies may add Culture per tile.
			Modifiers.Add(Player->GetRuleModifiers());
		}
		const TArray<int32> VictoryPoints = EraEndVictoryPoints(Territories, [&Host](FName TileId) { return Host.FindTileSpec(TileId); },
			Host.GetScoringRules(), Modifiers);
		for (int32 Index = 0; Index < Scoring.Num(); ++Index)
		{
			AddVictoryPoints(*Scoring[Index], EDoEVictoryPointSource::EraEnd, VictoryPoints[Index]);
		}
	}

	void ApplyEraEndProduction(TConstArrayView<ADoEPlayerState*> Players, const IDoEActionHost& Host)
	{
		for (ADoEPlayerState* Player : ScoringPlayers(Players))
		{
			const auto Lookup = [&Host](FName TileId) { return Host.FindTileSpec(TileId); };
			FPlayerStock Gain = EraEndIncome(*Player->GetTerritory(), Lookup);
			// A learned Technology's extra Production comes with the Player's rule modifiers.
			Gain.Resources += TerritoryProduction(*Player->GetTerritory(), Lookup, Player->GetRuleModifiers());
			DoE::GAS::ApplyStockChange(*Player->GetAbilitySystemComponent(), Gain);
		}
	}

	void ApplyEndGameScoring(TConstArrayView<ADoEPlayerState*> Players, const IDoEActionHost& Host)
	{
		for (ADoEPlayerState* Player : ScoringPlayers(Players))
		{
			const FPlayerStock Stock = GetStock(*Player->GetAbilitySystemComponent());
			AddVictoryPoints(*Player, EDoEVictoryPointSource::EndGame, EndGameVictoryPoints(*Player->GetTerritory(), Stock.Resources.Gold,
				[&Host](FName TileId) { return Host.FindTileSpec(TileId); }, Host.GetScoringRules(),
				FSoldTally{ Player->GetSoldWareKinds().Num(), Player->GetSoldWares() }));
		}
	}

	TArray<FDoEFinalResult> FinalResults(TConstArrayView<ADoEPlayerState*> Players)
	{
		const TArray<ADoEPlayerState*> Scoring = ScoringPlayers(Players);
		TArray<FFinalStanding> Standings;
		for (const ADoEPlayerState* Player : Scoring)
		{
			const FPlayerStock Stock = GetStock(*Player->GetAbilitySystemComponent());
			Standings.Add(FFinalStanding{ Stock.VictoryPoints, CountCityCompletions(*Player->GetTerritory()), Stock.Resources.Gold });
		}
		const TArray<int32> Places = FinalPlaces(Standings);
		TArray<FDoEFinalResult> Results;
		for (int32 Index = 0; Index < Scoring.Num(); ++Index)
		{
			FDoEFinalResult& Result = Results.AddDefaulted_GetRef();
			Result.Player = Scoring[Index];
			Result.PlayerName = Scoring[Index]->GetPlayerName();
			Result.Place = Places[Index];
			Result.VictoryPoints = Standings[Index].VictoryPoints;
			Result.Breakdown = Scoring[Index]->GetVictoryPointBreakdown();
			Result.CityCompletions = Standings[Index].CityCompletions;
			Result.Gold = Standings[Index].Gold;
		}
		Results.StableSort([](const FDoEFinalResult& A, const FDoEFinalResult& B) { return A.Place < B.Place; });
		return Results;
	}
}
