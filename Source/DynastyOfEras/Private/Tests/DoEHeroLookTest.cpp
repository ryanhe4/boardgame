#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Data/DoELeaderDefinition.h"
#include "NiagaraSystem.h"

namespace
{
	const TCHAR* HeroLookPath = TEXT("/Game/Data/Leaders/DA_Leader_Warrior.DA_Leader_Warrior");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEHeroDissolveAndTeleportTest, "DynastyOfEras.Data.LeaderDefinition.HeroHasDissolveAndTeleportEffect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEHeroDissolveAndTeleportTest::RunTest(const FString& Parameters)
{
	const UDoELeaderDefinition* Hero = LoadObject<UDoELeaderDefinition>(nullptr, HeroLookPath);
	if (!TestNotNull(TEXT("The Hero look loads"), Hero))
	{
		return false;
	}
	// MF_ComputeCombatHitDissolveFX's parameter, wired into the Hero's and its weapon's committed materials.
	TestEqual(TEXT("The Hero dissolves through DissolveAmount"), Hero->DissolveParameter, FName(TEXT("DissolveAmount")));
	TestEqual(TEXT("The Hero teleports with NS_LeaderTeleport"), Hero->TeleportEffect.ToSoftObjectPath(),
		FSoftObjectPath(TEXT("/Game/Board/FX/NS_LeaderTeleport.NS_LeaderTeleport")));
	// The effect is committed (not under the third-party folder), so every clone can load it.
	TestNotNull(TEXT("The teleport effect loads"), Hero->TeleportEffect.LoadSynchronous());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEHeroDiceRollMontageTest, "DynastyOfEras.Data.LeaderDefinition.HeroHasADiceRollMontage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEHeroDiceRollMontageTest::RunTest(const FString& Parameters)
{
	const UDoELeaderDefinition* Hero = LoadObject<UDoELeaderDefinition>(nullptr, HeroLookPath);
	if (!TestNotNull(TEXT("The Hero look loads"), Hero))
	{
		return false;
	}
	TestFalse(TEXT("The Hero has a dice roll montage"), Hero->DiceRollMontage.IsNull());
	// Path only: the montage plays a third-party animation, so a clone without that folder cannot load it fully.
	TestEqual(TEXT("The Hero strikes the dice with AM_Hero_DiceStrike"), Hero->DiceRollMontage.ToSoftObjectPath(),
		FSoftObjectPath(TEXT("/Game/Data/Leaders/AM_Hero_DiceStrike.AM_Hero_DiceStrike")));
	return true;
}

#endif
