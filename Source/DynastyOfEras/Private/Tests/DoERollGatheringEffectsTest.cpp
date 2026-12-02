#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "DoETestGameEventRecorder.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/DoELeaderDefinition.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraSystem.h"
#include "Presentation/DoEBoardView.h"
#include "Presentation/DoELeaderView.h"
#include "Presentation/DoERollGatheringDie.h"
#include "Presentation/DoETerritoryBoard.h"
#include "UObject/Package.h"

using DoE::Test::FDoEGameTestWorld;

// Named, so its helpers do not clash with other test files' in a unity build.
namespace DoE::Test::RollGatheringEffects
{

namespace
{
	const TCHAR* CubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* ConePath = TEXT("/Engine/BasicShapes/Cone.Cone");
	const TCHAR* SkeletalCubePath = TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube");
	const FName DissolveAmount(TEXT("DissolveAmount"));

	/** A Leader look with a mesh and a weapon that have materials, as the Hero has (engine shapes stand in for it). */
	UDoELeaderDefinition* MakeLook(UObject* Outer)
	{
		UDoELeaderDefinition* Look = NewObject<UDoELeaderDefinition>(Outer);
		Look->Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(SkeletalCubePath));
		Look->WeaponMeshByEra.Add(EDoEEra::Ancient, TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(CubePath)));
		return Look;
	}

	/** Shows Player's Leader on a board of its own and returns it. */
	ADoELeaderView* ShowLeader(const FDoEGameTestWorld& Test, ADoEPlayerState* Player)
	{
		ADoETerritoryBoard* Board = Test.World->SpawnActor<ADoETerritoryBoard>();
		Board->ShowTerritoryOf(Player);
		return Board->GetLeaderView();
	}

	/**
	 * The scalar parameter Name on every material of Component, or nullopt when a material does not carry it (it was
	 * never set there: no dynamic instance, or one without the parameter). Fails when Component has no material.
	 */
	TOptional<float> ScalarOnEveryMaterial(const UPrimitiveComponent& Component, FName Name)
	{
		TOptional<float> Value;
		const int32 Count = Component.GetNumMaterials();
		if (Count == 0)
		{
			return Value;
		}
		for (int32 Slot = 0; Slot < Count; ++Slot)
		{
			const UMaterialInstanceDynamic* Instance = Cast<UMaterialInstanceDynamic>(Component.GetMaterial(Slot));
			float Here = 0.f;
			if (!Instance || !Instance->GetScalarParameterValue(FHashedMaterialParameterInfo(Name), Here, true))
			{
				return TOptional<float>();
			}
			if (Value.IsSet() && !FMath::IsNearlyEqual(Value.GetValue(), Here))
			{
				return TOptional<float>();
			}
			Value = Here;
		}
		return Value;
	}

	/** Whether no material of Component is a dynamic instance: nothing was put on its materials. */
	bool HasOnlyItsOwnMaterials(const UPrimitiveComponent& Component)
	{
		for (int32 Slot = 0; Slot < Component.GetNumMaterials(); ++Slot)
		{
			if (Cast<UMaterialInstanceDynamic>(Component.GetMaterial(Slot)))
			{
				return false;
			}
		}
		return true;
	}

	/** Listens to the teleport effects of every Leader View shows. */
	UDoETestTeleportEffectRecorder* ListenToEffects(const ADoEBoardView& View)
	{
		UDoETestTeleportEffectRecorder* Recorder = NewObject<UDoETestTeleportEffectRecorder>();
		for (ADoETerritoryBoard* Board : View.GetTerritoryBoards())
		{
			Recorder->Listen(Board->GetLeaderView());
		}
		return Recorder;
	}

	bool PlayedAt(const TArray<FVector>& Effects, const FVector& Location)
	{
		return Effects.ContainsByPredicate([&Location](const FVector& Effect) { return Effect.Equals(Location, 1.0); });
	}

	constexpr float FrameSeconds = 1.f / 30.f;

	void TickScene(ADoEBoardView& View, float Seconds)
	{
		for (float Elapsed = 0.f; Elapsed < Seconds; Elapsed += FrameSeconds)
		{
			View.Tick(FrameSeconds);
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELeaderDissolveTest, "DynastyOfEras.Presentation.LeaderView.DissolveFadesTheLeaderAndItsWeapon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELeaderDissolveTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->LeaderDefinition = MakeLook(Test.GameMode);
	Test.GameMode->LeaderDefinition->DissolveParameter = DissolveAmount;
	Test.StartGame();
	ADoELeaderView* Leader = ShowLeader(Test, Test.Active());
	if (!TestNotNull(TEXT("A Leader is shown"), Leader))
	{
		return false;
	}
	// As a Blueprint child's override material does: the engine's skeletal cube has none of its own.
	Leader->GetMesh()->SetMaterial(0, LoadObject<UStaticMesh>(nullptr, CubePath)->GetMaterial(0));
	TestTrue(TEXT("The Leader has a mesh with materials"), Leader->GetMesh()->GetNumMaterials() > 0);
	TestTrue(TEXT("The Leader has a weapon with materials"), Leader->GetWeapon()->GetNumMaterials() > 0);

	Leader->SetDissolve(0.25f);
	TestEqual(TEXT("The Leader reports how far it has dissolved"), Leader->GetDissolve(), 0.25f);
	const TOptional<float> OnMesh = ScalarOnEveryMaterial(*Leader->GetMesh(), DissolveAmount);
	const TOptional<float> OnWeapon = ScalarOnEveryMaterial(*Leader->GetWeapon(), DissolveAmount);
	TestTrue(TEXT("The mesh dissolves by the amount"), OnMesh.IsSet() && FMath::IsNearlyEqual(OnMesh.GetValue(), 0.25f));
	TestTrue(TEXT("The weapon dissolves with it"), OnWeapon.IsSet() && FMath::IsNearlyEqual(OnWeapon.GetValue(), 0.25f));

	Leader->SetDissolve(0.f);
	const TOptional<float> Solid = ScalarOnEveryMaterial(*Leader->GetWeapon(), DissolveAmount);
	TestTrue(TEXT("Back to 0 the Leader is solid again"), Solid.IsSet() && FMath::IsNearlyEqual(Solid.GetValue(), 0.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELeaderDissolveNewWeaponTest, "DynastyOfEras.Presentation.LeaderView.NewWeaponDrawsItsOwnMaterialAfterADissolve",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELeaderDissolveNewWeaponTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoELeaderDefinition* Look = MakeLook(Test.GameMode);
	Look->DissolveParameter = DissolveAmount;
	Look->WeaponMeshByEra.Add(EDoEEra::Classical, TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(ConePath)));
	Test.GameMode->LeaderDefinition = Look;
	Test.StartGame();
	ADoELeaderView* Leader = ShowLeader(Test, Test.Active());
	if (!TestNotNull(TEXT("A Leader is shown"), Leader))
	{
		return false;
	}
	Leader->SetDissolve(0.5f);
	Leader->SetDissolve(0.f);

	FDoEGameProgress Progress = Test.GameState->GetProgress();
	Progress.Era = EDoEEra::Classical;
	Test.GameState->SetProgress(Progress);
	const UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, ConePath);
	UStaticMeshComponent* Weapon = Leader->GetWeapon();
	TestTrue(TEXT("The Leader holds the new Era's weapon"), Weapon->GetStaticMesh() == Cone);
	TestTrue(TEXT("The new weapon draws its own material, not the old weapon's dissolve"), Weapon->GetMaterial(0) == Cone->GetMaterial(0));

	Leader->SetDissolve(0.75f);
	const TOptional<float> OnWeapon = ScalarOnEveryMaterial(*Weapon, DissolveAmount);
	TestTrue(TEXT("The new weapon dissolves too"), OnWeapon.IsSet() && FMath::IsNearlyEqual(OnWeapon.GetValue(), 0.75f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELeaderNoDissolveParameterTest, "DynastyOfEras.Presentation.LeaderView.LookWithoutDissolveParameterLeavesMaterials",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELeaderNoDissolveParameterTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->LeaderDefinition = MakeLook(Test.GameMode);
	Test.StartGame();
	ADoELeaderView* Leader = ShowLeader(Test, Test.Active());
	if (!TestNotNull(TEXT("A Leader is shown"), Leader))
	{
		return false;
	}
	UDoETestTeleportEffectRecorder* Recorder = NewObject<UDoETestTeleportEffectRecorder>();
	Recorder->Listen(Leader);
	Leader->HoldForRollGathering();
	Leader->TeleportToGathering(Leader->GetActorLocation() + FVector(300.0, 0.0, 0.0), FRotator::ZeroRotator);
	Leader->ReturnToLeaderHex();
	TestEqual(TEXT("A look without a teleport effect plays none"), Recorder->Played.Num(), 0);
	Leader->SetDissolve(0.5f);
	TestEqual(TEXT("The Leader still reports how far it has dissolved"), Leader->GetDissolve(), 0.5f);
	TestTrue(TEXT("The mesh keeps its own materials"), HasOnlyItsOwnMaterials(*Leader->GetMesh()));
	TestTrue(TEXT("The weapon keeps its own materials"), HasOnlyItsOwnMaterials(*Leader->GetWeapon()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELeaderTeleportEffectTest, "DynastyOfEras.Presentation.LeaderView.TeleportPlaysTheEffectAtBothEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELeaderTeleportEffectTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UNiagaraSystem* Effect = NewObject<UNiagaraSystem>(GetTransientPackage());
	Test.GameMode->LeaderDefinition = MakeLook(Test.GameMode);
	Test.GameMode->LeaderDefinition->TeleportEffect = Effect;
	Test.StartGame();
	ADoELeaderView* Leader = ShowLeader(Test, Test.Active());
	if (!TestNotNull(TEXT("A Leader is shown"), Leader))
	{
		return false;
	}
	UDoETestTeleportEffectRecorder* Recorder = NewObject<UDoETestTeleportEffectRecorder>();
	Recorder->Listen(Leader);
	TestEqual(TEXT("Standing on its hex plays no effect"), Recorder->Played.Num(), 0);

	const FVector OnHex = Leader->GetActorLocation();
	const FVector Away = OnHex + FVector(500.0, 200.0, 100.0);
	Leader->HoldForRollGathering();
	Leader->TeleportToGathering(Away, FRotator(0.f, 90.f, 0.f));
	const TArray<FVector>& Effects = Recorder->Played;
	TestEqual(TEXT("A teleport plays the effect twice"), Effects.Num(), 2);
	TestTrue(TEXT("Where the Leader leaves"), PlayedAt(Effects, OnHex));
	TestTrue(TEXT("Where the Leader arrives"), PlayedAt(Effects, Away));

	Leader->ReturnToLeaderHex();
	TestEqual(TEXT("Going back plays it twice more"), Effects.Num(), 4);
	TestTrue(TEXT("Back on its hex, the effect plays there"), PlayedAt(Effects, Leader->GetActorLocation()) && Leader->GetActorLocation().Equals(OnHex, 1.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEDieDissolveTest, "DynastyOfEras.Presentation.RollGatheringDie.DissolveFadesTheDie",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEDieDissolveTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	// The engine cube stands in for SM_Dice, which a clone without the third-party folder lacks.
	ADoERollGatheringDie* Die = Test.World->SpawnActorDeferred<ADoERollGatheringDie>(ADoERollGatheringDie::StaticClass(), FTransform::Identity);
	Die->DieMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(CubePath));
	Die->DissolveParameter = DissolveAmount;
	Die->FinishSpawning(FTransform::Identity);

	Die->SetDissolve(0.4f);
	TestEqual(TEXT("The die reports how far it has dissolved"), Die->GetDissolve(), 0.4f);
	const TOptional<float> OnDie = ScalarOnEveryMaterial(*Die->GetMesh(), DissolveAmount);
	TestTrue(TEXT("The die's material dissolves by the amount"), OnDie.IsSet() && FMath::IsNearlyEqual(OnDie.GetValue(), 0.4f));

	ADoERollGatheringDie* Plain = Test.World->SpawnActorDeferred<ADoERollGatheringDie>(ADoERollGatheringDie::StaticClass(), FTransform::Identity);
	Plain->DieMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(CubePath));
	Plain->DissolveParameter = NAME_None;
	Plain->FinishSpawning(FTransform::Identity);
	Plain->SetDissolve(0.4f);
	TestTrue(TEXT("A die with no dissolve parameter keeps its own material"), HasOnlyItsOwnMaterials(*Plain->GetMesh()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERollGatheringEffectsSceneTest, "DynastyOfEras.Presentation.BoardView.RollGathering.LeadersDissolveAndTeleportWithEffects",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERollGatheringEffectsSceneTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	UNiagaraSystem* Effect = NewObject<UNiagaraSystem>(GetTransientPackage());
	Test.GameMode->LeaderDefinition = MakeLook(Test.GameMode);
	Test.GameMode->LeaderDefinition->DissolveParameter = DissolveAmount;
	Test.GameMode->LeaderDefinition->TeleportEffect = Effect;
	FActorSpawnParameters Spawn;
	Spawn.Owner = Test.Controllers[0];
	ADoEBoardView* View = Test.World->SpawnActor<ADoEBoardView>(Spawn);
	Test.GameMode->StartDynastyGame();
	UDoETestTeleportEffectRecorder* Recorder = ListenToEffects(*View);

	const FDoERollGatheringSettings& S = View->RollGathering;
	TickScene(*View, S.TeleportOutSeconds * 0.5f);
	for (ADoETerritoryBoard* Board : View->GetTerritoryBoards())
	{
		const ADoELeaderView* Leader = Board->GetLeaderView();
		TestTrue(TEXT("Each Leader is fading out before it teleports"), Leader->GetDissolve() > 0.f && Leader->GetDissolve() < 1.f);
	}
	TestEqual(TEXT("No teleport effect before the Leaders leave"), Recorder->Played.Num(), 0);

	TickScene(*View, S.TeleportOutSeconds * 0.5f + S.ArriveSeconds + FrameSeconds);
	TestEqual(TEXT("Each of the 4 Leaders plays the effect where it leaves and where it arrives"), Recorder->Played.Num(), 8);
	for (ADoETerritoryBoard* Board : View->GetTerritoryBoards())
	{
		TestEqual(TEXT("Each Leader is solid at the gathering"), Board->GetLeaderView()->GetDissolve(), 0.f);
	}

	TickScene(*View, View->GetRollGatheringSeconds());
	TestFalse(TEXT("The scene ends"), View->IsRollGatheringPlaying());
	TestEqual(TEXT("Going back plays the effect at both ends again"), Recorder->Played.Num(), 16);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERollGatheringDissolveOutTest, "DynastyOfEras.Presentation.BoardView.RollGathering.LeadersDissolveOutBeforeTheyReturn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERollGatheringDissolveOutTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	Test.GameMode->LeaderDefinition = MakeLook(Test.GameMode);
	Test.GameMode->LeaderDefinition->DissolveParameter = DissolveAmount;
	FActorSpawnParameters Spawn;
	Spawn.Owner = Test.Controllers[0];
	ADoEBoardView* View = Test.World->SpawnActor<ADoEBoardView>(Spawn);
	Test.GameMode->StartDynastyGame();

	// Ticks whole frames up to Time seconds into the scene, never past it.
	float Elapsed = 0.f;
	const auto TickTo = [View, &Elapsed](float Time)
	{
		while (Elapsed + FrameSeconds <= Time + 1.e-4f)
		{
			View->Tick(FrameSeconds);
			Elapsed += FrameSeconds;
		}
	};
	const FDoERollGatheringSettings& S = View->RollGathering;
	const float Returned = S.GetTotalSeconds() - S.ReturnSeconds;
	const float VanishStart = Returned - S.DiceVanishSeconds;
	TickTo(VanishStart - FrameSeconds);
	for (ADoETerritoryBoard* Board : View->GetTerritoryBoards())
	{
		TestEqual(TEXT("Each Leader is solid while the dice lie on the table"), Board->GetLeaderView()->GetDissolve(), 0.f);
	}

	TickTo(VanishStart + S.DiceVanishSeconds * 0.5f);
	for (ADoETerritoryBoard* Board : View->GetTerritoryBoards())
	{
		const ADoELeaderView* Leader = Board->GetLeaderView();
		TestTrue(TEXT("Each Leader fades out with the dice"), Leader->GetDissolve() > 0.f && Leader->GetDissolve() < 1.f);
		TestTrue(TEXT("still at the gathering"), Leader->IsHeldForRollGathering());
	}

	TickTo(Returned - FrameSeconds);
	for (ADoETerritoryBoard* Board : View->GetTerritoryBoards())
	{
		const ADoELeaderView* Leader = Board->GetLeaderView();
		TestTrue(TEXT("Each Leader has all but vanished just before it teleports back"), Leader->GetDissolve() > 0.8f);
		TestTrue(TEXT("and has not left yet"), Leader->IsHeldForRollGathering());
	}

	TickTo(S.GetTotalSeconds() + 2.f * FrameSeconds);
	TestFalse(TEXT("The scene ends"), View->IsRollGatheringPlaying());
	for (ADoETerritoryBoard* Board : View->GetTerritoryBoards())
	{
		TestEqual(TEXT("Each Leader is solid on its hex again"), Board->GetLeaderView()->GetDissolve(), 0.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoERollGatheringNoEffectsSceneTest, "DynastyOfEras.Presentation.BoardView.RollGathering.LookWithoutEffectsStillPlaysThrough",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoERollGatheringNoEffectsSceneTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	// No dissolve parameter and no teleport effect.
	Test.GameMode->LeaderDefinition = MakeLook(Test.GameMode);
	FActorSpawnParameters Spawn;
	Spawn.Owner = Test.Controllers[0];
	ADoEBoardView* View = Test.World->SpawnActor<ADoEBoardView>(Spawn);
	Test.GameMode->StartDynastyGame();
	UDoETestTeleportEffectRecorder* Recorder = ListenToEffects(*View);
	TickScene(*View, View->GetRollGatheringSeconds() * 0.5f);
	for (ADoETerritoryBoard* Board : View->GetTerritoryBoards())
	{
		const ADoELeaderView* Leader = Board->GetLeaderView();
		TestTrue(TEXT("The Leader still teleports to the gathering"), FVector::Dist2D(Leader->GetActorLocation(), View->GetRollGatheringPoint()) < View->RollGathering.LeaderDistance + 1.0);
		TestTrue(TEXT("Its materials are left as they are"), HasOnlyItsOwnMaterials(*Leader->GetWeapon()));
	}
	TestEqual(TEXT("No effect plays"), Recorder->Played.Num(), 0);

	TickScene(*View, View->GetRollGatheringSeconds());
	TestFalse(TEXT("The scene plays through to its end"), View->IsRollGatheringPlaying());
	return true;
}

} // namespace DoE::Test::RollGatheringEffects

#endif
