#pragma once

#include "CoreMinimal.h"
#include "Misc/TVariant.h"
#include "Rules/DoERuleModifiers.h"
#include "Rules/DoETerritory.h"

namespace DoE::Rules
{
	/** One specific tile type, named by its tile id. */
	struct FTileTypeRef
	{
		FName TileId;
	};

	/**
	 * A Livestock's bonus: the other tiles of the Built tile's animal in its Pasture, each counted by its base Victory
	 * Points. The Pasture is the group of Livestock joined to the Built tile through neighboring hexes, worked out from the
	 * board at the Build; the animal is the tile's Trait below Tile.Trait.Livestock.
	 */
	struct FSameAnimalInPasture
	{
	};

	/**
	 * Extra Victory Points a tile earns, when Built: VictoryPointsEach for each neighbor of the given Terrain, tile
	 * category or tile type, or for each base Victory Point of the other tiles of its animal in its Pasture.
	 */
	struct FAdjacencyBonus
	{
		TVariant<ETerrain, ETileCategory, FTileTypeRef, FSameAnimalInPasture> Neighbor;
		int32 VictoryPointsEach = 0;
	};

	/**
	 * What a placed tile adds to one Territory total for each neighboring hex of the given Terrain, on top of its own
	 * Culture, Science or Military: an Observatory's Science for each neighboring Mountain. Counted from the board
	 * whenever the total is, so unlike an Adjacency Bonus it is not fixed at the Build.
	 */
	struct FNeighborTerrainValue
	{
		ETerrain Terrain = ETerrain::Plains;
		ETerritoryStat Stat = ETerritoryStat::Science;
		int32 AmountEach = 0;
	};

	/** Which placed tiles a Passive counts: those of a tile category, of one tile type, or with a Trait. */
	using FTileCondition = TVariant<ETileCategory, FTileTypeRef, FTileTrait>;

	/** What an end-game scoring Passive counts instead of tiles: each Ware kind its Player has Sold this game, counted once. */
	struct FSoldWareKinds
	{
	};

	/** What an end-game scoring Passive counts instead of tiles: each Ware its Player has Sold this game. */
	struct FSoldWares
	{
	};

	/** What an end-game scoring Passive counts instead of tiles: the different Livestock animals (Traits below LivestockTrait) placed. */
	struct FLivestockKinds
	{
	};

	/** What an end-game scoring Passive counts instead of tiles: its Player's City Completions. */
	struct FCityCompletions
	{
	};

	/** What an end-game scoring Passive counts: placed tiles that a condition matches, what its Player has Sold, or another tally. */
	using FEndGameCount = TVariant<FTileCondition, FSoldWareKinds, FSoldWares, FLivestockKinds, FCityCompletions>;

	/**
	 * A Passive that scores Victory Points at the end of the game: VictoryPointsEach for each thing Counts counts (tiles
	 * on the Player's Territory, or what they Sold), or VictoryPointsEach once when Counts is unset (a Wonder's bonus).
	 */
	struct FEndGameScorePassive
	{
		TOptional<FEndGameCount> Counts;
		int32 VictoryPointsEach = 0;
	};

	/** The actions an action bonus Passive can reward. */
	enum class EBonusAction : uint8
	{
		Acquire,
		Build,
		Trade,
		Grow,
		Sell,
	};

	/**
	 * A Passive that rewards its Player each time they take Action, from the moment the tile is placed: Resources,
	 * Population and VictoryPoints more. For Acquire or Build, Taken limits it to taking or Building a tile it matches.
	 */
	struct FActionBonusPassive
	{
		EBonusAction Action = EBonusAction::Build;
		TOptional<FTileCondition> Taken;
		FResources Resources;
		int32 Population = 0;
		int32 VictoryPoints = 0;
	};

	/**
	 * A Passive that lets its Player move the Action Die of Action (Acquire, Build or Trade) Steps either way for free,
	 * wrapping 6 and 1, from the moment the tile is placed. With Targets set it applies only to taking or Building a tile
	 * that one of them matches. Free steps lower what a Population adjustment costs (DieAdjustmentCost).
	 */
	struct FDieAdjustPassive
	{
		EBonusAction Action = EBonusAction::Build;
		TArray<FTileCondition> Targets;
		int32 Steps = 0;
	};

	/**
	 * A Passive that pays its Player at the end of every Era, with Production: Resources and Population for each tile on
	 * their Territory that Counts matches, the tile with the Passive included if it matches.
	 */
	struct FEraEndIncomePassive
	{
		FTileCondition Counts;
		FResources Resources;
		int32 Population = 0;
	};

	/** A rule change or scoring condition a placed tile applies to its Player (ADR-0005). The kinds are a closed list. */
	struct FPassive
	{
		TVariant<FEndGameScorePassive, FActionBonusPassive, FDieAdjustPassive, FEraEndIncomePassive> Effect;
	};

	/** A Great Person Passive: Acquire also from a Market Sector one away from the Action Die value, 6 and 1 next to each other. */
	struct FAcquireFromNeighboringSector
	{
	};

	/** A Great Person Passive: one more Holding Area slot. */
	struct FExtraHoldingAreaSlot
	{
	};

	/** A Great Person Passive: a Golden Age also when the two Action Dice are one apart, 6 and 1 next to each other. */
	struct FGoldenAgeOnNeighboringDice
	{
	};

	/** A Great Person Passive: Settlements, the Capital included, need be only two hexes apart instead of three. */
	struct FSettlementsTwoApart
	{
	};

	/**
	 * A Great Person's Passive: an exception to a rule that applies to its Player while the Great Person is kept in
	 * their Pantheon (ADR-0006). The kinds are a closed list; a Terrain exception (FTerrainException) carries its
	 * category and Terrain. Only a Great Person with one can be kept.
	 */
	struct FGreatPersonPassive
	{
		TVariant<FAcquireFromNeighboringSector, FExtraHoldingAreaSlot, FTerrainException, FGoldenAgeOnNeighboringDice, FSettlementsTwoApart> Kind;
	};

	/** A Great Person's one-time effect, used at once instead of keeping it (ADR-0006). The kinds are a closed list. */
	enum class EGreatPersonOneShot : uint8
	{
		/** Advances its Player one place on the Play Order Track and keeps them on top of it until they leave it (ADR-0007). */
		AdvanceAndKeepOnTop,
	};

	/** The Trait of every Livestock (Cattle, Sheep, Horses are below it): Built only outside every City Ring. */
	inline const FName LivestockTrait = TEXT("Tile.Trait.Livestock");

	/** The rules-relevant definition of a tile type, converted from its content DataAsset (ADR-0002). */
	struct FTileSpec
	{
		/** Identifies the tile's content definition; copied onto every FPlacedTile Built from it. */
		FName TileId;
		ETileCategory Category = ETileCategory::Development;
		/** The Terrain the tile may be Built on. */
		TArray<ETerrain> AllowedTerrain;
		int32 BaseVictoryPoints = 0;
		FResources Cost;
		/** For a Development: resources it produces for its Player at the end of every Era while it is placed. Ignored for other tiles. */
		FResources Production;
		/** The resources of the tile's Build Effect: what the Player gains once, when the tile is Built. */
		FResources BuildEffect;
		/** The Free Actions of the tile's Build Effect: how many the Player gains, 0 or more, when the tile is Built. */
		int32 FreeActions = 0;
		/** The limited Builds of the tile's Build Effect (ADR-0010): how many the Player gains, 0 or more, when the tile is Built. */
		int32 LimitedBuilds = 0;
		/** The limited Sells of the tile's Build Effect: how many the Player gains, 0 or more, when the tile is Built (ADR-0010). */
		int32 LimitedSells = 0;
		/**
		 * The limited Acquire of the tile's Build Effect (ADR-0010): of a tile matching any one of these, from any Market
		 * Sector, without an Action Die. Empty when the Build Effect grants none.
		 */
		TArray<FTileCondition> LimitedAcquireTargets;
		/** The Traits the limited Acquire never takes, even of a tile LimitedAcquireTargets match. */
		TArray<FName> LimitedAcquireExcludedTraits;
		/** Whether the tile's Build Effect advances its Player one place on the Play Order Track (ADR-0007). */
		bool bAdvancesOnPlayOrderTrack = false;
		/** Whether the tile's Build Effect takes every Ware of a Storehouse Sector the Player chooses into their Stockpile: a Ship's. */
		bool bTakesStorehouseSector = false;
		/** For a Wonder: how many empty neighboring hexes it gives an Upgrade mark when Built, 1 or 2 (ADR-0006). 0 for other tiles. */
		int32 UpgradeMarks = 0;
		int32 Culture = 0;
		int32 Science = 0;
		/** What the tile adds to its Player's Military while placed: Barracks, Walls and some Wonders have it. */
		int32 Military = 0;
		/** What the tile adds to its Player's Culture, Science or Military for each neighboring hex of a Terrain. */
		TArray<FNeighborTerrainValue> NeighborTerrainValues;
		TArray<FAdjacencyBonus> AdjacencyBonuses;
		/**
		 * The tile's Traits (Tile.Trait.* tag names), which Passives can count. A Trait's parents below Tile.Trait are
		 * listed too, so a tile with Tile.Trait.Livestock.Cattle also has Tile.Trait.Livestock.
		 */
		TArray<FName> Traits;
		/** What the tile applies to its Player while placed, if anything. Several tiles of one type apply it once. */
		TOptional<FPassive> Passive;
		/** For a Great Person: its Passive, if it has one, which lets it be kept in a Pantheon. Unset for other tiles. */
		TOptional<FGreatPersonPassive> GreatPersonPassive;
		/** For a Great Person: its one-time effect, if it has one, which lets it be used at once. Unset for other tiles. */
		TOptional<EGreatPersonOneShot> GreatPersonOneShot;

		bool AllowsTerrain(ETerrain Terrain) const { return AllowedTerrain.Contains(Terrain); }
		/** Whether the tile is a Livestock: it has the Livestock Trait (any animal below it brings it along). */
		bool IsLivestock() const { return Traits.Contains(LivestockTrait); }
	};

	/** Finds the rules of a tile type by its tile id; unset if there is no such type (as for the Capital). */
	using FTileSpecLookup = TFunctionRef<TOptional<FTileSpec>(FName TileId)>;
}
