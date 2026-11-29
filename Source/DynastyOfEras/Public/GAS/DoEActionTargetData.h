#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "Rules/DoEHex.h"
#include "DoEActionTargetData.generated.h"

/**
 * The arguments of one action request (ADR-0004): which Action Die pays for it, and
 * optionally a Market Sector, a Holding Area slot and a target hex. It travels from the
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

	/** The Action Die paying for the action: 1 or 2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action")
	uint8 ActionDie = 1;

	/** Market Sector 1–6, or 0 when the action names none. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action")
	uint8 MarketSector = 0;

	/** Holding Area slot 1–3, or 0 when the action names none. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Action")
	uint8 HoldingAreaSlot = 0;

	bool HasMarketSector() const { return MarketSector != 0; }
	bool HasHoldingAreaSlot() const { return HoldingAreaSlot != 0; }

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
