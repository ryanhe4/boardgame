#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "Rules/DoEActionDie.h"
#include "Rules/DoERuleModifiers.h"
#include "Rules/DoETerritory.h"
#include "Rules/DoETileSpec.h"
#include "Rules/DoEWares.h"

/**
 * Every reason the action rules refuse a request, as X(Name) entries in DoE::Rules::EActionRejection order.
 * EDoEActionRejection mirrors each name for Blueprints (UHT cannot expand a macro), and ToActionRejection maps
 * them from this list, so a name missing from EDoEActionRejection fails to compile.
 */
#define DOE_ACTION_RULE_REJECTIONS(X) \
	/* Any action */ \
	/** The request names no Action Die 1 or 2. */ X(InvalidActionDie) \
	/** That Action Die already paid for an action this Round. */ X(ActionDieUsed) \
	/** The Player does not hold what the action and its die adjustment cost. */ X(CannotAfford) \
	/* Golden Age and Bonus Lap */ \
	/** A Golden Age waits for the Player's choice: every other action waits until it is made. */ X(GoldenAgeChoicePending) \
	/** The Player is taking a Bonus Lap turn, which may not Acquire, not even with a Free Action. */ X(NoAcquireInBonusLap) \
	/* Acquire */ \
	/** Not one of Market Sectors 1-6. */ X(InvalidMarketSector) \
	X(SectorDoesNotMatchDie) \
	X(TileNotInSector) \
	/** The tile's category cannot be Acquired (see IsAcquirable). */ X(TileNotAcquirable) \
	/** The Holding Area is full and the request names no slot to discard. */ X(HoldingAreaFull) \
	/** The discard slot is not one of the Holding Area's slots, or one is named while the Holding Area still has room. */ X(InvalidDiscardSlot) \
	/* Build */ \
	/** The Holding Area slot holds no tile. */ X(EmptyHoldingAreaSlot) \
	X(HexOffTerritory) \
	X(HexOccupied) \
	/** A Great Person is used, not placed on the Territory. */ X(TileNotPlaceable) \
	X(TerrainNotAllowed) \
	X(SettlementTooClose) \
	/** A City Ring of the hex already holds a Building of the tile's type (GLOSSARY: Building). */ X(BuildingAlreadyInCityRing) \
	/** A Livestock goes only on a hex outside every City Ring, the Capital's included. */ X(LivestockInCityRing) \
	/** The Settlement's City Ring would hold a Livestock. */ X(CityRingHoldsLivestock) \
	/** No neighboring tile is the Capital or has a Tile Value within 1 of the Action Die value. */ X(NoConnectingNeighbor) \
	/* Trade */ \
	/** No goods, or a negative amount of some good. */ X(NothingToTrade) \
	/** More goods than the Action Die value. */ X(TradeExceedsActionDie) \
	/* Action Die adjustment */ \
	/** More than MaxDieSteps steps either way. */ X(InvalidDieAdjustment) \
	/* Free Action */ \
	/** A Free Action was requested without one left. */ X(NoFreeAction) \
	/** The value chosen for a Free Action is not 1-6. */ X(InvalidFreeActionValue) \
	/** A Free Action request adjusts the die: its value is chosen, so paying to change it is never meant. */ X(FreeActionAdjusted) \
	/** Only Acquire, Build, Trade and Grow can be Free Actions: not an action that spends no Action Die. */ X(NotAFreeAction) \
	/* Limited action (ADR-0010) */ \
	/** A limited action was requested without one of the action's kind left. */ X(NoLimitedAction) \
	/** The action has no limited form a Build Effect grants (only Acquire, Build and Sell do), or the request also names a Free Action. */ X(NotALimitedAction) \
	/** The tile is of no category, type or Trait the limited Acquire allows. */ X(TileNotAllowed) \
	/* Great Person choice */ \
	/** The Player has no Great Person left to choose for. */ X(NoGreatPersonChoice) \
	/** The choice is not one this Great Person offers, or no choice was made. */ X(GreatPersonChoiceNotAllowed) \
	/** The Pantheon already holds as many Great People as it can (PantheonSize). */ X(PantheonFull) \
	/** A Great Person waits for the Player's choice: every other action waits until it is made. */ X(GreatPersonChoicePending) \
	/* Purchase */ \
	/** The Player already Purchased once this Round. */ X(AlreadyPurchasedThisRound) \
	/** The Black Market does not hold the tile. */ X(TileNotInBlackMarket) \
	/* Ship */ \
	/** A Ship's Build names no Storehouse Sector 1-6. */ X(InvalidStorehouseSector) \
	/** The Ware kinds to keep in the Stockpile are wrong: not exactly three different kinds of those held and taken when they make more than three, or any when they do not. */ X(InvalidKeptWareTypes) \
	/* Sell */ \
	/** The Stockpile holds no Ware of the Action Die value's number. */ X(NoWaresOfNumber) \
	/** A Sell needs a real Action Die: a Free Action cannot pay for it. */ X(NoSellAsFreeAction) \
	/** The Ware kind to sell is not named, not held in the Stockpile, or not of the Action Die value's number. */ X(InvalidSoldWareKind) \
	/* Grow */ \
	/** A Grow spends more than MaxGrowFood Food. */ X(InvalidGrowFood) \
	/* Chop */ \
	/** The hex to Chop is not Forest. */ X(NotForest) \
	/** The Forest touches none of the Player's tiles. */ X(ForestNotNextToTile) \
	/** The Action Die value is not the Forest's Chop number. */ X(ChopNumberMismatch) \
	/** A Chop needs a real Action Die: a Free Action cannot pay for it. */ X(NoChopAsFreeAction) \
	/* Technology choice */ \
	/** A Technology waits for the Player's choice: every other action but a Great Person choice waits until it is made. */ X(TechnologyChoicePending) \
	/** The Player has no Technology left to choose. */ X(NoTechnologyChoice) \
	/** The request names no Technology of the game. */ X(UnknownTechnology) \
	/** The Player has already learned the Technology. */ X(TechnologyAlreadyLearned) \
	/** The Technology belongs to an Era after the current one. */ X(TechnologyOfLaterEra) \
	/** The Player has not learned the Technology's prerequisite. */ X(TechnologyPrerequisiteNotLearned) \
	/* Limited Build */ \
	/** The Tile Value chosen for a limited Build is not 1-6. */ X(InvalidTileValue)

namespace DoE::Rules
{
	// Balance numbers the rules leave open (#7). Change them here.

	/** Population a Grow gains, whatever the Action Die value. */
	inline constexpr int32 GrowPopulation = 2;
	/** The most Food a Grow may spend; each Food spent gains GrowPopulationPerFood more Population. */
	inline constexpr int32 MaxGrowFood = 2;
	inline constexpr int32 GrowPopulationPerFood = 1;
	/** What one +-1 step of an Action Die costs. Population is the only way to adjust an Action Die. */
	inline constexpr int32 PopulationPerDieStep = 1;
	/** At most this many steps per adjustment: three steps either way reach every face. */
	inline constexpr int32 MaxDieSteps = 3;
	/** What one Food, Material or Luxury trades for. */
	inline constexpr int32 GoldPerTradedGood = 1;
	/** The Gold one Sell gives, however many Wares it sells. */
	inline constexpr int32 GoldPerSell = 1;
	/** The Materials a Chop gains (GLOSSARY: Chop). */
	inline constexpr int32 ChopMaterials = 2;
	/** The Gold a Golden Age gives when the Player does not choose a Bonus Lap turn. */
	inline constexpr int32 GoldenAgeGold = 2;

	/** An amount of everything a Player holds that actions pay or gain: resources, Population and Victory Points. */
	struct FPlayerStock
	{
		FResources Resources;
		int32 Population = 0;
		int32 VictoryPoints = 0;

		bool operator==(const FPlayerStock& Other) const = default;

		FPlayerStock operator+(const FPlayerStock& Other) const
		{
			FPlayerStock Sum;
			Sum.Resources.Gold = Resources.Gold + Other.Resources.Gold;
			Sum.Resources.Food = Resources.Food + Other.Resources.Food;
			Sum.Resources.Materials = Resources.Materials + Other.Resources.Materials;
			Sum.Resources.Luxuries = Resources.Luxuries + Other.Resources.Luxuries;
			Sum.Population = Population + Other.Population;
			Sum.VictoryPoints = VictoryPoints + Other.VictoryPoints;
			return Sum;
		}

		/** Whether this stock holds at least Cost of everything. */
		bool Covers(const FPlayerStock& Cost) const
		{
			return Resources.Gold >= Cost.Resources.Gold && Resources.Food >= Cost.Resources.Food
				&& Resources.Materials >= Cost.Resources.Materials && Resources.Luxuries >= Cost.Resources.Luxuries
				&& Population >= Cost.Population && VictoryPoints >= Cost.VictoryPoints;
		}
	};

	/** How many steps apart two Action Die values are, wrapping 6 and 1: 0 to 3. */
	DYNASTYOFERAS_API int32 DieValueDistance(int32 A, int32 B);

	/** Whether two Action Die values are equal or one apart, counting 6 and 1 as one apart. */
	DYNASTYOFERAS_API bool AreDieValuesConnected(int32 A, int32 B);

	/** Why an action request was refused; None when the rules allow it. */
	enum class EActionRejection : uint8
	{
		None,
#define DOE_DECLARE_ACTION_REJECTION(Name) Name,
		DOE_ACTION_RULE_REJECTIONS(DOE_DECLARE_ACTION_REJECTION)
#undef DOE_DECLARE_ACTION_REJECTION
	};

	/** A Trade request: how many of each good to convert into Gold. */
	struct FTradeRequest
	{
		int32 Food = 0;
		int32 Materials = 0;
		int32 Luxuries = 0;

		int32 NumGoods() const { return Food + Materials + Luxuries; }
	};

	/** Whether a Trade with the given Action Die value is allowed: at least one good, none negative, at most DieValue in all. Does not check the Player holds them. */
	DYNASTYOFERAS_API EActionRejection CheckTrade(const FTradeRequest& Request, int32 DieValue);
	/** The goods a Trade pays. */
	DYNASTYOFERAS_API FPlayerStock TradeCost(const FTradeRequest& Request);
	/** What a Trade gains: GoldPerTradedGood Gold per good. */
	DYNASTYOFERAS_API FPlayerStock TradeGain(const FTradeRequest& Request);

	/** The Victory Points one sold Ware gives, by the number of Players: content (ADR-0002), from the game's rules data. */
	struct FSellRules
	{
		int32 TwoPlayers = 0;
		int32 ThreePlayers = 0;
		int32 FourPlayers = 0;

		/** The Victory Points per Ware in a game of NumPlayers; fewer than 3 count as 2, more than 4 as 4. */
		int32 VictoryPointsPerWare(int32 NumPlayers) const
		{
			return NumPlayers <= 2 ? TwoPlayers : NumPlayers == 3 ? ThreePlayers : FourPlayers;
		}
	};

	/**
	 * Whether a Sell of kind SoldKind with the given Action Die value is allowed (GLOSSARY: Sell): the Stockpile holds at
	 * least one Ware of that number (NoWaresOfNumber, judged first), and SoldKind is named, held, and of that number
	 * (InvalidSoldWareKind). Every Ware of that kind is sold; other kinds of the same number stay.
	 */
	DYNASTYOFERAS_API EActionRejection CheckSell(int32 DieValue, const FStockpile& Stockpile, FName SoldKind);
	/**
	 * Whether a limited Sell of kind SoldKind is allowed (GLOSSARY: Sell): SoldKind is named and held, whatever its number
	 * (InvalidSoldWareKind). Every Ware of that kind is sold.
	 */
	DYNASTYOFERAS_API EActionRejection CheckLimitedSell(const FStockpile& Stockpile, FName SoldKind);
	/** What selling NumWares Wares at once gains: VictoryPointsPerWare for each, and GoldPerSell for the Sell. */
	DYNASTYOFERAS_API FPlayerStock SellGain(int32 NumWares, int32 VictoryPointsPerWare);

	/**
	 * Whether the Forest on Hex may be Chopped with the given Action Die value (GLOSSARY: Chop), judged in this order: the
	 * hex is on the Territory (HexOffTerritory), is Forest (NotForest) with no tile on it (HexOccupied), touches one of the
	 * Player's tiles (ForestNotNextToTile), and DieValue is exactly its Chop number (ChopNumberMismatch). A Free Action
	 * is refused by the action Ability, before this.
	 */
	DYNASTYOFERAS_API EActionRejection CheckChop(const FTerritory& Territory, const FHex& Hex, int32 DieValue);
	/** What a Chop gains: ChopMaterials Materials, and ExtraMaterials more from learned Technologies (FRuleModifiers::ChopExtraMaterials). */
	DYNASTYOFERAS_API FPlayerStock ChopGain(int32 ExtraMaterials = 0);
	/** Every hex where CheckChop allows a Chop with DieValue, for highlighting in the UI. */
	DYNASTYOFERAS_API TArray<FHex> FindChoppableHexes(const FTerritory& Territory, int32 DieValue);

	/**
	 * Whether a Grow spending Food Food is allowed: 0 to MaxGrowFood (InvalidGrowFood). Does not check the Player holds
	 * the Food: GrowCost is paid like any cost (CannotAfford).
	 */
	DYNASTYOFERAS_API EActionRejection CheckGrow(int32 Food);
	/** The Food a Grow spending Food Food pays. */
	DYNASTYOFERAS_API FPlayerStock GrowCost(int32 Food);
	/** What a Grow spending Food Food gains: GrowPopulation, and GrowPopulationPerFood more for each Food. */
	DYNASTYOFERAS_API FPlayerStock GrowGain(int32 Food = 0);

	/**
	 * A change to an Action Die value before it pays for an action: Steps (+ up, - down, wrapping 6 and 1), each paid
	 * with Population.
	 */
	struct FDieAdjustment
	{
		int32 Steps = 0;
	};

	DYNASTYOFERAS_API EActionRejection CheckDieAdjustment(const FDieAdjustment& Adjustment);
	/** What a valid adjustment costs. */
	DYNASTYOFERAS_API FPlayerStock DieAdjustmentCost(const FDieAdjustment& Adjustment);
	/** The Action Die value after the adjustment. */
	DYNASTYOFERAS_API int32 ApplyDieAdjustment(int32 DieValue, const FDieAdjustment& Adjustment);

	/**
	 * Whether a Player with FreeActionsLeft may take a Free Action with the chosen Value and Adjustment: one is left, the
	 * value is 1-6, and the die is not adjusted. The action itself is then judged with Value as its Action Die value.
	 */
	DYNASTYOFERAS_API EActionRejection CheckFreeAction(int32 FreeActionsLeft, int32 Value, const FDieAdjustment& Adjustment);

	/** Whether a roll brings a Golden Age: the Action Dice are at most Modifiers.GoldenAgeReach apart (by default, the same value). */
	DYNASTYOFERAS_API bool IsGoldenAge(const FActionDiceRoll& Roll, const FRuleModifiers& Modifiers);
	/** What a Golden Age gains when taken as Gold instead of a Bonus Lap turn. */
	DYNASTYOFERAS_API FPlayerStock GoldenAgeGoldGain();

	/**
	 * A Player's Holding Area: slots numbered from 1, each holding one tile id or empty (NAME_None). How many slots
	 * it has is a rule (FRuleModifiers::HoldingAreaSlots), so the calls that fill it take that number.
	 */
	class FHoldingArea
	{
	public:
		/** The tile id in Slot; NAME_None if the slot is empty or holds nothing yet. */
		FName GetSlot(int32 Slot) const { return Slot >= 1 && Slot <= Slots.Num() ? Slots[Slot - 1] : NAME_None; }

		/** Whether slots 1 to NumSlots all hold a tile. */
		bool IsFull(int32 NumSlots) const
		{
			for (int32 Slot = 1; Slot <= NumSlots; ++Slot)
			{
				if (GetSlot(Slot).IsNone())
				{
					return false;
				}
			}
			return true;
		}

		/** Puts a tile into the lowest empty slot of 1 to NumSlots and returns that slot; unset, changing nothing, if full. */
		TOptional<int32> Add(FName TileId, int32 NumSlots)
		{
			for (int32 Slot = 1; Slot <= NumSlots; ++Slot)
			{
				if (GetSlot(Slot).IsNone())
				{
					if (Slots.Num() < Slot)
					{
						Slots.SetNum(Slot);
					}
					Slots[Slot - 1] = TileId;
					return Slot;
				}
			}
			return {};
		}

		/** Empties Slot and returns the tile it held; NAME_None if it was empty. */
		FName Remove(int32 Slot)
		{
			const FName Removed = GetSlot(Slot);
			if (!Removed.IsNone())
			{
				Slots[Slot - 1] = NAME_None;
			}
			return Removed;
		}

		static bool IsValidSlot(int32 Slot, int32 NumSlots) { return Slot >= 1 && Slot <= NumSlots; }

		/** A Holding Area holding Slots[0] in slot 1, and so on. */
		static FHoldingArea FromSlots(TConstArrayView<FName> Slots)
		{
			FHoldingArea Area;
			Area.Slots = Slots;
			return Area;
		}

	private:
		TArray<FName> Slots;
	};

	/** An Acquire request: take TileId from Sector, first discarding DiscardSlot (0 for none) when the Holding Area is full. */
	struct FAcquireRequest
	{
		int32 Sector = 0;
		FName TileId;
		int32 DiscardSlot = 0;
	};

	/**
	 * Whether tiles of Category can be Acquired, and so may appear in the Market at all. A Great Person cannot:
	 * it is earned by City Completions.
	 */
	constexpr bool IsAcquirable(ETileCategory Category) { return Category != ETileCategory::GreatPerson; }

	/**
	 * Whether an Acquire with the given Action Die value is allowed: the Sector exists and is within
	 * Modifiers.AcquireSectorReach of DieValue (by default, matches it), SectorTiles (that Sector's current tiles)
	 * holds the tile, and a slot to discard is named exactly when the Holding Area's Modifiers.HoldingAreaSlots are
	 * full. TileCategory is the tile's category, unset when it has no known definition; a category that is not
	 * IsAcquirable is refused even if the tile is in the Sector.
	 */
	DYNASTYOFERAS_API EActionRejection CheckAcquire(const FAcquireRequest& Request, int32 DieValue, TConstArrayView<FName> SectorTiles,
		const FHoldingArea& HoldingArea, const FRuleModifiers& Modifiers, TOptional<ETileCategory> TileCategory = {});

	/** Whether Tile matches Condition: of its category, its tile type, or with its Trait. */
	DYNASTYOFERAS_API bool MatchesTileCondition(const FTileSpec& Tile, const FTileCondition& Condition);

	/**
	 * Whether a limited Acquire with Targets may take Tile: a tile that can be Acquired, matching one of Targets, or any
	 * such tile when Targets is empty.
	 */
	DYNASTYOFERAS_API bool AllowsLimitedAcquire(const FTileSpec& Tile, TConstArrayView<FTileCondition> Targets);

	/**
	 * Whether a limited Acquire (ADR-0010) is allowed: as CheckAcquire, but without an Action Die, so from any Sector 1-6,
	 * and only of a tile matching one of Targets (TileNotAllowed); empty Targets allow any tile. Tile is the tile's rules,
	 * unset when it has no known definition, which no Targets allow.
	 */
	DYNASTYOFERAS_API EActionRejection CheckLimitedAcquire(const FAcquireRequest& Request, TConstArrayView<FName> SectorTiles,
		const FHoldingArea& HoldingArea, const FRuleModifiers& Modifiers, const TOptional<FTileSpec>& Tile,
		TConstArrayView<FTileCondition> Targets);

	/** Applies an Acquire that CheckAcquire allowed to the Holding Area: discards, then adds. Returns the slot the tile went into. */
	DYNASTYOFERAS_API int32 ApplyAcquire(const FAcquireRequest& Request, FHoldingArea& HoldingArea, const FRuleModifiers& Modifiers);

	/**
	 * A Purchase request (GLOSSARY): take TileId from the Black Market, first discarding DiscardSlot (0 for none) when the
	 * Holding Area is full. A Purchase is not an action: no Action Die or Free Action pays for it, only Gold
	 * (DoE::Rules::PurchaseCost), and it does not end the turn.
	 */
	struct FPurchaseRequest
	{
		FName TileId;
		int32 DiscardSlot = 0;
	};

	/**
	 * Whether a Purchase is allowed, judging all but its Gold: the Player has not Purchased this Round yet
	 * (bPurchasedThisRound), BlackMarket (its current tiles) holds the tile, and a slot to discard is named exactly when
	 * the Holding Area's Modifiers.HoldingAreaSlots are full, as for an Acquire.
	 */
	DYNASTYOFERAS_API EActionRejection CheckPurchase(const FPurchaseRequest& Request, bool bPurchasedThisRound, TConstArrayView<FName> BlackMarket,
		const FHoldingArea& HoldingArea, const FRuleModifiers& Modifiers);

	/** Applies a Purchase that CheckPurchase allowed to the Holding Area: discards, then adds. Returns the slot the tile went into. */
	DYNASTYOFERAS_API int32 ApplyPurchase(const FPurchaseRequest& Request, FHoldingArea& HoldingArea, const FRuleModifiers& Modifiers);

	/**
	 * Whether a tile may be Built on Hex with the given Action Die value, judging placement only (not
	 * the tile's cost): the hex is on the Territory and empty, the tile is not a Great Person and allows
	 * the hex's Terrain (or Modifiers.TerrainExceptions let its category on it), a Settlement stays at least
	 * Modifiers.MinSettlementDistance from every other Settlement, a Building joins no City Ring (of any Settlement
	 * next to the hex, the Capital included) that already holds one of its type (BuildingAlreadyInCityRing), no City
	 * Ring holds a Livestock (a Livestock touches no Settlement, LivestockInCityRing; a Settlement touches no Livestock,
	 * CityRingHoldsLivestock; Lookup tells which placed tiles are Livestock), and some neighbor is the Capital or has a
	 * Tile Value connected to DieValue.
	 */
	DYNASTYOFERAS_API EActionRejection CheckBuildPlacement(const FTerritory& Territory, const FHex& Hex, const FTileSpec& Tile, int32 DieValue,
		const FRuleModifiers& Modifiers, FTileSpecLookup Lookup);
	/**
	 * Whether a limited Build (ADR-0010) may place the tile on Hex: CheckBuildPlacement without the Tile Value condition,
	 * so a neighbor that is any of the Player's tiles connects (NoConnectingNeighbor only with none). Every other
	 * condition stands.
	 */
	DYNASTYOFERAS_API EActionRejection CheckLimitedBuildPlacement(const FTerritory& Territory, const FHex& Hex, const FTileSpec& Tile,
		const FRuleModifiers& Modifiers, FTileSpecLookup Lookup);
	/** Every hex where CheckLimitedBuildPlacement allows the tile, for highlighting in the UI and for telling when a limited Build is impossible. */
	DYNASTYOFERAS_API TArray<FHex> FindLimitedBuildableHexes(const FTerritory& Territory, const FTileSpec& Tile, const FRuleModifiers& Modifiers,
		FTileSpecLookup Lookup);
	/**
	 * Whether a limited Build may give its tile TileValue: 1-6 (InvalidTileValue). The Build itself is then judged with
	 * CheckLimitedBuildPlacement and the tile's cost.
	 */
	DYNASTYOFERAS_API EActionRejection CheckLimitedBuildTileValue(int32 TileValue);

	/** CheckBuildPlacement on a Territory none of whose placed tiles is a Livestock. */
	DYNASTYOFERAS_API EActionRejection CheckBuildPlacement(const FTerritory& Territory, const FHex& Hex, const FTileSpec& Tile, int32 DieValue,
		const FRuleModifiers& Modifiers);

	/**
	 * Whether a Ship's Build Effect may take Storehouse Sector (SectorWares, its Wares) into Stockpile, keeping the Ware
	 * kinds Kept: the Sector is 1 to 6 (InvalidStorehouseSector), and Kept names exactly three different kinds of
	 * those held and taken when they make more than three, and none otherwise (FStockpile::IsValidKept;
	 * InvalidKeptWareTypes). An empty Sector is allowed.
	 */
	DYNASTYOFERAS_API EActionRejection CheckStorehouseTake(int32 Sector, TConstArrayView<FWare> SectorWares, const FStockpile& Stockpile,
		TConstArrayView<FName> Kept = {});

	/**
	 * The Storehouse Sectors a Ship sent to Sector takes: Sector, then the ExtraSectors after it in rising order, 6
	 * wrapping to 1 (FRuleModifiers::ExtraStorehouseSectors), each once. Empty when Sector is not 1 to 6.
	 */
	DYNASTYOFERAS_API TArray<int32> ShipStorehouseSectors(int32 Sector, int32 ExtraSectors);

	/** Every hex where CheckBuildPlacement allows the tile with DieValue, for highlighting in the UI. */
	DYNASTYOFERAS_API TArray<FHex> FindBuildableHexes(const FTerritory& Territory, const FTileSpec& Tile, int32 DieValue,
		const FRuleModifiers& Modifiers, FTileSpecLookup Lookup);
	DYNASTYOFERAS_API TArray<FHex> FindBuildableHexes(const FTerritory& Territory, const FTileSpec& Tile, int32 DieValue,
		const FRuleModifiers& Modifiers);

	/** The Action Die values, ascending, with which CheckBuildPlacement allows the tile on Hex, for highlighting in the UI. */
	DYNASTYOFERAS_API TArray<int32> FindBuildDieValues(const FTerritory& Territory, const FHex& Hex, const FTileSpec& Tile,
		const FRuleModifiers& Modifiers, FTileSpecLookup Lookup);
	DYNASTYOFERAS_API TArray<int32> FindBuildDieValues(const FTerritory& Territory, const FHex& Hex, const FTileSpec& Tile,
		const FRuleModifiers& Modifiers);

	/**
	 * The hexes a Wonder Built on WonderHex may give an Upgrade mark (ADR-0006): its neighbors that lie on the Territory,
	 * are empty, and have a Terrain that some tile in Tiles (the game's tile types) allows. A Great Person, never Built,
	 * does not count. Neither the Market nor the Settlement distance is checked.
	 */
	DYNASTYOFERAS_API TArray<FHex> FindUpgradeMarkCandidates(const FTerritory& Territory, const FHex& WonderHex, TConstArrayView<FTileSpec> Tiles);

	/**
	 * Marks NumMarks of the FindUpgradeMarkCandidates hexes, drawn with Random (from the game's seed), or every
	 * candidate if there are fewer. Returns the hexes marked.
	 */
	DYNASTYOFERAS_API TArray<FHex> PlaceUpgradeMarks(FTerritory& Territory, const FHex& WonderHex, int32 NumMarks,
		TConstArrayView<FTileSpec> Tiles, FRandomStream& Random);
}
