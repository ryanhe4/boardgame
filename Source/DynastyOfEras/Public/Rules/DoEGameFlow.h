#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "Rules/DoEActionDie.h"
#include "Rules/DoEEraSpec.h"
#include "Rules/DoEPlayOrderTrack.h"
#include "Rules/DoETileSpec.h"
#include "Rules/DoEWares.h"

namespace DoE::Rules
{
	/** What ending a turn led to. Each value from NextRound on also implies the earlier ones: a new Era starts a new Round. */
	enum class ETurnEnd : uint8
	{
		/** The next Player in play order takes a turn in the same Round; during a Bonus Lap, the next Player who joined it. */
		NextTurn,
		/** The Round's two Laps are over and its Bonus Lap starts with the first Player in play order who joined it. */
		BonusLap,
		/** A new Round of the same Era starts: roll the Action Dice and free them. */
		NextRound,
		/** A new Era starts with a freshly dealt Market, then its first Round. */
		NextEra,
		/** The last Round of the last Era is over. */
		GameOver,
	};

	/** The kinds of action a Build Effect leaves waiting in the active Player's turn (ADR-0010). A closed list. */
	enum class EPendingActionKind : uint8
	{
		/** An action of any kind, with any die value the Player picks. */
		FreeAction,
		/** A Build from the Holding Area that skips only the Tile Value condition, with a Tile Value the Player picks. */
		LimitedBuild,
		/** A Sell of every Ware of one kind the Player picks, whatever its number, without an Action Die (GLOSSARY: Sell). */
		LimitedSell,
		/** A limited Acquire: without an Action Die, from any Market Sector, of a tile its targets allow (GLOSSARY: Acquire). */
		LimitedAcquire,
	};

	/**
	 * One action a Build Effect left waiting in the active Player's turn: its kind, and which tiles it may target. Every
	 * kind but FreeAction is a limited action (ADR-0010).
	 */
	struct FPendingAction
	{
		EPendingActionKind Kind = EPendingActionKind::FreeAction;
		/** The tiles the action may target: those matching any one condition; empty for any tile its kind allows. A Free Action has none. */
		TArray<FTileCondition> Targets;

		bool IsLimited() const { return Kind != EPendingActionKind::FreeAction; }
	};

	/**
	 * The Era, Round and turn flow of one game (#6): who acts next and the Market they draw from.
	 * Players are numbered 0..NumPlayers-1. All randomness (the starting stack on the Play Order Track, Action Die
	 * rolls, Market shuffles) comes from one stream seeded at Start, so a seed replays the same game. The Storehouse (the
	 * Ware pile's shuffle and where each Era's Ware lands) draws from a second stream seeded from the same seed, so
	 * stocking it leaves every other draw of that seed as it was.
	 *
	 * The Play Order Track (ADR-0007) sets each Round's play order when the Round starts; advancing on it during a
	 * Round changes the order from the next Round on, so both Laps and the Bonus Lap of a Round share one order.
	 *
	 * Action Die values and which Action Dice are used live only in the GAS layer (ADR-0004): this flow rolls
	 * values for it to store and takes the Used state as input; it keeps no copy of either.
	 *
	 * A Round whose Players chose a Bonus Lap (JoinBonusLap) ends with it: after Lap 2, each Player who joined, in play
	 * order, takes one more turn with a single new Action Die, and only then does the Round end.
	 */
	class DYNASTYOFERAS_API FGameFlow
	{
	public:
		static constexpr int32 NumEras = 5;
		static constexpr int32 RoundsPerEra = 3;
		/** Market Sectors are numbered 1 to 6, like the Action Die faces. */
		static constexpr int32 NumMarketSectors = 6;
		/** Storehouse Sectors are numbered 1 to 6 too, rolled with a die. */
		static constexpr int32 NumStorehouseSectors = DoE::Rules::NumStorehouseSectors;
		static constexpr int32 MinPlayers = 2;
		static constexpr int32 MaxPlayers = 4;

		/**
		 * Starts a game: every Player stacked in random order on the first place of a Play Order Track of
		 * PlayOrderTrackPlaces places, Ancient Era with its Market and Black Market dealt, Round 1. Unset for a bad Player
		 * count, a track without places, if Eras does not list the five Eras in order, or if an Era brings too few tiles to
		 * fill the Market or fewer than BlackMarketSize Black Market tiles.
		 * GreatPeople are the tile ids of the game's Great People, outside every Era's Market: one copy of each, however
		 * often an id is listed.
		 * WareTypes fill the Ware pile, Count copies of each, shuffled from the Storehouse's stream; the Storehouse starts empty. Start does not judge them (FindWareTypesProblem does): with none, no Ware is ever placed.
		 */
		static TOptional<FGameFlow> Start(int32 NumPlayers, const TArray<FEraSpec>& Eras, int32 Seed, int32 PlayOrderTrackPlaces,
			const TArray<FName>& GreatPeople = {}, const TArray<FWareSpec>& WareTypes = {});

		int32 NumPlayers() const { return RoundOrder.Num(); }
		/**
		 * Player indices in this Round's play order, read from the Play Order Track when the Round started. Both Laps
		 * and the Bonus Lap follow it; once the game is over it stays the last Round's.
		 */
		const TArray<int32>& GetRoundOrder() const { return RoundOrder; }

		/** Where every Player stands on the Play Order Track now; the next Round's play order reads from it. */
		const FPlayOrderTrack& GetPlayOrderTrack() const { return Track; }

		/**
		 * Advances Player 0..NumPlayers-1 one place on the Play Order Track (FPlayOrderTrack::Advance, or with bKeepOnTop
		 * FPlayOrderTrack::AdvanceAndKeepOnTop), from the next Round's play order on. False, changing nothing, for a
		 * Player out of range or once the game is over.
		 */
		bool AdvanceOnPlayOrderTrack(int32 Player, bool bKeepOnTop = false);

		EEra GetEra() const { return Eras[EraIndex].Era; }
		/** 1 to RoundsPerEra. Once the game is over, the Era and Round stay at the last ones played. */
		int32 GetRound() const { return RoundIndex + 1; }
		/** 1 or 2: each Player spends one Action Die per Lap. The Bonus Lap counts as Lap 2: it comes after it, in the same Round. */
		int32 GetLap() const { return TurnIndex / NumPlayers() + 1; }
		bool IsGameOver() const { return bGameOver; }

		/** The Player whose turn it is; INDEX_NONE once the game is over. */
		int32 GetActivePlayer() const;

		/**
		 * Rolls both Action Dice of every Player, indexed by Player, from the seeded stream, for the GAS layer to
		 * store. Each Round is rolled exactly once, before its first turn can end: a second call in the same Round,
		 * or a call once the game is over, returns empty and leaves the stream untouched, so a seed always replays
		 * the same game.
		 *
		 * Rolling an Era's first Round also stocks the Storehouse, once per Era: that Round's first Player rolls a
		 * Storehouse Sector from the Storehouse's stream, and the top Ware of the pile goes there. The Era's other Rounds
		 * place nothing. Once the pile is empty nothing is rolled or placed.
		 */
		TArray<FActionDiceRoll> RollActionDice();

		/**
		 * Records that Player 0..NumPlayers-1 takes part in this Round's Bonus Lap, as the GameMode reports their
		 * Golden Age choice. Returns false, changing nothing, for a Player out of range, a Player who already joined
		 * this Round, during the Bonus Lap itself, or once the game is over. Choices last until the Round ends.
		 */
		bool JoinBonusLap(int32 Player);

		/** Whether the active Player's turn is a Bonus Lap turn. */
		bool IsBonusLapTurn() const { return BonusLap.IsActive(); }

		/**
		 * Rolls the single new Action Die of the current Bonus Lap turn from the seeded stream, for the GAS layer to
		 * store as Action Die 1 (Action Die 2 counts as used for the turn). Each Bonus Lap turn is rolled exactly once,
		 * before it can end: unset, leaving the stream untouched, for a second call in the same turn or outside a
		 * Bonus Lap turn.
		 */
		TOptional<int32> RollBonusLapDie();

		/**
		 * The tile ids in Market Sector 1 to 6; empty for any other Sector and once the game is over. Each Era
		 * starts by dealing one more tile than there are Players into every Sector from its shuffled tiles; the
		 * Market is not refilled during the Era, and what is left is discarded when the Era ends.
		 */
		TConstArrayView<FName> GetMarketSector(int32 Sector) const;

		/**
		 * The tile ids in the Black Market; empty once the game is over. Each Era starts by dealing BlackMarketSize tiles
		 * from its shuffled Black Market tiles, right after its Market and from the same stream, however many Players
		 * there are; the Black Market is not refilled during the Era, and what is left is discarded when the Era ends.
		 */
		TConstArrayView<FName> GetBlackMarket() const { return BlackMarket; }

		/**
		 * The Wares in Storehouse Sector 1 to 6, oldest first; empty for any other Sector. The Storehouse starts empty and
		 * gains a Ware once per Era, as the Era's first Round is rolled (RollActionDice); it is never emptied when an Era or the game ends. A
		 * Ware's own number has nothing to do with the Sector it lies in.
		 */
		TConstArrayView<FWare> GetStorehouseSector(int32 Sector) const;

		/**
		 * Empties Storehouse Sector 1 to 6 and returns its Wares, oldest first, for a Ship's Build Effect. Empty, changing
		 * nothing, for any other Sector and once the game is over.
		 */
		TArray<FWare> TakeStorehouseSector(int32 Sector);

		/**
		 * The Storehouse Sector, 1 to 6, this Era's Ware was placed in, kept for the Era's every Round; 0 before the Era's
		 * first Round is rolled, if nothing was placed, and once the game is over.
		 */
		int32 GetStorehousePlacedSector() const { return StorehousePlacedSector; }

		/**
		 * The Player, 0..NumPlayers-1, who rolled GetStorehousePlacedSector: the first in play order of the Era's first
		 * Round (GLOSSARY: Storehouse). INDEX_NONE whenever GetStorehousePlacedSector is 0.
		 */
		int32 GetStorehousePlacedBy() const { return StorehousePlacedBy; }

		/**
		 * Whether Player 0..NumPlayers-1 has Purchased from the Black Market this Round: a Player Purchases at most once a
		 * Round, in any of their turns (Lap 1, Lap 2 or the Bonus Lap). False for a Player out of range; cleared when a Round starts.
		 */
		bool HasPurchasedThisRound(int32 Player) const { return PurchasedThisRound.Contains(Player); }

		/**
		 * The active Player Purchases TileId: one copy leaves the Black Market and they have Purchased this Round. Returns
		 * false, changing nothing, for any other Player, a Player who already Purchased this Round, a tile the Black Market
		 * does not hold, or once the game is over. Judges neither Gold nor the Holding Area: the Purchase Ability does.
		 */
		bool Purchase(int32 Player, FName TileId);

		/**
		 * Removes one copy of TileId from Market Sector 1 to 6, for an Acquire the action rules allowed.
		 * Returns false, changing nothing, if the Sector does not hold that tile or the game is over.
		 */
		bool TakeMarketTile(int32 Sector, FName TileId);

		/**
		 * The Action Die the active Player spends when their turn times out, given which of their Action Dice are
		 * used: the lowest unused one, which the default action (Grow) uses. A timed-out turn spends one Action Die
		 * like any other turn. Unset unless UsedDice shows one fewer Action Die used than the current Lap, or once
		 * the game is over. On a Bonus Lap turn that is Action Die 1, the new die: unset until RollBonusLapDie has rolled it, and UsedDice must show only Action Die 2 used.
		 */
		TOptional<int32> GetTimeoutDie(const FUsedActionDice& UsedDice) const;

		/**
		 * Ends the active Player's turn and passes it on. Every turn spends exactly one Action Die, so UsedDice
		 * (the Player's Used state from the GAS layer) must show one Action Die used in Lap 1 and both in Lap 2.
		 * Unset, changing nothing, for any other Player, any other Used state, while the Player has pending actions left,
		 * before the Round is rolled, or once the game is over. A Bonus Lap turn ends with both Action Dice used, and
		 * only once its die is rolled.
		 */
		TOptional<ETurnEnd> EndTurn(int32 Player, const FUsedActionDice& UsedDice);

		/**
		 * The actions Build Effects left waiting in Player's turn, in the order granted; the turn does not end while any is
		 * left. Always empty for a Player who is not active, and once the game is over.
		 */
		TConstArrayView<FPendingAction> GetPendingActions(int32 Player) const;

		/** Leaves Action waiting in the active Player's turn. False, changing nothing, for any other Player or once the game is over. */
		bool GrantPendingAction(int32 Player, const FPendingAction& Action);

		/** The pending actions of kind Kind Player has left this turn. */
		int32 CountPendingActions(int32 Player, EPendingActionKind Kind) const;

		/** Spends (or discards) the first of the active Player's pending actions of kind Kind. False, changing nothing, if Player has none left. */
		bool SpendPendingAction(int32 Player, EPendingActionKind Kind);

		/**
		 * Discards the first of the active Player's pending actions, whatever its kind, for when its time runs out. False,
		 * changing nothing, if Player has none left.
		 */
		bool DropFirstPendingAction(int32 Player);

		/**
		 * Removes the pending action at Index (from 0) of GetPendingActions: it was taken, declined, ran out of time, or cannot
		 * be taken. The Player resolves them in any order. False, changing nothing, for another Player or an Index out of range.
		 */
		bool ResolvePendingAction(int32 Player, int32 Index);

		/** The pending actions of kind FreeAction Player has left this turn. */
		int32 GetFreeActions(int32 Player) const;

		/**
		 * Gives the active Player Count more Free Actions for this turn, each a pending action. False, changing nothing,
		 * for any other Player, a negative Count, or once the game is over.
		 */
		bool GrantFreeActions(int32 Player, int32 Count);

		/** Spends (or discards) the first of the active Player's Free Actions. False, changing nothing, if Player has none left. */
		bool SpendFreeAction(int32 Player);

		/**
		 * The active Player earns a Great Person for each of Count City Completions, each drawn from InRandom (the game's
		 * seeded stream) among those nobody has earned yet. Once none is left, the rest earn nobody. Returns the Great People earned,
		 * in order; each waits for the Player's choice (GetGreatPersonChoices). Empty for any other Player.
		 */
		TArray<FName> EarnGreatPeople(int32 Player, int32 Count, FRandomStream& InRandom);

		/**
		 * The Great People Player earned this turn and has not chosen for yet, in the order earned: the first is the one
		 * to choose for now. The turn does not end while any is left. Always empty for a Player who is not active.
		 */
		TConstArrayView<FName> GetGreatPersonChoices(int32 Player) const;

		/** Records Player's choice for their first Great Person waiting and returns it; unset, changing nothing, if none is waiting. */
		TOptional<FName> ResolveGreatPersonChoice(int32 Player);

		/**
		 * The Technologies Player still has to choose this turn (ADR-0009), one for each Science threshold the turn reached.
		 * The turn does not end while any is left. Always 0 for a Player who is not active, and once the game is over.
		 */
		int32 GetTechnologyChoices(int32 Player) const;

		/** Leaves the active Player Count more Technologies to choose. False, changing nothing, for any other Player, a negative Count, or once the game is over. */
		bool GrantTechnologyChoices(int32 Player, int32 Count);

		/** Records one of Player's Technology choices as made. False, changing nothing, if Player has none left. */
		bool ResolveTechnologyChoice(int32 Player);

		/** Drops every Technology choice Player has left, for when nothing is left to learn. */
		void DropTechnologyChoices(int32 Player);

	private:
		/** This Round's Bonus Lap: who joined it, then whose turn it is and whether that turn's die is rolled. */
		struct FBonusLap
		{
			/** Players who joined, in the order they joined; in the Round's turn order once the Bonus Lap starts. */
			TArray<int32> Players;
			/** The current turn's place in Players; INDEX_NONE until the Bonus Lap starts. */
			int32 TurnIndex = INDEX_NONE;
			bool bDieRolled = false;

			bool IsActive() const { return TurnIndex != INDEX_NONE; }
			int32 ActivePlayer() const { return Players[TurnIndex]; }
			/** Sorts the Players who joined into RoundOrder and gives the first one the turn. False, changing nothing, if nobody joined. */
			bool Start(TConstArrayView<int32> RoundOrder);
			TOptional<int32> RollDie(FRandomStream& Random);
			/** The turn can end once its die is rolled and both Action Dice are used (Action Die 2 is used from the start). */
			bool CanEndTurn(const FUsedActionDice& UsedDice) const;
			/** Passes the turn on; false once the last Player's turn is over. */
			bool NextTurn();
			/** Action Die 1, the new die, once it is rolled and while it is the only unused Action Die. */
			TOptional<int32> GetTimeoutDie(const FUsedActionDice& UsedDice) const;
		};

		FGameFlow(const TArray<FEraSpec>& InEras, const FRandomStream& InRandom, FPlayOrderTrack InTrack)
			: Eras(InEras), Random(InRandom), Track(MoveTemp(InTrack)) {}

		static int32 TilesPerSector(int32 NumPlayers) { return NumPlayers + 1; }

		/** The Player taking turn Turn of a regular Lap this Round, counting from 0 within each Lap or across both. */
		int32 PlayerAtTurn(int32 Turn) const;
		/** Ends the Round, the Era or the game once the Round's last turn (regular or Bonus Lap) is over. */
		ETurnEnd EndRound();
		void DealMarket();
		void DiscardMarket();
		/** Rolls a Storehouse Sector and places the pile's top Ware there; does nothing once the pile is empty. */
		void PlaceStorehouseWare();

		TArray<FEraSpec> Eras;
		FRandomStream Random;
		FPlayOrderTrack Track;
		/** This Round's play order, read from Track when the Round starts. */
		TArray<int32> RoundOrder;
		TStaticArray<TArray<FName>, NumMarketSectors> Market;
		TArray<FName> BlackMarket;
		/** Storehouse Sectors 1 to 6 at indices 0 to 5. */
		TStaticArray<TArray<FWare>, NumStorehouseSectors> Storehouse;
		/** The Storehouse's own stream, seeded from the game's seed: the Ware pile's shuffle and each Era's Sector roll. */
		FRandomStream StorehouseRandom;
		/** The shuffled Wares not placed yet; the last one is on top. */
		TArray<FWare> WarePile;
		int32 StorehousePlacedSector = 0;
		int32 StorehousePlacedBy = INDEX_NONE;
		/** The Players who Purchased this Round. */
		TArray<int32> PurchasedThisRound;
		int32 EraIndex = 0;
		int32 RoundIndex = 0;
		/** Turns taken this Round, 0 to ActionDicePerPlayer * NumPlayers - 1. */
		int32 TurnIndex = 0;
		/** Whether this Round's Action Dice have been rolled. */
		bool bRoundRolled = false;
		FBonusLap BonusLap;
		/** The actions Build Effects left waiting in the active Player's turn; empty whenever a turn ends. */
		TArray<FPendingAction> PendingActions;
		/** The Great People nobody has earned yet. */
		TArray<FName> GreatPersonPool;
		/** The active Player's Great People still to choose for; empty whenever a turn ends. */
		TArray<FName> GreatPersonChoices;
		/** The active Player's Technologies still to choose; 0 whenever a turn ends. */
		int32 TechnologyChoices = 0;
		bool bGameOver = false;
	};
}
