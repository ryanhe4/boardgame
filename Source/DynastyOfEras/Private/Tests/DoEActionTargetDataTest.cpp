#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "GAS/DoEActionTargetData.h"
#include "Serialization/BitReader.h"
#include "Serialization/BitWriter.h"
#include "DoEActionTestWorld.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEActionTestWorld;

namespace
{
	/** Every field set: die 2 adjusted down two, Market Sector 6
	 * and its tile, Holding Area slot 3, a hex with negative coordinates, a Trade for Victory Points, a Golden Age choice and a Free Action valued 5. */
	FDoEActionTargetData MakeFullTargetData()
	{
		FDoEActionTargetData Data;
		Data.ActionDie = 2;
		Data.DieSteps = -2;
		Data.MarketSector = 6;
		Data.MarketTile = TEXT("Mine");
		Data.HoldingAreaSlot = 3;
		Data.SetTargetHex(FHex(-2, 5));
		Data.TradeFood = 1;
		Data.TradeMaterials = 2;
		Data.TradeLuxuries = 3;
		Data.TradeFor = EDoETradeFor::VictoryPoints;
		Data.GoldenAgeChoice = EDoEGoldenAgeChoice::BonusLap;
		Data.bFreeAction = true;
		Data.FreeActionValue = 5;
		Data.GreatPersonChoice = EDoEGreatPersonChoice::Population;
		Data.StorehouseSector = 4;
		Data.KeptWareTypes = { TEXT("Ware1A"), TEXT("Ware6B"), TEXT("Ware3A") };
		Data.SoldWareKind = TEXT("Ware4B");
		Data.GrowFood = 2;
		Data.TechnologyId = TEXT("Pottery");
		return Data;
	}

	/** Only the required field: die 1, no Market Sector, no Holding Area slot, no target hex. */
	FDoEActionTargetData MakeMinimalTargetData()
	{
		FDoEActionTargetData Data;
		Data.ActionDie = 1;
		return Data;
	}

	void TestFullTargetData(FAutomationTestBase& Test, const FString& Where, const FDoEActionTargetData* Data)
	{
		if (!Test.TestNotNull(Where + TEXT(": target data is present"), Data))
		{
			return;
		}
		Test.TestEqual(Where + TEXT(": Action Die"), Data->ActionDie, uint8(2));
		Test.TestTrue(Where + TEXT(": has a Market Sector"), Data->HasMarketSector());
		Test.TestEqual(Where + TEXT(": Market Sector"), Data->MarketSector, uint8(6));
		Test.TestTrue(Where + TEXT(": has a Holding Area slot"), Data->HasHoldingAreaSlot());
		Test.TestEqual(Where + TEXT(": Holding Area slot"), Data->HoldingAreaSlot, uint8(3));
		const TOptional<FHex> Hex = Data->GetTargetHex();
		if (Test.TestTrue(Where + TEXT(": has a target hex"), Hex.IsSet()))
		{
			Test.TestTrue(Where + TEXT(": target hex is (-2, 5)"), Hex.GetValue() == FHex(-2, 5));
		}
		Test.TestEqual(Where + TEXT(": die steps"), Data->DieSteps, -2);
		Test.TestEqual(Where + TEXT(": Market tile"), Data->MarketTile, FName(TEXT("Mine")));
		Test.TestEqual(Where + TEXT(": Trade Food"), Data->TradeFood, uint8(1));
		Test.TestEqual(Where + TEXT(": Trade Materials"), Data->TradeMaterials, uint8(2));
		Test.TestEqual(Where + TEXT(": Trade Luxuries"), Data->TradeLuxuries, uint8(3));
		Test.TestTrue(Where + TEXT(": Trade for Victory Points"), Data->TradeFor == EDoETradeFor::VictoryPoints);
		Test.TestTrue(Where + TEXT(": Golden Age choice"), Data->GoldenAgeChoice == EDoEGoldenAgeChoice::BonusLap);
		Test.TestTrue(Where + TEXT(": is a Free Action"), Data->bFreeAction);
		Test.TestEqual(Where + TEXT(": Free Action value"), Data->FreeActionValue, uint8(5));
		Test.TestTrue(Where + TEXT(": Great Person choice"), Data->GreatPersonChoice == EDoEGreatPersonChoice::Population);
		Test.TestEqual(Where + TEXT(": Storehouse Sector"), Data->StorehouseSector, uint8(4));
		Test.TestTrue(Where + TEXT(": kept Ware kinds, in order"),
			Data->KeptWareTypes == TArray<FName>{ TEXT("Ware1A"), TEXT("Ware6B"), TEXT("Ware3A") });
		Test.TestEqual(Where + TEXT(": Ware kind to sell"), Data->SoldWareKind, FName(TEXT("Ware4B")));
		Test.TestEqual(Where + TEXT(": Food a Grow spends"), Data->GrowFood, uint8(2));
		Test.TestEqual(Where + TEXT(": Technology"), Data->TechnologyId, FName(TEXT("Pottery")));
	}

	void TestMinimalTargetData(FAutomationTestBase& Test, const FString& Where, const FDoEActionTargetData* Data)
	{
		if (!Test.TestNotNull(Where + TEXT(": target data is present"), Data))
		{
			return;
		}
		Test.TestEqual(Where + TEXT(": Action Die"), Data->ActionDie, uint8(1));
		Test.TestFalse(Where + TEXT(": no Market Sector"), Data->HasMarketSector());
		Test.TestFalse(Where + TEXT(": no Holding Area slot"), Data->HasHoldingAreaSlot());
		Test.TestFalse(Where + TEXT(": no target hex"), Data->GetTargetHex().IsSet());
		Test.TestEqual(Where + TEXT(": no die steps"), Data->DieSteps, 0);
		Test.TestTrue(Where + TEXT(": no Market tile"), Data->MarketTile.IsNone());
		Test.TestEqual(Where + TEXT(": no Trade goods"), Data->TradeFood + Data->TradeMaterials + Data->TradeLuxuries, 0);
		Test.TestTrue(Where + TEXT(": Trade for Gold by default"), Data->TradeFor == EDoETradeFor::Gold);
		Test.TestTrue(Where + TEXT(": no Golden Age choice"), Data->GoldenAgeChoice == EDoEGoldenAgeChoice::None);
		Test.TestFalse(Where + TEXT(": not a Free Action"), Data->bFreeAction);
		Test.TestEqual(Where + TEXT(": no Free Action value"), Data->FreeActionValue, uint8(0));
		Test.TestTrue(Where + TEXT(": no Great Person choice"), Data->GreatPersonChoice == EDoEGreatPersonChoice::None);
		Test.TestFalse(Where + TEXT(": no Storehouse Sector"), Data->HasStorehouseSector());
		Test.TestTrue(Where + TEXT(": no kept Ware kinds"), Data->KeptWareTypes.IsEmpty());
		Test.TestTrue(Where + TEXT(": no Ware kind to sell"), Data->SoldWareKind.IsNone());
		Test.TestEqual(Where + TEXT(": no Food for a Grow"), Data->GrowFood, uint8(0));
		Test.TestTrue(Where + TEXT(": no Technology"), Data->TechnologyId.IsNone());
	}

	/** Sends the handle across a bit stream the way an RPC parameter travels, and reads it back. */
	FGameplayAbilityTargetDataHandle NetRoundTrip(FAutomationTestBase& Test, FGameplayAbilityTargetDataHandle Handle)
	{
		FBitWriter Writer(0, true);
		bool bWriteOk = false;
		Handle.NetSerialize(Writer, nullptr, bWriteOk);
		Test.TestTrue(TEXT("Writing succeeds"), bWriteOk && !Writer.IsError());

		FBitReader Reader(Writer.GetData(), Writer.GetNumBits());
		FGameplayAbilityTargetDataHandle Received;
		bool bReadOk = false;
		Received.NetSerialize(Reader, nullptr, bReadOk);
		Test.TestTrue(TEXT("Reading succeeds"), bReadOk && !Reader.IsError());
		Test.TestEqual(TEXT("Every written bit is read"), Reader.GetPosBits(), Writer.GetNumBits());
		return Received;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionTargetDataReachesAbilityTest, "DynastyOfEras.GAS.ActionTargetData.ReachesAbility",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionTargetDataReachesAbilityTest::RunTest(const FString& Parameters)
{
	FDoEActionTestWorld Test;
	Test.StartTurn();

	UDoETestTargetDataAbility::ResetReceived();
	const FDoEActionResult Full = Test.PlayerState->HandleActionOnServer(DoE::Tags::Event_Action_Build, MakeFullTargetData().MakeHandle());
	TestTrue(TEXT("The action with full target data activates the Ability"), Full.IsActivated());
	TestFullTargetData(*this, TEXT("Full, inside the Ability"), UDoETestTargetDataAbility::GetReceived());

	UDoETestTargetDataAbility::ResetReceived();
	const FDoEActionResult Minimal = Test.PlayerState->HandleActionOnServer(DoE::Tags::Event_Action_Build, MakeMinimalTargetData().MakeHandle());
	TestTrue(TEXT("The action with empty optional fields activates the Ability"), Minimal.IsActivated());
	TestMinimalTargetData(*this, TEXT("Minimal, inside the Ability"), UDoETestTargetDataAbility::GetReceived());

	UDoETestTargetDataAbility::ResetReceived();
	const FDoEActionResult None = Test.PlayerState->HandleActionOnServer(DoE::Tags::Event_Action_Build);
	TestTrue(TEXT("The action without target data still activates the Ability"), None.IsActivated());
	TestNull(TEXT("Without target data the Ability reads none"), UDoETestTargetDataAbility::GetReceived());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionTargetDataDropsForeignTest, "DynastyOfEras.GAS.ActionTargetData.DropsOtherTargetDataTypes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionTargetDataDropsForeignTest::RunTest(const FString& Parameters)
{
	FDoEActionTestWorld Test;
	Test.StartTurn();

	// A client may put any target data subtype in the RPC; only action target data may reach an Ability.
	FGameplayAbilityTargetDataHandle Mixed(new FGameplayAbilityTargetData_SingleTargetHit());
	Mixed.Append(MakeFullTargetData().MakeHandle());
	Mixed.Add(new FGameplayAbilityTargetData_ActorArray());

	UDoETestTargetDataAbility::ResetReceived();
	const FDoEActionResult Result = Test.PlayerState->HandleActionOnServer(DoE::Tags::Event_Action_Build, Mixed);
	TestTrue(TEXT("The action still activates the Ability"), Result.IsActivated());
	TestEqual(TEXT("Only the action target data entry reaches the Ability"), UDoETestTargetDataAbility::GetReceivedCount(), 1);
	TestFullTargetData(*this, TEXT("Mixed, inside the Ability"), UDoETestTargetDataAbility::GetReceived());

	UDoETestTargetDataAbility::ResetReceived();
	const FDoEActionResult OnlyForeign = Test.PlayerState->HandleActionOnServer(DoE::Tags::Event_Action_Build,
		FGameplayAbilityTargetDataHandle(new FGameplayAbilityTargetData_SingleTargetHit()));
	TestTrue(TEXT("An action with only foreign target data still activates the Ability"), OnlyForeign.IsActivated());
	TestEqual(TEXT("No foreign entry reaches the Ability"), UDoETestTargetDataAbility::GetReceivedCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionTargetDataNetRoundTripTest, "DynastyOfEras.GAS.ActionTargetData.NetRoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionTargetDataNetRoundTripTest::RunTest(const FString& Parameters)
{
	const FGameplayAbilityTargetDataHandle Full = NetRoundTrip(*this, MakeFullTargetData().MakeHandle());
	TestFullTargetData(*this, TEXT("Full, after the round trip"), FDoEActionTargetData::FromHandle(Full));

	const FGameplayAbilityTargetDataHandle Minimal = NetRoundTrip(*this, MakeMinimalTargetData().MakeHandle());
	TestMinimalTargetData(*this, TEXT("Minimal, after the round trip"), FDoEActionTargetData::FromHandle(Minimal));
	return true;
}

#endif
