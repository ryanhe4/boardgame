#include "Rules/DoEGameFlow.h"

#include "Algo/Count.h"
#include "Rules/DoEEconomy.h"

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

		/** Every copy of every entry, in the entries' order. */
		TArray<FName> ExpandTiles(const TArray<FMarketEntry>& Entries)
		{
			TArray<FName> Tiles;
			for (const FMarketEntry& Entry : Entries)
			{
				for (int32 Copy = 0; Copy < Entry.Count; ++Copy)
				{
					Tiles.Add(Entry.TileId);
				}
			}
			return Tiles;
		}
	}

	TOptional<FGameFlow> FGameFlow::Start(int32 NumPlayers, const TArray<FEraSpec>& Eras, int32 Seed, int32 PlayOrderTrackPlaces,
		const TArray<FName>& GreatPeople, const TArray<FWareSpec>& WareTypes)
	{
		if (NumPlayers < MinPlayers || NumPlayers > MaxPlayers || Eras.Num() != NumEras || PlayOrderTrackPlaces < 1)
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
			if (ExpandTiles(Eras[Index].MarketTiles).Num() < MarketSize
				|| ExpandTiles(Eras[Index].BlackMarketTiles).Num() < BlackMarketSize)
			{
				return {};
			}
		}

		FRandomStream Random(Seed);
		TArray<int32> StartStack;
		for (int32 Player = 0; Player < NumPlayers; ++Player)
		{
			StartStack.Add(Player);
		}
		Shuffle(StartStack, Random);

		FGameFlow Flow(Eras, Random, FPlayOrderTrack::Start(PlayOrderTrackPlaces, StartStack).GetValue());
		Flow.RoundOrder = Flow.Track.GetOrder();
		Flow.DealMarket();
		// The Storehouse draws from its own stream of the same seed, so stocking it shifts no Action Die roll or Market.
		constexpr uint32 StorehouseSalt = 0x53544F52; // "STOR"
		Flow.StorehouseRandom.Initialize(static_cast<int32>(HashCombineFast(GetTypeHash(Seed), StorehouseSalt)));
		for (const FWareSpec& WareType : WareTypes)
		{
			for (int32 Copy = 0; Copy < WareType.Count; ++Copy)
			{
				Flow.WarePile.Add({ WareType.Type, WareType.Number });
			}
		}
		Shuffle(Flow.WarePile, Flow.StorehouseRandom);
		for (const FName GreatPerson : GreatPeople)
		{
			Flow.GreatPersonPool.AddUnique(GreatPerson);
		}
		return Flow;
	}

	bool FGameFlow::AdvanceOnPlayOrderTrack(int32 Player, bool bKeepOnTop)
	{
		if (bGameOver || Player < 0 || Player >= NumPlayers())
		{
			return false;
		}
		return bKeepOnTop ? Track.AdvanceAndKeepOnTop(Player) : Track.Advance(Player);
	}

	int32 FGameFlow::GetActivePlayer() const
	{
		if (bGameOver)
		{
			return INDEX_NONE;
		}
		return BonusLap.IsActive() ? BonusLap.ActivePlayer() : PlayerAtTurn(TurnIndex);
	}

	int32 FGameFlow::PlayerAtTurn(int32 Turn) const
	{
		return RoundOrder[Turn % NumPlayers()];
	}

	bool FGameFlow::JoinBonusLap(int32 Player)
	{
		if (bGameOver || BonusLap.IsActive() || Player < 0 || Player >= NumPlayers() || BonusLap.Players.Contains(Player))
		{
			return false;
		}
		BonusLap.Players.Add(Player);
		return true;
	}

	TOptional<int32> FGameFlow::RollBonusLapDie()
	{
		return BonusLap.RollDie(Random);
	}

	TArray<FActionDiceRoll> FGameFlow::RollActionDice()
	{
		TArray<FActionDiceRoll> Roll;
		if (bGameOver || bRoundRolled)
		{
			return Roll;
		}
		bRoundRolled = true;
		// Every Player rolls at once; Player order only fixes how the stream is consumed.
		Roll.SetNum(NumPlayers());
		for (FActionDiceRoll& PlayerRoll : Roll)
		{
			for (int32& Value : PlayerRoll)
			{
				Value = Random.RandRange(ActionDieMin, ActionDieMax);
			}
		}
		// The Storehouse gains a Ware once an Era, when its first Round is rolled.
		if (RoundIndex == 0)
		{
			PlaceStorehouseWare();
		}
		return Roll;
	}

	TOptional<ETurnEnd> FGameFlow::EndTurn(int32 Player, const FUsedActionDice& UsedDice)
	{
		if (bGameOver || !bRoundRolled || Player != GetActivePlayer() || !PendingActions.IsEmpty() || !GreatPersonChoices.IsEmpty()
			|| TechnologyChoices > 0)
		{
			return {};
		}

		if (BonusLap.IsActive())
		{
			if (!BonusLap.CanEndTurn(UsedDice))
			{
				return {};
			}
			return BonusLap.NextTurn() ? ETurnEnd::NextTurn : EndRound();
		}

		// One Action Die per turn: by the end of Lap N the Player has spent N Action Dice.
		if (UsedDice.NumUsed() != GetLap())
		{
			return {};
		}
		if (TurnIndex + 1 < ActionDicePerPlayer * NumPlayers())
		{
			++TurnIndex;
			return ETurnEnd::NextTurn;
		}
		return BonusLap.Start(GetRoundOrder()) ? ETurnEnd::BonusLap : EndRound();
	}

	TConstArrayView<FPendingAction> FGameFlow::GetPendingActions(int32 Player) const
	{
		return !bGameOver && Player == GetActivePlayer() ? TConstArrayView<FPendingAction>(PendingActions) : TConstArrayView<FPendingAction>();
	}

	bool FGameFlow::GrantPendingAction(int32 Player, const FPendingAction& Action)
	{
		if (bGameOver || Player != GetActivePlayer())
		{
			return false;
		}
		PendingActions.Add(Action);
		return true;
	}

	int32 FGameFlow::CountPendingActions(int32 Player, EPendingActionKind Kind) const
	{
		return Algo::CountIf(GetPendingActions(Player), [Kind](const FPendingAction& Action) { return Action.Kind == Kind; });
	}

	bool FGameFlow::SpendPendingAction(int32 Player, EPendingActionKind Kind)
	{
		if (CountPendingActions(Player, Kind) <= 0)
		{
			return false;
		}
		PendingActions.RemoveAt(PendingActions.IndexOfByPredicate([Kind](const FPendingAction& Action) { return Action.Kind == Kind; }));
		return true;
	}

	bool FGameFlow::DropFirstPendingAction(int32 Player)
	{
		if (GetPendingActions(Player).IsEmpty())
		{
			return false;
		}
		PendingActions.RemoveAt(0);
		return true;
	}

	bool FGameFlow::ResolvePendingAction(int32 Player, int32 Index)
	{
		if (!GetPendingActions(Player).IsValidIndex(Index))
		{
			return false;
		}
		PendingActions.RemoveAt(Index);
		return true;
	}

	int32 FGameFlow::GetFreeActions(int32 Player) const
	{
		return CountPendingActions(Player, EPendingActionKind::FreeAction);
	}

	bool FGameFlow::GrantFreeActions(int32 Player, int32 Count)
	{
		if (bGameOver || Count < 0 || Player != GetActivePlayer())
		{
			return false;
		}
		for (int32 Granted = 0; Granted < Count; ++Granted)
		{
			PendingActions.Add({ EPendingActionKind::FreeAction });
		}
		return true;
	}

	bool FGameFlow::SpendFreeAction(int32 Player)
	{
		return SpendPendingAction(Player, EPendingActionKind::FreeAction);
	}

	TArray<FName> FGameFlow::EarnGreatPeople(int32 Player, int32 Count, FRandomStream& InRandom)
	{
		TArray<FName> Earned;
		if (bGameOver || Player != GetActivePlayer())
		{
			return Earned;
		}
		for (int32 Draw = 0; Draw < Count && !GreatPersonPool.IsEmpty(); ++Draw)
		{
			// RemoveAt keeps the pool's order, so the stream alone decides who is drawn.
			const int32 Index = InRandom.RandRange(0, GreatPersonPool.Num() - 1);
			Earned.Add(GreatPersonPool[Index]);
			GreatPersonPool.RemoveAt(Index);
		}
		GreatPersonChoices.Append(Earned);
		return Earned;
	}

	TConstArrayView<FName> FGameFlow::GetGreatPersonChoices(int32 Player) const
	{
		return !bGameOver && Player == GetActivePlayer() ? TConstArrayView<FName>(GreatPersonChoices) : TConstArrayView<FName>();
	}

	TOptional<FName> FGameFlow::ResolveGreatPersonChoice(int32 Player)
	{
		if (GetGreatPersonChoices(Player).IsEmpty())
		{
			return {};
		}
		const FName GreatPerson = GreatPersonChoices[0];
		GreatPersonChoices.RemoveAt(0);
		return GreatPerson;
	}

	int32 FGameFlow::GetTechnologyChoices(int32 Player) const
	{
		return !bGameOver && Player == GetActivePlayer() ? TechnologyChoices : 0;
	}

	bool FGameFlow::GrantTechnologyChoices(int32 Player, int32 Count)
	{
		if (bGameOver || Player != GetActivePlayer() || Count < 0)
		{
			return false;
		}
		TechnologyChoices += Count;
		return true;
	}

	bool FGameFlow::ResolveTechnologyChoice(int32 Player)
	{
		if (GetTechnologyChoices(Player) <= 0)
		{
			return false;
		}
		--TechnologyChoices;
		return true;
	}

	void FGameFlow::DropTechnologyChoices(int32 Player)
	{
		if (GetTechnologyChoices(Player) > 0)
		{
			TechnologyChoices = 0;
		}
	}

	ETurnEnd FGameFlow::EndRound()
	{
		TurnIndex = 0;
		BonusLap = {};
		bRoundRolled = false;
		PurchasedThisRound.Reset();
		if (++RoundIndex < RoundsPerEra)
		{
			RoundOrder = Track.GetOrder();
			return ETurnEnd::NextRound;
		}
		RoundIndex = 0;
		// The Era's placed Sector is shown until the Era ends.
		StorehousePlacedSector = 0;
		StorehousePlacedBy = INDEX_NONE;
		if (++EraIndex < NumEras)
		{
			RoundOrder = Track.GetOrder();
			DealMarket();
			return ETurnEnd::NextEra;
		}
		EraIndex = NumEras - 1;
		RoundIndex = RoundsPerEra - 1;
		bGameOver = true;
		DiscardMarket();
		return ETurnEnd::GameOver;
	}

	TConstArrayView<FName> FGameFlow::GetMarketSector(int32 Sector) const
	{
		if (Sector < 1 || Sector > NumMarketSectors)
		{
			return {};
		}
		return Market[Sector - 1];
	}

	TConstArrayView<FWare> FGameFlow::GetStorehouseSector(int32 Sector) const
	{
		if (!IsStorehouseSector(Sector))
		{
			return {};
		}
		return Storehouse[Sector - 1];
	}

	TArray<FWare> FGameFlow::TakeStorehouseSector(int32 Sector)
	{
		if (bGameOver || !IsStorehouseSector(Sector))
		{
			return {};
		}
		return MoveTemp(Storehouse[Sector - 1]);
	}

	void FGameFlow::PlaceStorehouseWare()
	{
		if (WarePile.IsEmpty())
		{
			return;
		}
		// The Sector is rolled first, then the Ware drawn: a fixed order, so a seed replays the same Storehouse.
		// The Era's first Round's first Player rolls, in their name.
		StorehousePlacedBy = RoundOrder[0];
		StorehousePlacedSector = StorehouseRandom.RandRange(1, NumStorehouseSectors);
		Storehouse[StorehousePlacedSector - 1].Add(WarePile.Pop());
	}

	bool FGameFlow::TakeMarketTile(int32 Sector, FName TileId)
	{
		if (bGameOver || Sector < 1 || Sector > NumMarketSectors)
		{
			return false;
		}
		return Market[Sector - 1].RemoveSingle(TileId) == 1;
	}

	bool FGameFlow::Purchase(int32 Player, FName TileId)
	{
		if (bGameOver || Player != GetActivePlayer() || HasPurchasedThisRound(Player) || BlackMarket.RemoveSingle(TileId) != 1)
		{
			return false;
		}
		PurchasedThisRound.Add(Player);
		return true;
	}

	TOptional<int32> FGameFlow::GetTimeoutDie(const FUsedActionDice& UsedDice) const
	{
		if (bGameOver)
		{
			return {};
		}
		if (BonusLap.IsActive())
		{
			return BonusLap.GetTimeoutDie(UsedDice);
		}
		// Mid-turn in Lap N, the Player has spent the N - 1 Action Dice of their earlier turns this Round.
		if (UsedDice.NumUsed() != GetLap() - 1)
		{
			return {};
		}
		return UsedDice.FirstUnused();
	}

	bool FGameFlow::FBonusLap::Start(TConstArrayView<int32> RoundOrder)
	{
		if (Players.IsEmpty())
		{
			return false;
		}
		TArray<int32> Ordered;
		for (const int32 Player : RoundOrder)
		{
			if (Players.Contains(Player))
			{
				Ordered.Add(Player);
			}
		}
		Players = MoveTemp(Ordered);
		TurnIndex = 0;
		return true;
	}

	TOptional<int32> FGameFlow::FBonusLap::RollDie(FRandomStream& Random)
	{
		if (!IsActive() || bDieRolled)
		{
			return {};
		}
		bDieRolled = true;
		return Random.RandRange(ActionDieMin, ActionDieMax);
	}

	bool FGameFlow::FBonusLap::CanEndTurn(const FUsedActionDice& UsedDice) const
	{
		return bDieRolled && UsedDice.NumUsed() == ActionDicePerPlayer;
	}

	bool FGameFlow::FBonusLap::NextTurn()
	{
		bDieRolled = false;
		return ++TurnIndex < Players.Num();
	}

	TOptional<int32> FGameFlow::FBonusLap::GetTimeoutDie(const FUsedActionDice& UsedDice) const
	{
		if (!bDieRolled || UsedDice.IsUsed(1) || !UsedDice.IsUsed(2))
		{
			return {};
		}
		return 1;
	}

	void FGameFlow::DealMarket()
	{
		TArray<FName> Pool = ExpandTiles(Eras[EraIndex].MarketTiles);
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

		// The Black Market is dealt right after the Market, from the same stream; Start guarantees its list fills it.
		TArray<FName> BlackMarketPool = ExpandTiles(Eras[EraIndex].BlackMarketTiles);
		Shuffle(BlackMarketPool, Random);
		BlackMarket = TArray<FName>(BlackMarketPool.GetData(), BlackMarketSize);
	}

	void FGameFlow::DiscardMarket()
	{
		for (TArray<FName>& Sector : Market)
		{
			Sector.Reset();
		}
		BlackMarket.Reset();
	}
}
