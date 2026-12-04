#pragma once

#include "CoreMinimal.h"
#include "Rules/DoEHex.h"

namespace DoE::Rules
{
	/** The land type of a Territory hex. */
	enum class ETerrain : uint8
	{
		Plains,
		Hills,
		River,
		Coast,
		Mountain,
		/** Carries a Chop number on every Territory (GLOSSARY: Chop). Last, so the values before it keep their numbers. */
		Forest,
	};

	/** The lowest and highest Chop number: the faces of an Action Die. */
	inline constexpr int32 MinChopNumber = 1;
	inline constexpr int32 MaxChopNumber = 6;

	/**
	 * The kind of a tile type. Every tile in the game has one, including a Great Person, which is
	 * one-use; whether it can be Built onto a Territory hex is a Build rule (#7), not decided here.
	 */
	enum class ETileCategory : uint8
	{
		Settlement,
		Development,
		Building,
		Wonder,
		GreatPerson,
		/** Built only on River or Coast; its Build Effect takes a Storehouse Sector's Wares into the Stockpile (GLOSSARY: Ship). */
		Ship,
	};

	/** A tile placed on a Territory hex. */
	struct FPlacedTile
	{
		FPlacedTile(FName InTileId, ETileCategory InCategory, int32 InTileValue)
			: TileId(InTileId), Category(InCategory), TileValue(InTileValue) {}

		/** The Capital every Player starts with: a Settlement with no Tile Value. */
		static FPlacedTile Capital()
		{
			FPlacedTile Tile(TEXT("Capital"), ETileCategory::Settlement);
			Tile.bCapital = true;
			return Tile;
		}

		/** Identifies the tile's content definition. */
		FName TileId;
		ETileCategory Category;
		/** The Action Die value recorded when the tile was Built. The Capital has none. */
		TOptional<int32> TileValue;
		bool bCapital = false;
		/** Whether the tile has its Upgrade. A tile is upgraded at most once; its Tile Value, hex and category stay. */
		bool bUpgraded = false;

	private:
		FPlacedTile(FName InTileId, ETileCategory InCategory) : TileId(InTileId), Category(InCategory) {}
	};

	/** The map definition a Territory is created from: the Terrain of every hex within radius 3 of the center. */
	struct FTerritoryMap
	{
		TMap<FHex, ETerrain> Terrain;
		/** The Chop number of Forest hexes, drawn once per game (DrawChopNumbers); a content map leaves it empty. */
		TMap<FHex, int32> ChopNumbers;
	};

	/**
	 * Draws a Chop number from MinChopNumber to MaxChopNumber for every Forest hex of Map, replacing any it had. Hexes are
	 * drawn in a fixed order, so the same stream draws the same numbers for the same map.
	 */
	DYNASTYOFERAS_API void DrawChopNumbers(FTerritoryMap& Map, FRandomStream& Random);

	/** A Player's Territory: a radius-3 hexagon of Terrain hexes, centered on (0, 0), and the tiles placed on it. */
	class DYNASTYOFERAS_API FTerritory
	{
	public:
		static constexpr int32 Radius = 3;

		static FHex Center() { return FHex(0, 0); }

		/**
		 * Creates the starting Territory with the Capital at the center. Unset if the map does not cover exactly the
		 * radius-3 hexagon, or gives a Chop number to a hex that is not Forest or outside MinChopNumber..MaxChopNumber.
		 */
		static TOptional<FTerritory> CreateInitial(const FTerritoryMap& Map);

		int32 NumHexes() const { return Terrain.Num(); }
		bool Contains(const FHex& Hex) const { return Terrain.Contains(Hex); }
		TOptional<ETerrain> GetTerrain(const FHex& Hex) const;
		/** The tile on a hex, or null if the hex is empty or off the Territory. */
		const FPlacedTile* GetTile(const FHex& Hex) const { return Tiles.Find(Hex); }
		/** Every placed tile, by hex, the Capital included. */
		const TMap<FHex, FPlacedTile>& GetTiles() const { return Tiles; }

		/** The Chop number of a Forest hex; unset for any other hex, or a Forest given none. */
		TOptional<int32> GetChopNumber(const FHex& Hex) const;
		/** Every Chop number, by hex. */
		const TMap<FHex, int32>& GetChopNumbers() const { return ChopNumbers; }

		/**
		 * Puts a tile on an empty Territory hex, upgraded if the hex has an Upgrade mark. Returns false, changing nothing,
		 * if the hex is off the Territory or occupied. Does not check Build rules.
		 */
		bool PlaceTile(const FHex& Hex, const FPlacedTile& Tile);

		/** The City Ring of the Settlement on a hex: its neighbors that lie on the Territory. Empty if the hex holds no Settlement. */
		TArray<FHex> CityRing(const FHex& SettlementHex) const;

		/** The number of hexes of the City Ring of the Settlement on a hex that have this Terrain; 0 if the hex holds no Settlement. */
		int32 CountCityRingTerrain(const FHex& SettlementHex, ETerrain InTerrain) const;

		/**
		 * Clears the Forest on a hex (a Chop): it becomes Plains and loses its Chop number. Returns false, changing nothing,
		 * for a hex that is not Forest or is off the Territory. Does not check the Chop rules (CheckChop).
		 */
		bool ChopForest(const FHex& Hex);

		/** The hex the Leader stands on: the Capital at first, then the hex of the last Build. */
		FHex GetLeaderHex() const { return LeaderHex; }

		/** Marks the tile on a hex as upgraded. Returns false, changing nothing, for an empty or off-Territory hex or an upgraded tile. */
		bool UpgradeTile(const FHex& Hex);

		/** Moves the Leader onto a hex holding a tile. Returns false, changing nothing, for an empty or off-Territory hex. */
		bool MoveLeader(const FHex& Hex);

		/**
		 * Gives a Territory hex an Upgrade mark (from a Wonder): a tile placed there later is upgraded, and the mark stays
		 * after that. Does not upgrade a tile already on the hex. Returns false, changing nothing, for an off-Territory or
		 * marked hex.
		 */
		bool MarkUpgrade(const FHex& Hex);
		bool HasUpgradeMark(const FHex& Hex) const { return UpgradeMarks.Contains(Hex); }
		/** Every hex with an Upgrade mark, empty or not. */
		const TSet<FHex>& GetUpgradeMarks() const { return UpgradeMarks; }

	private:
		FTerritory() = default;

		TMap<FHex, ETerrain> Terrain;
		TMap<FHex, FPlacedTile> Tiles;
		TSet<FHex> UpgradeMarks;
		TMap<FHex, int32> ChopNumbers;
		FHex LeaderHex = Center();
	};
}
