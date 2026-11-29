#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "Rules/DoEActionDie.h"
#include "Rules/DoEEraSpec.h"

namespace DoE::Rules
{
	/** What ending a turn led to. Each later value also implies the earlier ones: a new Era starts a new Round. */
	enum class ETurnEnd : uint8
	{
		/** The next Player in play order takes a turn in the same Round. */
		NextTurn,
		/** A new Round of the same Era starts: roll the Action Dice and free them. */
		NextRound,
		/** A new Era starts with a freshly dealt Market, then its first Round. */
		NextEra,
		/** The last Round of the last Era is over. */
		GameOver,
	};

	/**
	 * The Era, Round and turn flow of one game (#6): who acts next and the Market they draw from.
	 * Players are numbered 0..NumPlayers-1. All randomness (play order, Action Die rolls, Market shuffles)
	 * comes from one stream seeded at Start, so a seed replays the same game.
	 *
	 * Action Die values and which Action Dice are used live only in the GAS layer (ADR-0004): this flow rolls
	 * values for it to store and takes the Used state as input; it keeps no copy of either.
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
		 * Starts a game: random play order, Ancient Era with its Market dealt, Round 1. Unset for a bad Player
		 * count, if Eras does not list the five Eras in order, or if an Era brings too few tiles to fill the Market.
		 */
		static TOptional<FGameFlow> Start(int32 NumPlayers, const TArray<FEraSpec>& Eras, int32 Seed);

		int32 NumPlayers() const { return PlayOrder.Num(); }
		/** Player indices in play order, fixed for the whole game. */
		const TArray<int32>& GetPlayOrder() const { return PlayOrder; }

		EEra GetEra() const { return Eras[EraIndex].Era; }
		/** 1 to RoundsPerEra. Once the game is over, the Era and Round stay at the last ones played. */
		int32 GetRound() const { return RoundIndex + 1; }
		/** 1 or 2: each Player spends one Action Die per Lap. */
		int32 GetLap() const { return TurnIndex / NumPlayers() + 1; }
		bool IsGameOver() const { return bGameOver; }

		/** The Player whose turn it is; INDEX_NONE once the game is over. */
		int32 GetActivePlayer() const;

		/**
		 * Rolls both Action Dice of every Player, indexed by Player, from the seeded stream, for the GAS layer to
		 * store. Each Round is rolled exactly once, before its first turn can end: a second call in the same Round,
		 * or a call once the game is over, returns empty and leaves the stream untouched, so a seed always replays
		 * the same game.
		 */
		TArray<FActionDiceRoll> RollActionDice();

		/**
		 * The tile ids in Market Sector 1 to 6; empty for any other Sector and once the game is over. Each Era
		 * starts by dealing one more tile than there are Players into every Sector from its shuffled tiles; the
		 * Market is not refilled during the Era, and what is left is discarded when the Era ends.
		 */
		TConstArrayView<FName> GetMarketSector(int32 Sector) const;

		/**
		 * Removes one copy of TileId from Market Sector 1 to 6, for an Acquire the action rules allowed.
		 * Returns false, changing nothing, if the Sector does not hold that tile or the game is over.
		 */
		bool TakeMarketTile(int32 Sector, FName TileId);

		/**
		 * The Action Die the active Player spends when their turn times out, given which of their Action Dice are
		 * used: the lowest unused one, which the default action (Grow) uses. A timed-out turn spends one Action Die
		 * like any other turn. Unset unless UsedDice shows one fewer Action Die used than the current Lap, or once
		 * the game is over.
		 */
		TOptional<int32> GetTimeoutDie(const FUsedActionDice& UsedDice) const;

		/**
		 * Ends the active Player's turn and passes it on. Every turn spends exactly one Action Die, so UsedDice
		 * (the Player's Used state from the GAS layer) must show one Action Die used in Lap 1 and both in Lap 2.
		 * Unset, changing nothing, for any other Player, any other Used state, before the Round is rolled, or once
		 * the game is over.
		 */
		TOptional<ETurnEnd> EndTurn(int32 Player, const FUsedActionDice& UsedDice);

	private:
		FGameFlow(const TArray<FEraSpec>& InEras, int32 Seed) : Eras(InEras), Random(Seed) {}

		static int32 TilesPerSector(int32 NumPlayers) { return NumPlayers + 1; }

		void DealMarket();
		void DiscardMarket();

		TArray<FEraSpec> Eras;
		FRandomStream Random;
		TArray<int32> PlayOrder;
		TStaticArray<TArray<FName>, NumMarketSectors> Market;
		int32 EraIndex = 0;
		int32 RoundIndex = 0;
		/** Turns taken this Round, 0 to ActionDicePerPlayer * NumPlayers - 1. */
		int32 TurnIndex = 0;
		/** Whether this Round's Action Dice have been rolled. */
		bool bRoundRolled = false;
		bool bGameOver = false;
	};
}
