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
	/** Every field set: die 2, Market Sector 6, Holding Area slot 3, a hex with negative coordinates. */
	FDoEActionTargetData MakeFullTargetData()
	{
		FDoEActionTargetData Data;
		Data.ActionDie = 2;
		Data.MarketSector = 6;
		Data.HoldingAreaSlot = 3;
		Data.SetTargetHex(FHex(-2, 5));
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
