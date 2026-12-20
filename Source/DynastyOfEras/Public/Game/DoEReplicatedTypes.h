#pragma once

#include "CoreMinimal.h"
#include "Data/DoEDataTypes.h"
#include "Data/DoETerritoryMapDefinition.h"
#include "Rules/DoETerritory.h"
#include "Rules/DoEWares.h"
#include "DoEReplicatedTypes.generated.h"

class ADoEPlayerState;

/**
 * Replicated mirrors of the pure rule-core board state (ADR-0004), after the final results' own types. The server rebuilds them from the rule-core state
 * after every change; clients convert them back to use the same rules (such as finding the hexes a tile can be Built on).
 */

/** Where a Player's Victory Points came from. Every change of Victory Points in a game counts for exactly one source. */
UENUM(BlueprintType)
enum class EDoEVictoryPointSource : uint8
{
	/** Builds: base Victory Points, Adjacency Bonuses and the Leader bonus. */
	Build,
	CityCompletion,
	EraPioneer,
	/** Sells, and the action bonus Passives of any action. */
	Action,
	/** Culture places at the end of each Era. */
	EraEnd,
	/** End-game scoring Passives and leftover Gold. */
	EndGame,
	/** Losses to Barbarians: 0 or less. */
	Barbarians,
};

/** A Player's Victory Points by source. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEVictoryPointBreakdown
{
	GENERATED_BODY()

	static constexpr int32 NumSources = static_cast<int32>(EDoEVictoryPointSource::Barbarians) + 1;

	FDoEVictoryPointBreakdown() { VictoryPoints.SetNumZeroed(NumSources); }

	int32 Get(EDoEVictoryPointSource Source) const { return VictoryPoints[static_cast<int32>(Source)]; }
	void Add(EDoEVictoryPointSource Source, int32 Amount) { VictoryPoints[static_cast<int32>(Source)] += Amount; }

	/** Every source added up. */
	int32 Total() const
	{
		int32 Sum = 0;
		for (const int32 Amount : VictoryPoints)
		{
			Sum += Amount;
		}
		return Sum;
	}

	/** The Victory Points of each source, indexed by EDoEVictoryPointSource. */
	UPROPERTY(BlueprintReadOnly, Category = "Victory Points")
	TArray<int32> VictoryPoints;
};

/**
 * One Player's line in the final results. It holds everything the result screen shows, so a line outlives its Player
 * leaving and never mixes values that replicated at different times.
 */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEFinalResult
{
	GENERATED_BODY()

	/** Null on a machine once the Player has left the game. */
	UPROPERTY(BlueprintReadOnly, Category = "Victory Points")
	TObjectPtr<ADoEPlayerState> Player;

	UPROPERTY(BlueprintReadOnly, Category = "Victory Points")
	FString PlayerName;

	/** 1 for a winner. Players still tied after the tie-breaks share the higher place, and the places they fill are skipped. */
	UPROPERTY(BlueprintReadOnly, Category = "Victory Points")
	int32 Place = 0;

	bool IsWinner() const { return Place == 1; }

	UPROPERTY(BlueprintReadOnly, Category = "Victory Points")
	int32 VictoryPoints = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Victory Points")
	FDoEVictoryPointBreakdown Breakdown;

	/** The first tie-break. */
	UPROPERTY(BlueprintReadOnly, Category = "Victory Points")
	int32 CityCompletions = 0;

	/** Leftover Gold, the second tie-break. */
	UPROPERTY(BlueprintReadOnly, Category = "Victory Points")
	int32 Gold = 0;
};

/** One slot of a Player's Stockpile. Mirrors DoE::Rules::FStockpileSlot. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEStockpileSlot
{
	GENERATED_BODY()

	/** The Ware kind's id (its UDoEWareDefinition's name); None for an empty slot. */
	UPROPERTY(BlueprintReadOnly, Category = "Wares")
	FName WareType;

	/** The die number, 1 to 6, the Ware kind is Sold with; 0 for an empty slot. */
	UPROPERTY(BlueprintReadOnly, Category = "Wares")
	int32 Number = 0;

	/** How many Wares of the kind the slot holds; 0 for an empty slot. */
	UPROPERTY(BlueprintReadOnly, Category = "Wares")
	int32 Count = 0;

	bool operator==(const FDoEStockpileSlot& Other) const { return WareType == Other.WareType && Number == Other.Number && Count == Other.Count; }

	static FDoEStockpileSlot FromRules(const DoE::Rules::FStockpileSlot& Slot) { return { Slot.Type, Slot.Number, Slot.Count }; }
	DoE::Rules::FStockpileSlot ToRules() const { return { WareType, Number, Count }; }
};

/** One tile on a Territory hex. Mirrors DoE::Rules::FPlacedTile. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEPlacedTileState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	int32 Q = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	int32 R = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	FName TileId;

	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	EDoETileCategory Category = EDoETileCategory::Development;

	/** The Tile Value, 1 to 6; 0 for the Capital, which has none. */
	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	int32 TileValue = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	bool bCapital = false;

	/** Whether the tile has its Upgrade. */
	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	bool bUpgraded = false;
};

/** The Chop number of one Forest hex. Mirrors an entry of DoE::Rules::FTerritory::GetChopNumbers. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEChopNumberState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	int32 Q = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	int32 R = 0;

	/** The Action Die value, 1 to 6, a Chop of the hex needs. */
	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	int32 Number = 0;
};

/** A Player's Territory: its Terrain, its tiles and where the Leader stands. Mirrors DoE::Rules::FTerritory. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoETerritoryState
{
	GENERATED_BODY()

	/** Every hex of the Territory with its Terrain; empty before the Territory exists. */
	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	TArray<FDoEMapHex> Terrain;

	/** Every placed tile, the Capital included. */
	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	TArray<FDoEPlacedTileState> Tiles;

	/** Every hex with an Upgrade mark from a Wonder (X = Q, Y = R), empty or not: a tile Built there is upgraded. */
	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	TArray<FIntPoint> UpgradeMarks;

	/** The Chop number of every Forest hex, drawn at the start of the game and the same on every Territory. */
	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	TArray<FDoEChopNumberState> ChopNumbers;

	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	int32 LeaderQ = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Territory")
	int32 LeaderR = 0;

	static FDoETerritoryState FromRules(const DoE::Rules::FTerritory& Territory);

	/** The Territory this state describes; unset if it is empty or describes no valid Territory. */
	TOptional<DoE::Rules::FTerritory> ToRules() const;
};
