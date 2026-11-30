#pragma once

#include "CoreMinimal.h"
#include "Rules/DoEActionDie.h"
#include "Rules/DoETerritory.h"
#include "Rules/DoETileSpec.h"

namespace DoE::Rules
{
	/** Settlements, the Capital included, must be at least this many hexes apart. */
	inline constexpr int32 MinSettlementDistance = 3;

	// Balance numbers the rules leave open (#7). Change them here.

	/** Population a Grow gains, whatever the Action Die value. */
	inline constexpr int32 GrowPopulation = 2;
	/** What one +-1 step of an Action Die costs, paid with Population or with Gold. */
	inline constexpr int32 PopulationPerDieStep = 1;
	inline constexpr int32 GoldPerDieStep = 2;
	/** At most this many steps per adjustment: three steps either way reach every face. */
	inline constexpr int32 MaxDieSteps = 3;
	/** What one Food, Material or Luxury trades for. */
	inline constexpr int32 GoldPerTradedGood = 1;
	inline constexpr int32 VictoryPointsPerTradedGood = 1;
	/** The Gold a Golden Age gives when the Player does not take the bonus action. */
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

	/** Whether two Action Die values are equal or one apart, counting 6 and 1 as one apart. */
	DYNASTYOFERAS_API bool AreDieValuesConnected(int32 A, int32 B);

	/** Why an action request was refused; None when the rules allow it. */
	enum class EActionRejection : uint8
	{
		None,

		// Any action
		/** The request names no Action Die 1 or 2. */
		InvalidActionDie,
		/** That Action Die already paid for an action this Round. */
		ActionDieUsed,
		/** A Golden Age bonus action was requested without one to use. */
		NoGoldenAgeBonus,
		/** The Player does not hold what the action and its die adjustment cost. */
		CannotAfford,

		// Acquire
		/** Not one of Market Sectors 1-6. */
		InvalidMarketSector,
		SectorDoesNotMatchDie,
		TileNotInSector,
		/** The tile's category cannot be Acquired (see IsAcquirable). */
		TileNotAcquirable,
		/** The Holding Area is full and the request names no slot to discard. */
		HoldingAreaFull,
		/** The discard slot is not 1-3, or one is named while the Holding Area still has room. */
		InvalidDiscardSlot,

		// Build
		/** The Holding Area slot is not 1-3 or holds no tile. */
		EmptyHoldingAreaSlot,
		HexOffTerritory,
		HexOccupied,
		/** A Great Person is used, not placed on the Territory. */
		TileNotPlaceable,
		TerrainNotAllowed,
		SettlementTooClose,
		/** No neighboring tile is the Capital or has a Tile Value within 1 of the Action Die value. */
		NoConnectingNeighbor,

		// Trade
		/** No goods, or a negative amount of some good. */
		NothingToTrade,
		/** More goods than the Action Die value. */
		TradeExceedsActionDie,

		// Action Die adjustment
		/** More than MaxDieSteps steps, or a Gold step count outside 0 to the number of steps. */
		InvalidDieAdjustment,

		// Inspire (a hex off the Territory is HexOffTerritory)
		/** The Player holds no Great Person of that type. */
		NoGreatPerson,
		/** The target hex holds no tile. */
		NoTileOnHex,
		/** Only a Development or a Building can be upgraded: not a Settlement (the Capital included), a Wonder or a Great Person. */
		TileNotUpgradable,
		/** The tile's category is not one the Great Person can upgrade. */
		UpgradeCategoryMismatch,
		/** The tile already has its Upgrade. */
		AlreadyUpgraded,

		// Free Action
		/** A Free Action was requested without one left. */
		NoFreeAction,
		/** The value chosen for a Free Action is not 1-6. */
		InvalidFreeActionValue,
		/** A Free Action request adjusts the die: its value is chosen, so paying to change it is never meant. */
		FreeActionAdjusted,
		/** Only Acquire, Build, Trade and Grow can be Free Actions: not Inspire or a Golden Age claim. */
		NotAFreeAction,
	};

	/** What a Trade converts goods into. */
	enum class ETradeFor : uint8
	{
		Gold,
		VictoryPoints,
	};

	/** A Trade request: how many of each good to convert, and into what. */
	struct FTradeRequest
	{
		int32 Food = 0;
		int32 Materials = 0;
		int32 Luxuries = 0;
		ETradeFor For = ETradeFor::Gold;

		int32 NumGoods() const { return Food + Materials + Luxuries; }
	};

	/** Whether a Trade with the given Action Die value is allowed: at least one good, none negative, at most DieValue in all. Does not check the Player holds them. */
	DYNASTYOFERAS_API EActionRejection CheckTrade(const FTradeRequest& Request, int32 DieValue);
	/** The goods a Trade pays. */
	DYNASTYOFERAS_API FPlayerStock TradeCost(const FTradeRequest& Request);
	/** What a Trade gains. */
	DYNASTYOFERAS_API FPlayerStock TradeGain(const FTradeRequest& Request);

	/** What a Grow gains. */
	DYNASTYOFERAS_API FPlayerStock GrowGain();

	/**
	 * A change to an Action Die value before it pays for an action: Steps (+ up, - down, wrapping 6 and 1),
	 * of which GoldSteps are paid with Gold and the rest with Population.
	 */
	struct FDieAdjustment
	{
		int32 Steps = 0;
		int32 GoldSteps = 0;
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

	/** Whether a roll brings a Golden Age: both Action Dice show the same value. */
	DYNASTYOFERAS_API bool IsGoldenAge(const FActionDiceRoll& Roll);
	/** What a Golden Age gains when taken as Gold instead of a bonus action. */
	DYNASTYOFERAS_API FPlayerStock GoldenAgeGoldGain();

	/** A Player's Holding Area: slots 1 to NumSlots, each holding one tile id or empty (NAME_None). */
	class FHoldingArea
	{
	public:
		static constexpr int32 NumSlots = 3;

		/** The tile id in Slot; NAME_None if the slot is empty or not 1-3. */
		FName GetSlot(int32 Slot) const { return IsValidSlot(Slot) ? Slots[Slot - 1] : NAME_None; }

		bool IsFull() const
		{
			for (const FName& Tile : Slots)
			{
				if (Tile.IsNone())
				{
					return false;
				}
			}
			return true;
		}

		/** Puts a tile into the lowest empty slot and returns that slot; unset, changing nothing, if full. */
		TOptional<int32> Add(FName TileId)
		{
			for (int32 Slot = 1; Slot <= NumSlots; ++Slot)
			{
				if (Slots[Slot - 1].IsNone())
				{
					Slots[Slot - 1] = TileId;
					return Slot;
				}
			}
			return {};
		}

		/** Empties Slot and returns the tile it held; NAME_None if it was empty or not 1-3. */
		FName Remove(int32 Slot)
		{
			if (!IsValidSlot(Slot))
			{
				return NAME_None;
			}
			const FName Removed = Slots[Slot - 1];
			Slots[Slot - 1] = NAME_None;
			return Removed;
		}

		static bool IsValidSlot(int32 Slot) { return Slot >= 1 && Slot <= NumSlots; }

		/** A Holding Area holding Slots[0] in slot 1, and so on; slots past the end of Slots are empty, extra entries ignored. */
		static FHoldingArea FromSlots(TConstArrayView<FName> Slots)
		{
			FHoldingArea Area;
			for (int32 Index = 0; Index < NumSlots && Index < Slots.Num(); ++Index)
			{
				Area.Slots[Index] = Slots[Index];
			}
			return Area;
		}

	private:
		FName Slots[NumSlots];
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
	 * Whether an Acquire with the given Action Die value is allowed: the Sector exists and matches DieValue,
	 * SectorTiles (that Sector's current tiles) holds the tile, and a slot to discard is named exactly when the
	 * Holding Area is full. TileCategory is the tile's category, unset when it has no known definition; a category
	 * that is not IsAcquirable is refused even if the tile is in the Sector.
	 */
	DYNASTYOFERAS_API EActionRejection CheckAcquire(const FAcquireRequest& Request, int32 DieValue, TConstArrayView<FName> SectorTiles,
		const FHoldingArea& HoldingArea, TOptional<ETileCategory> TileCategory = {});

	/** Applies an Acquire that CheckAcquire allowed to the Holding Area: discards, then adds. Returns the slot the tile went into. */
	DYNASTYOFERAS_API int32 ApplyAcquire(const FAcquireRequest& Request, FHoldingArea& HoldingArea);

	/**
	 * Whether a tile may be Built on Hex with the given Action Die value, judging placement only (not
	 * the tile's cost): the hex is on the Territory and empty, the tile is not a Great Person and allows
	 * the hex's Terrain, a Settlement stays at least MinSettlementDistance from every other Settlement,
	 * and some neighbor is the Capital or has a Tile Value connected to DieValue.
	 */
	DYNASTYOFERAS_API EActionRejection CheckBuildPlacement(const FTerritory& Territory, const FHex& Hex, const FTileSpec& Tile, int32 DieValue);

	/** Every hex where CheckBuildPlacement allows the tile with DieValue, for highlighting in the UI. */
	DYNASTYOFERAS_API TArray<FHex> FindBuildableHexes(const FTerritory& Territory, const FTileSpec& Tile, int32 DieValue);

	/** The Action Die values, ascending, with which CheckBuildPlacement allows the tile on Hex, for highlighting in the UI. */
	DYNASTYOFERAS_API TArray<int32> FindBuildDieValues(const FTerritory& Territory, const FHex& Hex, const FTileSpec& Tile);

	/** Whether placed tiles of Category can be given an Upgrade, and so may be named in a Great Person's UpgradableCategories. */
	constexpr bool IsUpgradable(ETileCategory Category)
	{
		return Category == ETileCategory::Development || Category == ETileCategory::Building;
	}

	/**
	 * Whether a Player holding HeldGreatPeople may Inspire with GreatPerson (its tile rules) to Upgrade the tile on Hex:
	 * they hold that Great Person, and the hex holds a not-yet-upgraded Development or Building of a category the
	 * Great Person can upgrade. Inspire ignores the Action Die value.
	 */
	DYNASTYOFERAS_API EActionRejection CheckInspire(const FTerritory& Territory, const FHex& Hex, const FTileSpec& GreatPerson,
		TConstArrayView<FName> HeldGreatPeople);

	/** Applies an Inspire that CheckInspire allowed: upgrades the tile on Hex and spends one GreatPersonId from HeldGreatPeople. */
	DYNASTYOFERAS_API void ApplyInspire(FTerritory& Territory, const FHex& Hex, FName GreatPersonId, TArray<FName>& HeldGreatPeople);

	/** Every hex whose tile GreatPerson could Upgrade, judged as CheckInspire does for a Player holding it, for highlighting in the UI. */
	DYNASTYOFERAS_API TArray<FHex> FindUpgradableHexes(const FTerritory& Territory, const FTileSpec& GreatPerson);
}
