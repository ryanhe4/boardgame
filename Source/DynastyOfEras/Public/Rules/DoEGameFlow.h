#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "Rules/DoEActionDie.h"
#include "Rules/DoEEraSpec.h"

namespace DoE::Rules
{
	/**
	 * The Era, round and turn flow of one game (#6): who acts next, the Action Dice they hold and the
	 * Market they draw from. Players are numbered 0..NumPlayers-1. All randomness (play order, Action Die
	 * rolls, Market shuffles) comes from one stream seeded at Start, so a seed replays the same game.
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
		 * Starts a game: random play order, Ancient Era with its Market dealt, round 1, Action Dice rolled.
		 * Unset for a bad Player count, if Eras does not list the five Eras in order, or if an Era brings too
		 * few tiles to fill the Market.
		 */
		static TOptional<FGameFlow> Start(int32 NumPlayers, const TArray<FEraSpec>& Eras, int32 Seed);

		int32 NumPlayers() const { return PlayOrder.Num(); }
		/** Player indices in play order, fixed for the whole game. */
		const TArray<int32>& GetPlayOrder() const { return PlayOrder; }

		EEra GetEra() const { return Eras[EraIndex].Era; }
		/** 1 to RoundsPerEra. Once the game is over, the Era and round stay at the last ones played. */
		int32 GetRound() const { return RoundIndex + 1; }
		/** 1 or 2: each Player uses one Action Die per lap. */
		int32 GetLap() const { return TurnIndex / NumPlayers() + 1; }
		bool IsGameOver() const { return bGameOver; }

		/** The Player whose turn it is; INDEX_NONE once the game is over. */
		int32 GetActivePlayer() const;

		/** The value of Action Die 1 or 2 of a Player this round; unset for any other Player or die. */
		TOptional<int32> GetDieValue(int32 Player, int32 DieIndex) const;
		/** Whether Action Die 1 or 2 of a Player has paid for an action this round. */
		bool IsDieUsed(int32 Player, int32 DieIndex) const;

		/**
		 * The tile ids in Market Sector 1 to 6; empty for any other Sector and once the game is over. Each Era
		 * starts by dealing one more tile than there are Players into every Sector from its shuffled tiles; the
		 * Market is not refilled during the Era, and what is left is discarded when the Era ends.
		 */
		TConstArrayView<FName> GetMarketSector(int32 Sector) const;

		/**
		 * The Action Die the active Player spends when their turn times out: their lowest unused die, which the
		 * default action (Grow) uses. Unset once the game is over.
		 */
		TOptional<int32> GetTimeoutDie() const;

		/**
		 * Spends Action Die 1 or 2 of the active Player on their turn's action and passes the turn on. After the
		 * last turn of a round, the next round starts and every Player rolls again; after the last round of an
		 * Era, the next Era starts; after the last round of the last Era, the game is over. Returns false, changing
		 * nothing, off-turn, for a die other than 1 or 2, or for a die already used this round.
		 */
		bool UseDie(int32 Player, int32 DieIndex);

	private:
		/** One Player's Action Dice this round, indexed by die number - 1. */
		struct FPlayerActionDice
		{
			int32 Values[ActionDicePerPlayer] = {};
			bool bUsed[ActionDicePerPlayer] = {};
		};

		FGameFlow(const TArray<FEraSpec>& InEras, int32 Seed) : Eras(InEras), Random(Seed) {}

		static int32 TilesPerSector(int32 NumPlayers) { return NumPlayers + 1; }
		static bool IsValidDie(int32 DieIndex) { return DieIndex >= 1 && DieIndex <= ActionDicePerPlayer; }

		void DealMarket();
		void DiscardMarket();
		void RollActionDice();

		TArray<FEraSpec> Eras;
		FRandomStream Random;
		TArray<int32> PlayOrder;
		/** Indexed by Player. */
		TArray<FPlayerActionDice> ActionDice;
		TStaticArray<TArray<FName>, NumMarketSectors> Market;
		int32 EraIndex = 0;
		int32 RoundIndex = 0;
		/** Turns taken this round, 0 to ActionDicePerPlayer * NumPlayers - 1. */
		int32 TurnIndex = 0;
		bool bGameOver = false;
	};
}
