#include "GAS/DoEActionTargetData.h"

#include "UObject/CoreNet.h"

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

	// One bit per optional group, then only the groups that are present.
	uint8 bHasAdjustment = HasDieAdjustment();
	uint8 bHasSector = HasMarketSector();
	uint8 bHasTile = !MarketTile.IsNone();
	uint8 bHasSlot = HasHoldingAreaSlot();
	uint8 bHasHex = bHasTargetHex;
	uint8 bHasTrade = HasTrade();
	uint8 bHasChoice = GoldenAgeChoice != EDoEGoldenAgeChoice::None;
	uint8 bFree = bFreeAction;
	uint8 bHasGreatPersonChoice = GreatPersonChoice != EDoEGreatPersonChoice::None;
	uint8 bHasStorehouseSector = HasStorehouseSector();
	uint8 bHasKeptWareTypes = !KeptWareTypes.IsEmpty();
	uint8 bHasSoldWareKind = !SoldWareKind.IsNone();
	uint8 bHasGrowFood = GrowFood != 0;
	uint8 bHasTechnology = !TechnologyId.IsNone();
	uint8 bHasTileValue = TileValue != 0;
	uint8 bLimited = bLimitedAction;
	uint8 bHasDeclinedAction = DeclinedAction != EDoEPendingActionKind::FreeAction;
	for (uint8* Bit : { &bHasAdjustment, &bHasSector, &bHasTile, &bHasSlot, &bHasHex, &bHasTrade, &bHasChoice, &bFree,
		&bHasGreatPersonChoice, &bHasStorehouseSector, &bHasKeptWareTypes, &bHasSoldWareKind, &bHasGrowFood, &bHasTechnology, &bLimited,
		&bHasDeclinedAction, &bHasTileValue })
	{
		Ar.SerializeBits(Bit, 1);
	}

	if (Ar.IsLoading())
	{
		const uint8 Die = ActionDie;
		*this = FDoEActionTargetData();
		ActionDie = Die;
		bHasTargetHex = bHasHex != 0;
		bFreeAction = bFree != 0;
		bLimitedAction = bLimited != 0;
	}
	if (bHasAdjustment)
	{
		// Steps beyond what fits in a byte are invalid anyway; the rules reject anything past 3.
		int8 Steps = static_cast<int8>(FMath::Clamp(DieSteps, -128, 127));
		Ar << Steps;
		DieSteps = Steps;
	}
	if (bHasSector)
	{
		Ar << MarketSector;
	}
	if (bHasTile)
	{
		UPackageMap::StaticSerializeName(Ar, MarketTile);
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
	if (bHasTrade)
	{
		Ar << TradeFood;
		Ar << TradeMaterials;
		Ar << TradeLuxuries;
	}
	if (bHasChoice)
	{
		Ar << GoldenAgeChoice;
	}
	if (bFree)
	{
		Ar << FreeActionValue;
	}
	if (bHasGreatPersonChoice)
	{
		Ar << GreatPersonChoice;
	}
	if (bHasStorehouseSector)
	{
		Ar << StorehouseSector;
	}
	if (bHasKeptWareTypes)
	{
		// A valid request keeps three kinds; a few more travel too, so the rules, not the wire, refuse a wrong count.
		constexpr int32 MaxKeptWareTypes = 8;
		uint8 NumKept = static_cast<uint8>(FMath::Min(KeptWareTypes.Num(), MaxKeptWareTypes));
		Ar << NumKept;
		if (Ar.IsLoading())
		{
			if (NumKept > MaxKeptWareTypes)
			{
				Ar.SetError();
				NumKept = 0;
			}
			KeptWareTypes.SetNum(NumKept);
		}
		for (int32 Index = 0; Index < NumKept; ++Index)
		{
			UPackageMap::StaticSerializeName(Ar, KeptWareTypes[Index]);
		}
	}
	if (bHasSoldWareKind)
	{
		UPackageMap::StaticSerializeName(Ar, SoldWareKind);
	}
	if (bHasGrowFood)
	{
		Ar << GrowFood;
	}
	if (bHasTechnology)
	{
		UPackageMap::StaticSerializeName(Ar, TechnologyId);
	}
	if (bHasTileValue)
	{
		Ar << TileValue;
	}
	if (bHasDeclinedAction)
	{
		Ar << DeclinedAction;
	}

	bOutSuccess = !Ar.IsError();
	return true;
}

FString FDoEActionTargetData::ToString() const
{
	FString Result = FString::Printf(TEXT("ActionDie=%d"), ActionDie);
	if (HasDieAdjustment())
	{
		Result += FString::Printf(TEXT(" DieSteps=%d"), DieSteps);
	}
	if (bFreeAction)
	{
		Result += FString::Printf(TEXT(" FreeAction=%d"), FreeActionValue);
	}
	if (TileValue != 0)
	{
		Result += FString::Printf(TEXT(" TileValue=%d"), TileValue);
	}
	if (bLimitedAction)
	{
		Result += TEXT(" LimitedAction");
	}
	if (DeclinedAction != EDoEPendingActionKind::FreeAction)
	{
		Result += TEXT(" Declined=") + StaticEnum<EDoEPendingActionKind>()->GetNameStringByValue(static_cast<int64>(DeclinedAction));
	}
	if (HasMarketSector())
	{
		Result += FString::Printf(TEXT(" MarketSector=%d"), MarketSector);
	}
	if (!MarketTile.IsNone())
	{
		Result += FString::Printf(TEXT(" MarketTile=%s"), *MarketTile.ToString());
	}
	if (HasHoldingAreaSlot())
	{
		Result += FString::Printf(TEXT(" HoldingAreaSlot=%d"), HoldingAreaSlot);
	}
	if (bHasTargetHex)
	{
		Result += FString::Printf(TEXT(" TargetHex=(%d, %d)"), TargetHexQ, TargetHexR);
	}
	if (HasStorehouseSector())
	{
		Result += FString::Printf(TEXT(" StorehouseSector=%d"), StorehouseSector);
	}
	if (!KeptWareTypes.IsEmpty())
	{
		Result += TEXT(" KeptWareTypes=") + FString::JoinBy(KeptWareTypes, TEXT(","), [](FName Type) { return Type.ToString(); });
	}
	if (!SoldWareKind.IsNone())
	{
		Result += TEXT(" SoldWareKind=") + SoldWareKind.ToString();
	}
	if (HasTrade())
	{
		Result += FString::Printf(TEXT(" Trade=%d/%d/%d"), TradeFood, TradeMaterials, TradeLuxuries);
	}
	if (GrowFood != 0)
	{
		Result += FString::Printf(TEXT(" GrowFood=%d"), GrowFood);
	}
	if (GoldenAgeChoice != EDoEGoldenAgeChoice::None)
	{
		Result += GoldenAgeChoice == EDoEGoldenAgeChoice::Gold ? TEXT(" GoldenAge=Gold") : TEXT(" GoldenAge=BonusLap");
	}
	if (GreatPersonChoice != EDoEGreatPersonChoice::None)
	{
		Result += TEXT(" GreatPerson=") + StaticEnum<EDoEGreatPersonChoice>()->GetNameStringByValue(static_cast<int64>(GreatPersonChoice));
	}
	if (!TechnologyId.IsNone())
	{
		Result += TEXT(" Technology=") + TechnologyId.ToString();
	}
	return Result;
}
