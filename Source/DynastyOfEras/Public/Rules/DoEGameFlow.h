#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "Rules/DoEEraSpec.h"

namespace DoE::Rules
{
	/**
	 * The Era, round and turn flow of one game (#6): who acts next, the Action Dice they hold and the
	 * Market they draw from. Players are seats 0..NumPlayers-1. All randomness (play order, dice,
	 * Market shuffles) comes from one stream seeded at Start, so a seed replays the same game.
	 */
	class DYNASTYOFERAS_API FGameFlow
	{
	public:
		static constexpr int32 NumEras = 5;
		static constexpr int32 RoundsPerEra = 3;
		/** Market Sectors are numbered 1 to 6, like the Action Die faces. */
		static constexpr int32 NumMarketSectors = 6;
		static constexpr int32 MinPlayers = 2;
		static constexpr int32 MaxPlayers = 4;

		/**
		 * Starts a game: random play order, Ancient Era with its Market dealt, round 1, dice rolled. Unset for a bad
		 * Player count, unless Eras lists the five Eras in order, or if an Era brings too few tiles to fill the Market.
		 */
		static TOptional<FGameFlow> Start(int32 NumPlayers, const TArray<FEraSpec>& Eras, int32 Seed);

		int32 NumPlayers() const { return PlayOrder.Num(); }
		/** Seats in play order, fixed for the whole game. */
		const TArray<int32>& GetPlayOrder() const { return PlayOrder; }

		EEra GetEra() const { return Eras[EraIndex].Era; }
		/** 1 to RoundsPerEra. Once the game is over, the Era and round stay at the last ones played. */
		int32 GetRound() const { return RoundIndex + 1; }
		/** 1 or 2: each Player uses one Action Die per lap. */
		int32 GetLap() const { return TurnIndex / NumPlayers() + 1; }
		bool IsGameOver() const { return bGameOver; }

		/** The seat whose turn it is; INDEX_NONE once the game is over. */
		int32 GetActiveSeat() const;

		/** The value of Action Die 1 or 2 of a seat this round; unset for any other seat or die. */
		TOptional<int32> GetDieValue(int32 Seat, int32 DieIndex) const;
		/** Whether Action Die 1 or 2 of a seat has paid for an action this round. */
		bool IsDieUsed(int32 Seat, int32 DieIndex) const;

		/**
		 * The tile ids in Market Sector 1 to 6; empty for any other Sector and once the game is over. Each Era
		 * starts by dealing one more tile than there are Players into every Sector from its shuffled tiles; the
		 * Market is not refilled during the Era, and what is left is discarded when the Era ends.
		 */
		TConstArrayView<FName> GetMarketSector(int32 Sector) const;

		/**
		 * The Action Die the active seat spends when its turn times out: its lowest unused die, which the
		 * default action (Grow) uses. Unset once the game is over.
		 */
		TOptional<int32> GetTimeoutDie() const;

		/**
		 * Spends Action Die 1 or 2 of the active seat on its turn's action and passes the turn on. After the
		 * last turn of a round, the next round starts and every Player rolls again; after the last round of an
		 * Era, the next Era starts; after the last round of the last Era, the game is over. Returns false, changing
		 * nothing, off-turn, for a die other than 1 or 2, or for a die already used this round.
		 */
		bool UseDie(int32 Seat, int32 DieIndex);

	private:
		struct FActionDice
		{
			int32 Values[2] = { 0, 0 };
			bool bUsed[2] = { false, false };
		};

		FGameFlow(const TArray<FEraSpec>& InEras, int32 Seed) : Eras(InEras), Random(Seed) {}

		int32 TilesPerSector() const { return NumPlayers() + 1; }
		void DealMarket();
		void RollDice();
		const FActionDice* FindDice(int32 Seat, int32 DieIndex) const;

		TArray<FEraSpec> Eras;
		FRandomStream Random;
		TArray<int32> PlayOrder;
		TArray<FActionDice> Dice;
		TStaticArray<TArray<FName>, NumMarketSectors> Market;
		int32 EraIndex = 0;
		int32 RoundIndex = 0;
		/** Turns taken this round, 0 to 2 * NumPlayers - 1. */
		int32 TurnIndex = 0;
		bool bGameOver = false;
	};
}
