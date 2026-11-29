#include "Rules/DoEGameFlow.h"

namespace DoE::Rules
{
	namespace
	{
		/** Fisher-Yates over the seeded stream, so a seed always gives the same order. */
		template <typename T>
		void Shuffle(TArray<T>& Items, FRandomStream& Random)
		{
			for (int32 Last = Items.Num() - 1; Last > 0; --Last)
			{
				Items.Swap(Last, Random.RandRange(0, Last));
			}
		}
	}

	TOptional<FGameFlow> FGameFlow::Start(int32 NumPlayers, const TArray<FEraSpec>& Eras, int32 Seed)
	{
		if (NumPlayers < MinPlayers || NumPlayers > MaxPlayers || Eras.Num() != NumEras)
		{
			return {};
		}
		const int32 MarketSize = NumMarketSectors * TilesPerSector(NumPlayers);
		for (int32 Index = 0; Index < NumEras; ++Index)
		{
			if (Eras[Index].Era != static_cast<EEra>(Index))
			{
				return {};
			}
			int32 PoolSize = 0;
			for (const FMarketEntry& Entry : Eras[Index].MarketTiles)
			{
				PoolSize += Entry.Count;
			}
			if (PoolSize < MarketSize)
			{
				return {};
			}
		}

		FGameFlow Flow(Eras, Seed);
		for (int32 Player = 0; Player < NumPlayers; ++Player)
		{
			Flow.PlayOrder.Add(Player);
		}
		Shuffle(Flow.PlayOrder, Flow.Random);
		Flow.ActionDice.SetNum(NumPlayers);
		Flow.DealMarket();
		Flow.RollActionDice();
		return Flow;
	}

	int32 FGameFlow::GetActivePlayer() const
	{
		if (bGameOver)
		{
			return INDEX_NONE;
		}
		// The start Player moves one place along the play order each Era.
		return PlayOrder[(EraIndex + TurnIndex) % NumPlayers()];
	}

	TOptional<int32> FGameFlow::GetDieValue(int32 Player, int32 DieIndex) const
	{
		if (!ActionDice.IsValidIndex(Player) || !IsValidDie(DieIndex))
		{
			return {};
		}
		return ActionDice[Player].Values[DieIndex - 1];
	}

	bool FGameFlow::IsDieUsed(int32 Player, int32 DieIndex) const
	{
		return ActionDice.IsValidIndex(Player) && IsValidDie(DieIndex) && ActionDice[Player].bUsed[DieIndex - 1];
	}

	bool FGameFlow::UseDie(int32 Player, int32 DieIndex)
	{
		// The active Player is always a valid index, or INDEX_NONE once the game is over.
		if (Player == INDEX_NONE || Player != GetActivePlayer() || !IsValidDie(DieIndex) || IsDieUsed(Player, DieIndex))
		{
			return false;
		}
		ActionDice[Player].bUsed[DieIndex - 1] = true;

		if (++TurnIndex < ActionDicePerPlayer * NumPlayers())
		{
			return true;
		}
		TurnIndex = 0;
		if (++RoundIndex == RoundsPerEra)
		{
			RoundIndex = 0;
			if (++EraIndex == NumEras)
			{
				EraIndex = NumEras - 1;
				RoundIndex = RoundsPerEra - 1;
				bGameOver = true;
				DiscardMarket();
				return true;
			}
			DealMarket();
		}
		RollActionDice();
		return true;
	}

	TConstArrayView<FName> FGameFlow::GetMarketSector(int32 Sector) const
	{
		if (Sector < 1 || Sector > NumMarketSectors)
		{
			return {};
		}
		return Market[Sector - 1];
	}

	TOptional<int32> FGameFlow::GetTimeoutDie() const
	{
		const int32 Player = GetActivePlayer();
		for (int32 Die = 1; Player != INDEX_NONE && Die <= ActionDicePerPlayer; ++Die)
		{
			if (!IsDieUsed(Player, Die))
			{
				return Die;
			}
		}
		// The active Player always holds an unused die: one is spent per lap, one lap per die.
		return {};
	}

	void FGameFlow::DealMarket()
	{
		TArray<FName> Pool;
		for (const FMarketEntry& Entry : Eras[EraIndex].MarketTiles)
		{
			for (int32 Copy = 0; Copy < Entry.Count; ++Copy)
			{
				Pool.Add(Entry.TileId);
			}
		}
		Shuffle(Pool, Random);

		// Whatever the previous Era left in the Market is discarded; so are the tiles not dealt now.
		// Start guarantees the pool fills every Sector.
		DiscardMarket();
		int32 Next = 0;
		for (TArray<FName>& Sector : Market)
		{
			for (int32 Tile = 0; Tile < TilesPerSector(NumPlayers()); ++Tile)
			{
				Sector.Add(Pool[Next++]);
			}
		}
	}

	void FGameFlow::DiscardMarket()
	{
		for (TArray<FName>& Sector : Market)
		{
			Sector.Reset();
		}
	}

	void FGameFlow::RollActionDice()
	{
		// Every Player rolls at once; Player order only fixes how the stream is consumed.
		for (FPlayerActionDice& PlayerDice : ActionDice)
		{
			for (int32 Die = 0; Die < ActionDicePerPlayer; ++Die)
			{
				PlayerDice.Values[Die] = Random.RandRange(ActionDieMin, ActionDieMax);
				PlayerDice.bUsed[Die] = false;
			}
		}
	}
}
