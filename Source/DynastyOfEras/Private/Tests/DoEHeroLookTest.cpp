#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Data/DoELeaderDefinition.h"
#include "NiagaraSystem.h"

namespace
{
	const TCHAR* HeroLookPath = TEXT("/Game/Data/Leaders/DA_Leader_Warrior.DA_Leader_Warrior");

	/** Height above the root, in the mesh's space, of Bone at Seconds into Sequence. */
	double BoneHeight(const UAnimSequence& Sequence, FName Bone, double Seconds)
	{
		const FReferenceSkeleton& Skeleton = Sequence.GetSkeleton()->GetReferenceSkeleton();
		FTransform Pose = FTransform::Identity;
		// Up the chain to (not including) the root, which the montage keeps in place (root motion is not applied).
		for (int32 Index = Skeleton.FindBoneIndex(Bone); Index > 0; Index = Skeleton.GetParentIndex(Index))
		{
			FTransform Local;
			Sequence.GetBoneTransform(Local, FSkeletonPoseBoneIndex(Index), FAnimExtractContext(Seconds), false);
			Pose = Pose * Local;
		}
		return Pose.GetLocation().Z;
	}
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEHeroDiceStrikeHitTest, "DynastyOfEras.Data.LeaderDefinition.HeroHitsTheDiceWhenItsFistsAreLowest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEHeroDiceStrikeHitTest::RunTest(const FString& Parameters)
{
	const UDoELeaderDefinition* Hero = LoadObject<UDoELeaderDefinition>(nullptr, HeroLookPath);
	if (!TestNotNull(TEXT("The Hero look loads"), Hero))
	{
		return false;
	}
	const UAnimMontage* Montage = Hero->DiceRollMontage.LoadSynchronous();
	const FAnimSegment* Segment = Montage && Montage->SlotAnimTracks.Num() == 1 && Montage->SlotAnimTracks[0].AnimTrack.AnimSegments.Num() == 1
		? &Montage->SlotAnimTracks[0].AnimTrack.AnimSegments[0] : nullptr;
	const UAnimSequence* Sequence = Segment ? Cast<UAnimSequence>(Segment->GetAnimReference()) : nullptr;
	if (!Sequence || !Sequence->GetSkeleton())
	{
		// A clone without the third-party animation folder: nothing to measure.
		AddInfo(TEXT("The Hero's dice montage animation is not here; skipped."));
		return true;
	}

	// The fists hit the table when the lower hand is at its lowest, sampled frame by frame.
	const double FrameSeconds = 1.0 / Sequence->GetSamplingFrameRate().AsDecimal();
	double Lowest = TNumericLimits<double>::Max();
	double HitInSequence = 0.0;
	for (double Seconds = Segment->AnimStartTime; Seconds <= Segment->AnimEndTime + KINDA_SMALL_NUMBER; Seconds += FrameSeconds)
	{
		const double Height = FMath::Min(BoneHeight(*Sequence, TEXT("hand_l"), Seconds), BoneHeight(*Sequence, TEXT("hand_r"), Seconds));
		if (Height < Lowest)
		{
			Lowest = Height;
			HitInSequence = Seconds;
		}
	}
	const double Rate = Segment->AnimPlayRate * Montage->RateScale;
	const double Hit = Segment->StartPos + (HitInSequence - Segment->AnimStartTime) / Rate;
	TestTrue(FString::Printf(TEXT("The Hero's DiceStrikeHitSeconds (%.3f s) is the montage's lowest-fist frame (%.3f s), within a frame"),
				 Hero->DiceStrikeHitSeconds, Hit),
		FMath::Abs(Hero->DiceStrikeHitSeconds - Hit) <= FrameSeconds / Rate + KINDA_SMALL_NUMBER);
	return true;
}

#endif
