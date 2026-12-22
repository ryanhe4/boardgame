#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "Game/DoEPendingActionKind.h"
#include "Rules/DoEHex.h"
#include "DoEActionTargetData.generated.h"

/** How a Player takes a pending Golden Age. */
UENUM(BlueprintType)
enum class EDoEGoldenAgeChoice : uint8
{
	None,
	/** Take 2 Gold now. */
	Gold,
	/** Take a turn in this Round's Bonus Lap. */
	BonusLap,
};

/** What a Player does with the Great Person they have to choose for. Mirrors DoE::Rules::EGreatPersonChoice. */
UENUM(BlueprintType)
enum class EDoEGreatPersonChoice : uint8
{
	None,
	/** Spend it for a fixed amount of Gold. */
	Gold,
	/** Spend it for a fixed amount of Population. */
	Population,
	/** Keep it in the Pantheon for its Passive. */
	Pantheon,
	/** Use its one-time effect at once. */
	UseNow,
};

/**
 * The arguments of one action request (ADR-0004): which Action Die pays for it and how it is
 * adjusted first (or that a Free Action with a chosen value pays instead), and optionally a Market Sector and tile, a Holding Area slot, a target hex, a Storehouse Sector and the Ware kinds to keep, the Ware kind to sell,
 * the goods to Trade, the Food a Grow spends, a Golden Age choice and a Great Person choice. Each action reads only the fields it needs. It travels from the
 * client in the PlayerController Server RPC and reaches the action Ability in the
 * gameplay event's TargetData, so it serializes itself for the network.
 *
 * Numbered fields use 0 for "not given", since Action Dice, Market Sectors and Holding
 * Area slots are all numbered from 1. Ranges are not checked here; the action rules do that.
 */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEActionTargetData : public FGameplayAbilityTargetData
{
	GENERATED_BODY()

	/** The Action Die paying for the action: 1 or 2, or 0 when not given. An action that an Action Die pays for is then refused. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action")
	uint8 ActionDie = 0;

	/**
	 * Steps to adjust the Action Die before it pays, + up and - down, wrapping 6 and 1; at most DoE::Rules::MaxDieSteps
	 * either way. Each step costs Population: Gold never adjusts a die.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action")
	int32 DieSteps = 0;

	/**
	 * Spend one of the Player's Free Actions instead of an Action Die: the action is judged with FreeActionValue as its
	 * die value. ActionDie is then ignored, and a die adjustment is refused.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action|Free Action")
	bool bFreeAction = false;

	/** The die value 1–6 the Player chose for a Free Action. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action|Free Action")
	uint8 FreeActionValue = 0;

	/**
	 * The Tile Value 1-6 the Player chose for the tile a limited Build places (ADR-0010), or 0 when the action names none.
	 * Other actions ignore it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action|Limited Build")
	uint8 TileValue = 0;

	/**
	 * Spend one of the Player's pending limited actions of this action's kind (a Build Effect's limited Acquire, Build or
	 * Sell, ADR-0010) instead of an Action Die. ActionDie is then ignored, and a die adjustment is refused.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action|Limited Action")
	bool bLimitedAction = false;

	/** The kind of pending action a decline (Event.Action.DeclinePendingAction) discards. Other actions ignore it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action|Limited Action")
	EDoEPendingActionKind DeclinedAction = EDoEPendingActionKind::FreeAction;

	/** Market Sector 1–6, or 0 when the action names none. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action")
	uint8 MarketSector = 0;

	/** The tile id to Acquire from the Market Sector, or None. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action")
	FName MarketTile;

	/** Holding Area slot 1–3, or 0 when the action names none: the tile to Build, or the tile an Acquire discards. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action")
	uint8 HoldingAreaSlot = 0;

	/** Storehouse Sector 1–6 whose Wares a Ship's Build Effect takes, or 0 when the action names none. Other Builds ignore it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action")
	uint8 StorehouseSector = 0;

	/**
	 * The Ware kinds a Ship's Build keeps in the Stockpile when the Sector's Wares and the held ones make more than
	 * three kinds: exactly three of them (FStockpile::IsValidKept). Empty when the action names none, as it must when
	 * every type fits. Other actions ignore it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action")
	TArray<FName> KeptWareTypes;

	/**
	 * The one Ware kind a Sell sells, every Ware of it: a kind held in the Stockpile whose number is the Action Die value.
	 * None when the action names none. Other actions ignore it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action")
	FName SoldWareKind;

	/** Goods a Trade converts into Gold. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action|Trade")
	uint8 TradeFood = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action|Trade")
	uint8 TradeMaterials = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action|Trade")
	uint8 TradeLuxuries = 0;

	/**
	 * Food a Grow spends on top of its fixed Population, each for one more Population: 0 to DoE::Rules::MaxGrowFood.
	 * Other actions ignore it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action|Grow")
	uint8 GrowFood = 0;

	/** How a Golden Age claim takes the Golden Age. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action")
	EDoEGoldenAgeChoice GoldenAgeChoice = EDoEGoldenAgeChoice::None;

	/** What a Great Person choice does with the Great Person. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action")
	EDoEGreatPersonChoice GreatPersonChoice = EDoEGreatPersonChoice::None;

	/** The Technology a Technology choice learns, by id; None when the action names none. Other actions ignore it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action|Technology")
	FName TechnologyId;

	bool HasMarketSector() const { return MarketSector != 0; }
	bool HasHoldingAreaSlot() const { return HoldingAreaSlot != 0; }
	bool HasStorehouseSector() const { return StorehouseSector != 0; }
	bool HasDieAdjustment() const { return DieSteps != 0; }
	bool HasTrade() const { return TradeFood != 0 || TradeMaterials != 0 || TradeLuxuries != 0; }

	TOptional<DoE::Rules::FHex> GetTargetHex() const;
	void SetTargetHex(const DoE::Rules::FHex& Hex);
	void ClearTargetHex();

	/** Wraps a copy of this data in a handle, ready for the action entry point or the Server RPC. */
	FGameplayAbilityTargetDataHandle MakeHandle() const;

	/** The first FDoEActionTargetData in Handle, or null when it holds none. */
	static const FDoEActionTargetData* FromHandle(const FGameplayAbilityTargetDataHandle& Handle);

	bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess);

	virtual UScriptStruct* GetScriptStruct() const override { return StaticStruct(); }
	virtual FString ToString() const override;

private:
	/** Axial coordinates of the target hex (DoE::Rules::FHex), valid only when bHasTargetHex. */
	UPROPERTY()
	bool bHasTargetHex = false;

	UPROPERTY()
	int32 TargetHexQ = 0;

	UPROPERTY()
	int32 TargetHexR = 0;
};

template<>
struct TStructOpsTypeTraits<FDoEActionTargetData> : public TStructOpsTypeTraitsBase2<FDoEActionTargetData>
{
	enum
	{
		// Required for FGameplayAbilityTargetDataHandle to net serialize this type.
		WithNetSerializer = true
	};
};
