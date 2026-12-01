#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Components/SkeletalMeshComponent.h"
#include "Presentation/DoELeaderAnimInstance.h"
#include "Presentation/DoELeaderLinkedAnimLayer.h"
#include "Presentation/DoELeaderView.h"
#include "Presentation/DoETerritoryBoard.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	constexpr float FrameSeconds = 1.f / 30.f;

	/** The Leader's main animation, running on Leader as it would on its mesh. */
	UDoELeaderAnimInstance* AnimateLeader(ADoELeaderView& Leader)
	{
		UDoELeaderAnimInstance* Anim = NewObject<UDoELeaderAnimInstance>(Leader.GetMesh());
		Anim->NativeInitializeAnimation();
		return Anim;
	}

	/** Runs Seconds of 30fps animation frames while the Leader moves at Velocity (world units per second). */
	void Animate(UDoELeaderAnimInstance& Anim, ADoELeaderView& Leader, float Seconds, const FVector& Velocity = FVector::ZeroVector)
	{
		for (float Elapsed = 0.f; Elapsed < Seconds - KINDA_SMALL_NUMBER; Elapsed += FrameSeconds)
		{
			Leader.SetActorLocation(Leader.GetActorLocation() + Velocity * FrameSeconds);
			Anim.NativeUpdateAnimation(FrameSeconds);
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELeaderAnimWalkTest, "DynastyOfEras.Presentation.LeaderAnim.WalksAtTheLeadersSpeed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELeaderAnimWalkTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ADoELeaderView* Leader = Test.World->SpawnActor<ADoELeaderView>();
	UDoELeaderAnimInstance* Anim = AnimateLeader(*Leader);

	Animate(*Anim, *Leader, 0.5f);
	TestNearlyEqual(TEXT("A standing Leader has no ground speed"), Anim->GetGroundSpeed(), 0.f, 0.01f);
	TestFalse(TEXT("A standing Leader is not walking"), Anim->HasAcceleration());

	Animate(*Anim, *Leader, 0.5f, FVector(300.f, 0.f, 0.f));
	TestNearlyEqual(TEXT("A walking Leader's ground speed is how fast it crosses the board"), Anim->GetGroundSpeed(), 300.f, 1.f);
	TestTrue(TEXT("A walking Leader is walking"), Anim->HasAcceleration());

	Animate(*Anim, *Leader, 0.5f, FVector(0.f, 200.f, 100.f));
	TestNearlyEqual(TEXT("Climbing onto a tile adds no ground speed"), Anim->GetGroundSpeed(), 200.f, 1.f);

	Leader->SetActorRelativeScale3D(FVector(0.5f));
	Animate(*Anim, *Leader, 0.5f, FVector(150.f, 0.f, 0.f));
	TestNearlyEqual(TEXT("A smaller Leader walks at its feet's own speed, so they do not slide"), Anim->GetGroundSpeed(), 300.f, 1.f);

	Animate(*Anim, *Leader, 0.1f);
	TestNearlyEqual(TEXT("A Leader that stops has no ground speed"), Anim->GetGroundSpeed(), 0.f, 0.01f);
	TestFalse(TEXT("A Leader that stops is not walking"), Anim->HasAcceleration());

	Leader->SetActorLocation(Leader->GetActorLocation() + FVector(1000.f, 0.f, 0.f));
	Animate(*Anim, *Leader, FrameSeconds);
	TestFalse(TEXT("A Leader put straight onto another hex does not walk"), Anim->HasAcceleration());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELeaderAnimRelaxTest, "DynastyOfEras.Presentation.LeaderAnim.RelaxesAfterStandingLong",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELeaderAnimRelaxTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ADoELeaderView* Leader = Test.World->SpawnActor<ADoELeaderView>();
	UDoELeaderAnimInstance* Anim = AnimateLeader(*Leader);
	Anim->EnterRelaxStateThreshold = 5.f;

	Animate(*Anim, *Leader, 4.5f);
	TestFalse(TEXT("A Leader that has just stopped does not Relax yet"), Anim->ShouldEnterRelaxState());
	Animate(*Anim, *Leader, 1.f);
	TestTrue(TEXT("A Leader that has stood long enough Relaxes"), Anim->ShouldEnterRelaxState());

	Animate(*Anim, *Leader, 0.1f, FVector(300.f, 0.f, 0.f));
	TestFalse(TEXT("A walking Leader does not Relax"), Anim->ShouldEnterRelaxState());
	Animate(*Anim, *Leader, 4.5f);
	TestFalse(TEXT("Walking starts the wait for the next Relax over"), Anim->ShouldEnterRelaxState());
	Animate(*Anim, *Leader, 1.f);
	TestTrue(TEXT("After the wait the Leader Relaxes again"), Anim->ShouldEnterRelaxState());

	Anim->RestartRelaxWait();
	TestFalse(TEXT("A finished Relax starts the wait over"), Anim->ShouldEnterRelaxState());
	Animate(*Anim, *Leader, 5.5f);
	TestTrue(TEXT("Standing on, the Leader Relaxes once more"), Anim->ShouldEnterRelaxState());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELeaderAnimLayerTest, "DynastyOfEras.Presentation.LeaderAnim.LayerReadsTheLeadersMotion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELeaderAnimLayerTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ADoELeaderView* Leader = Test.World->SpawnActor<ADoELeaderView>();
	UDoELeaderLinkedAnimLayer* Layer = NewObject<UDoELeaderLinkedAnimLayer>(Leader->GetMesh());
	Layer->NativeInitializeAnimation();
	TestNull(TEXT("A layer not linked into a Leader's animation reads no Leader"), Layer->GetLeaderAnimInstance());
	TestFalse(TEXT("It reads the Leader as standing"), Layer->HasAcceleration());

	UDoELeaderAnimInstance* Anim = AnimateLeader(*Leader);
	Leader->GetMesh()->AnimScriptInstance = Anim;
	Animate(*Anim, *Leader, 0.5f, FVector(300.f, 0.f, 0.f));
	// The engine updates a linked layer on the game thread each frame, where it finds the main animation.
	Layer->NativeUpdateAnimation(FrameSeconds);
	TestTrue(TEXT("A linked layer reads the Leader's main animation"), Layer->GetLeaderAnimInstance() == Anim);
	TestNearlyEqual(TEXT("It reads the Leader's ground speed"), Layer->GetGroundSpeed(), 300.f, 1.f);
	TestTrue(TEXT("It reads that the Leader walks"), Layer->HasAcceleration());

	Anim->EnterRelaxStateThreshold = 1.f;
	Animate(*Anim, *Leader, 1.5f);
	TestTrue(TEXT("It reads that the Leader Relaxes"), Layer->ShouldEnterRelaxState());
	Leader->GetMesh()->AnimScriptInstance = nullptr;
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELeaderViewAnimationTest, "DynastyOfEras.Presentation.LeaderAnim.LeaderViewUsesTheLooksAnimation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELeaderViewAnimationTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	// No mesh, as in a clone without the third-party Leader assets.
	UDoELeaderDefinition* Look = Test.GameMode->LeaderDefinition;
	Look->AnimClass = UDoELeaderAnimInstance::StaticClass();
	Look->AnimLayerClass = UDoELeaderLinkedAnimLayer::StaticClass();
	Test.GameMode->StartDynastyGame();

	ADoETerritoryBoard* Board = Test.World->SpawnActor<ADoETerritoryBoard>();
	Board->ShowTerritoryOf(Test.Active());
	ADoELeaderView* Leader = Board->GetLeaderView();
	if (!TestNotNull(TEXT("The board shows a Leader"), Leader))
	{
		return false;
	}
	TestTrue(TEXT("The Leader plays the look's main animation"), Leader->GetMesh()->GetAnimClass() == UDoELeaderAnimInstance::StaticClass());
	TestTrue(TEXT("The Leader links the look's animation layer"), Leader->GetAnimLayerClass() == UDoELeaderLinkedAnimLayer::StaticClass());

	// Another look swaps both, as a new look needs only its own main animation and layer.
	UDoELeaderDefinition* OtherLook = NewObject<UDoELeaderDefinition>(Test.GameMode);
	OtherLook->AnimClass = UAnimInstance::StaticClass();
	Test.GameState->SetLeaderDefinition(OtherLook);
	TestTrue(TEXT("Another look's main animation replaces the first"), Leader->GetMesh()->GetAnimClass() == UAnimInstance::StaticClass());
	TestNull(TEXT("A look without a layer links none"), Leader->GetAnimLayerClass().Get());
	return true;
}

#endif
