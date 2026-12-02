#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Animation/AnimMontage.h"
#include "Components/StaticMeshComponent.h"
#include "Data/DoELeaderDefinition.h"
#include "Engine/StaticMesh.h"
#include "GAS/DoEActionEffects.h"
#include "Presentation/DoEBoardView.h"
#include "Presentation/DoELeaderView.h"
#include "Presentation/DoERollGatheringDie.h"
#include "Presentation/DoETerritoryBoard.h"

using DoE::Test::FDoEGameTestWorld;

// Named, so its helpers do not clash with other test files' in a unity build.
namespace DoE::Test::RollGatheringStrike
{

namespace
{
	constexpr float FrameSeconds = 1.f / 30.f;
	const TCHAR* CubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* ConePath = TEXT("/Engine/BasicShapes/Cone.Cone");

	/** A scene being watched: the view, and how long its Roll Gathering has played. */
	struct FScene
	{
		ADoEBoardView* View = nullptr;
		float Elapsed = 0.f;

		/** Ticks the view, its boards and their Leaders in 30 fps frames until the scene has played Seconds. */
		void TickUntil(float Seconds)
		{
			while (Elapsed < Seconds - KINDA_SMALL_NUMBER)
			{
				const float Step = FMath::Min(FrameSeconds, Seconds - Elapsed);
				View->Tick(Step);
				for (ADoETerritoryBoard* Board : View->GetTerritoryBoards())
				{
					ADoELeaderView* Leader = Board->GetLeaderView();
					if (Leader && Leader->IsActorTickEnabled())
					{
						Leader->Tick(Step);
					}
				}
				Elapsed += Step;
			}
		}

		/** Plays the scene to its end, as long as it is playing (at most a minute). */
		void TickToEnd()
		{
			for (int32 Frame = 0; Frame < 1800 && View->IsRollGatheringPlaying(); ++Frame)
			{
				TickUntil(Elapsed + FrameSeconds);
			}
		}

		TArray<ADoELeaderView*> Leaders() const
		{
			TArray<ADoELeaderView*> Result;
			for (ADoETerritoryBoard* Board : View->GetTerritoryBoards())
			{
				if (ADoELeaderView* Leader = Board->GetLeaderView())
				{
					Result.Add(Leader);
				}
			}
			return Result;
		}

		/** Where every die of the scene is now, in Seat order. */
		TArray<FVector> DiceLocations(const FDoEGameTestWorld& Test) const
		{
			TArray<FVector> Result;
			for (ADoEPlayerController* Controller : Test.Controllers)
			{
				for (const ADoERollGatheringDie* Die : View->GetRollGatheringDiceOf(FDoEGameTestWorld::PlayerOf(Controller)))
				{
					Result.Add(Die->GetActorLocation());
				}
			}
			return Result;
		}
	};

	/** Starts a game with Look as its Leader look, watched by a board view, and so its first Round's Roll Gathering. */
	FScene StartWatchedGame(const FDoEGameTestWorld& Test, UDoELeaderDefinition* Look)
	{
		Test.GameMode->LeaderDefinition = Look;
		FActorSpawnParameters Spawn;
		Spawn.Owner = Test.Controllers[0];
		FScene Scene;
		Scene.View = Test.World->SpawnActor<ADoEBoardView>(Spawn);
		Test.GameMode->StartDynastyGame();
		return Scene;
	}

	TSoftObjectPtr<UStaticMesh> EngineMesh(const TCHAR* Path)
	{
		return TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(Path));
	}

	/** The mesh the Leader's weapon shows; null when it shows none. */
	const UStaticMesh* HeldWeapon(const ADoELeaderView& Leader)
	{
		const UStaticMeshComponent* Weapon = Leader.GetWeapon();
		return Weapon && Weapon->IsVisible() ? Weapon->GetStaticMesh() : nullptr;
	}

	/** Seconds from the scene's start until the Leaders start their strike. */
	float StrikeStart(const FDoERollGatheringSettings& S)
	{
		return S.TeleportOutSeconds + S.ArriveSeconds + S.DiceAppearSeconds;
	}

	UDoELeaderDefinition* LookWithMontage(UObject* Outer)
	{
		UDoELeaderDefinition* Look = NewObject<UDoELeaderDefinition>(Outer);
		Look->DiceRollMontage = NewObject<UAnimMontage>(Outer);
		return Look;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERollGatheringWeaponStowedTest, "DynastyOfEras.Presentation.BoardView.RollGathering.LeadersPutTheirWeaponsAway",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERollGatheringWeaponStowedTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoELeaderDefinition* Look = NewObject<UDoELeaderDefinition>(Test.GameMode);
	Look->WeaponMeshByEra.Add(EDoEEra::Ancient, EngineMesh(CubePath));
	Look->WeaponMeshByEra.Add(EDoEEra::Medieval, EngineMesh(ConePath));
	FScene Scene = StartWatchedGame(Test, Look);
	const FDoERollGatheringSettings& S = Scene.View->RollGathering;

	Scene.TickUntil(S.TeleportOutSeconds * 0.5f);
	for (const ADoELeaderView* Leader : Scene.Leaders())
	{
		TestTrue(TEXT("A Leader vanishing from its hex still holds its weapon"), HeldWeapon(*Leader) == LoadObject<UStaticMesh>(nullptr, CubePath));
	}

	Scene.TickUntil(StrikeStart(S) + S.StrikeSeconds * 0.5f);
	for (const ADoELeaderView* Leader : Scene.Leaders())
	{
		TestNull(TEXT("A Leader at the gathering holds no weapon"), HeldWeapon(*Leader));
	}

	// A new Era's first Round, rolled before this scene has ended, plays its own scene.
	FDoEGameProgress Progress = Test.GameState->GetProgress();
	Progress.Era = EDoEEra::Medieval;
	Test.GameState->SetProgress(Progress);
	Scene.Elapsed = 0.f;
	Scene.TickUntil(StrikeStart(S));
	for (const ADoELeaderView* Leader : Scene.Leaders())
	{
		TestNull(TEXT("At the new Round's gathering the Leader holds no weapon either"), HeldWeapon(*Leader));
	}

	Scene.TickToEnd();
	TestFalse(TEXT("The scene ends"), Scene.View->IsRollGatheringPlaying());
	for (const ADoELeaderView* Leader : Scene.Leaders())
	{
		TestTrue(TEXT("A Leader back on its hex holds the current Era's weapon"), HeldWeapon(*Leader) == LoadObject<UStaticMesh>(nullptr, ConePath));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERollGatheringStrikeMontageTest, "DynastyOfEras.Presentation.BoardView.RollGathering.LeadersStrikeWithTheLooksMontage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERollGatheringStrikeMontageTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoELeaderDefinition* Look = LookWithMontage(Test.GameMode);
	FScene Scene = StartWatchedGame(Test, Look);
	const FDoERollGatheringSettings& S = Scene.View->RollGathering;
	// A hit as late as the strike phase is long: the montage starts with the phase.
	Look->DiceStrikeHitSeconds = S.StrikeSeconds;

	Scene.TickUntil(StrikeStart(S) - FrameSeconds);
	for (const ADoELeaderView* Leader : Scene.Leaders())
	{
		TestNull(TEXT("A Leader does not strike before the dice are there"), Leader->GetDiceStrikeMontage());
	}

	Scene.TickUntil(StrikeStart(S) + FrameSeconds);
	for (const ADoELeaderView* Leader : Scene.Leaders())
	{
		TestTrue(TEXT("At the strike the Leader plays its look's dice montage"), Leader->GetDiceStrikeMontage() == Look->DiceRollMontage.Get());
	}

	Scene.TickToEnd();
	for (const ADoELeaderView* Leader : Scene.Leaders())
	{
		TestNull(TEXT("A Leader back on its hex strikes no more"), Leader->GetDiceStrikeMontage());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERollGatheringStrikeHitTest, "DynastyOfEras.Presentation.BoardView.RollGathering.TheFistHitsAsTheDiceStartRolling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERollGatheringStrikeHitTest::RunTest(const FString& Parameters)
{
	const float StrikeSeconds = GetDefault<ADoEBoardView>()->RollGathering.StrikeSeconds;
	// A hit early in the montage (it starts late in the strike phase), and one later than the phase is long (it starts
	// with the phase, part way into the montage). Worked out by hand.
	struct FCase { float Hit; float MontageStartsAfterStrikeStart; float StartsAt; };
	const FCase Cases[] = { { 0.5f, StrikeSeconds - 0.5f, 0.f }, { StrikeSeconds + 0.3f, 0.f, 0.3f } };
	for (const FCase& Case : Cases)
	{
		FDoEGameTestWorld Test(2);
		UDoELeaderDefinition* Look = LookWithMontage(Test.GameMode);
		Look->DiceStrikeHitSeconds = Case.Hit;
		FScene Scene = StartWatchedGame(Test, Look);
		const FDoERollGatheringSettings& S = Scene.View->RollGathering;
		const float RollStart = StrikeStart(S) + S.StrikeSeconds;
		const float Begin = StrikeStart(S) + Case.MontageStartsAfterStrikeStart;

		Scene.TickUntil(Begin - FrameSeconds * 0.5f);
		for (const ADoELeaderView* Leader : Scene.Leaders())
		{
			TestNull(FString::Printf(TEXT("Hit %.2f s: the Leader has not started its montage half a frame early"), Case.Hit), Leader->GetDiceStrikeMontage());
		}
		// One frame that steps over Begin, so the montage started in this frame, at Scene.Elapsed.
		Scene.TickUntil(Scene.Elapsed + FrameSeconds);
		for (const ADoELeaderView* Leader : Scene.Leaders())
		{
			TestNotNull(FString::Printf(TEXT("Hit %.2f s: the Leader strikes"), Case.Hit), Leader->GetDiceStrikeMontage());
			// Where the montage is when the dice start: from where it started, plus the time it has played until then.
			const float AtRollStart = Leader->GetDiceStrikeStartSeconds() + (RollStart - Scene.Elapsed);
			TestEqual(FString::Printf(TEXT("Hit %.2f s: the montage is at its hit as the dice start rolling"), Case.Hit), AtRollStart, Case.Hit, 0.001f);
			TestTrue(FString::Printf(TEXT("Hit %.2f s: the montage starts from %.2f s, within a frame"), Case.Hit, Case.StartsAt),
				FMath::Abs(Leader->GetDiceStrikeStartSeconds() - Case.StartsAt) <= FrameSeconds);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERollGatheringNoMontageTest, "DynastyOfEras.Presentation.BoardView.RollGathering.DiceRollAtTheStrikeTimeWithOrWithoutMontage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERollGatheringNoMontageTest::RunTest(const FString& Parameters)
{
	// The same game twice: once with a look that has a dice montage, once with one that has none.
	FDoEGameTestWorld WithTest(2);
	FScene With = StartWatchedGame(WithTest, LookWithMontage(WithTest.GameMode));
	FDoEGameTestWorld WithoutTest(2);
	FScene Without = StartWatchedGame(WithoutTest, NewObject<UDoELeaderDefinition>(WithoutTest.GameMode));
	for (const FDoEGameTestWorld* Test : { &WithTest, &WithoutTest })
	{
		// The same values in both games, so their dice take the same paths.
		for (ADoEPlayerController* Controller : Test->Controllers)
		{
			UAbilitySystemComponent& Asc = *FDoEGameTestWorld::PlayerOf(Controller)->GetAbilitySystemComponent();
			DoE::GAS::SetActionDie(Asc, 1, 3);
			DoE::GAS::SetActionDie(Asc, 2, 5);
		}
	}
	const FDoERollGatheringSettings& S = Without.View->RollGathering;
	const float RollStart = StrikeStart(S) + S.StrikeSeconds;

	Without.TickUntil(StrikeStart(S) + FrameSeconds);
	for (const ADoELeaderView* Leader : Without.Leaders())
	{
		TestNull(TEXT("A look without a dice montage strikes with none"), Leader->GetDiceStrikeMontage());
	}
	const TArray<FVector> AtStrike = Without.DiceLocations(WithoutTest);
	TestEqual(TEXT("Every Player's two dice are out"), AtStrike.Num(), 4);

	Without.TickUntil(RollStart - FrameSeconds);
	TestTrue(TEXT("The dice wait for the fist to hit"), Without.DiceLocations(WithoutTest) == AtStrike);

	const float Samples[] = { RollStart + FrameSeconds, RollStart + S.RollSeconds * 0.5f, RollStart + S.RollSeconds };
	for (const float Time : Samples)
	{
		With.TickUntil(Time);
		Without.TickUntil(Time);
		const TArray<FVector> WithDice = With.DiceLocations(WithTest);
		const TArray<FVector> WithoutDice = Without.DiceLocations(WithoutTest);
		TestTrue(TEXT("The dice roll once the strike time is up"), WithoutDice != AtStrike);
		if (TestEqual(TEXT("Both games roll as many dice"), WithDice.Num(), WithoutDice.Num()))
		{
			for (int32 Index = 0; Index < WithDice.Num(); ++Index)
			{
				TestTrue(TEXT("The dice roll the same with or without a montage"), WithDice[Index].Equals(WithoutDice[Index], 0.01));
			}
		}
	}

	Without.TickToEnd();
	TestFalse(TEXT("A look without a dice montage still plays the scene to its end"), Without.View->IsRollGatheringPlaying());
	return true;
}

} // namespace DoE::Test::RollGatheringStrike

#endif
