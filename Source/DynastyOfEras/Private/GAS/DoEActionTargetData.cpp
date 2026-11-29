#include "GAS/DoEActionTargetData.h"

using DoE::Rules::FHex;

TOptional<FHex> FDoEActionTargetData::GetTargetHex() const
{
	return bHasTargetHex ? TOptional<FHex>(FHex(TargetHexQ, TargetHexR)) : TOptional<FHex>();
}

void FDoEActionTargetData::SetTargetHex(const FHex& Hex)
{
	bHasTargetHex = true;
	TargetHexQ = Hex.Q;
	TargetHexR = Hex.R;
}

void FDoEActionTargetData::ClearTargetHex()
{
	bHasTargetHex = false;
	TargetHexQ = 0;
	TargetHexR = 0;
}

FGameplayAbilityTargetDataHandle FDoEActionTargetData::MakeHandle() const
{
	// The handle takes ownership of the heap copy.
	return FGameplayAbilityTargetDataHandle(new FDoEActionTargetData(*this));
}

const FDoEActionTargetData* FDoEActionTargetData::FromHandle(const FGameplayAbilityTargetDataHandle& Handle)
{
	for (int32 Index = 0; Index < Handle.Num(); ++Index)
	{
		const FGameplayAbilityTargetData* Data = Handle.Get(Index);
		if (Data && Data->GetScriptStruct()->IsChildOf(StaticStruct()))
		{
			return static_cast<const FDoEActionTargetData*>(Data);
		}
	}
	return nullptr;
}

bool FDoEActionTargetData::NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess)
{
	Ar << ActionDie;

	// One bit per optional field, then only the fields that are present.
	uint8 bHasSector = HasMarketSector();
	uint8 bHasSlot = HasHoldingAreaSlot();
	uint8 bHasHex = bHasTargetHex;
	Ar.SerializeBits(&bHasSector, 1);
	Ar.SerializeBits(&bHasSlot, 1);
	Ar.SerializeBits(&bHasHex, 1);

	if (Ar.IsLoading())
	{
		MarketSector = 0;
		HoldingAreaSlot = 0;
		ClearTargetHex();
		bHasTargetHex = bHasHex != 0;
	}
	if (bHasSector)
	{
		Ar << MarketSector;
	}
	if (bHasSlot)
	{
		Ar << HoldingAreaSlot;
	}
	if (bHasHex)
	{
		Ar << TargetHexQ;
		Ar << TargetHexR;
	}

	bOutSuccess = !Ar.IsError();
	return true;
}

FString FDoEActionTargetData::ToString() const
{
	FString Result = FString::Printf(TEXT("ActionDie=%d"), ActionDie);
	if (HasMarketSector())
	{
		Result += FString::Printf(TEXT(" MarketSector=%d"), MarketSector);
	}
	if (HasHoldingAreaSlot())
	{
		Result += FString::Printf(TEXT(" HoldingAreaSlot=%d"), HoldingAreaSlot);
	}
	if (bHasTargetHex)
	{
		Result += FString::Printf(TEXT(" TargetHex=(%d, %d)"), TargetHexQ, TargetHexR);
	}
	return Result;
}
