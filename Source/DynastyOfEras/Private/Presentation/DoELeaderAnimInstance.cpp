#include "Presentation/DoELeaderAnimInstance.h"

#include "GameFramework/Actor.h"

void UDoELeaderAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	const AActor* Leader = GetOwningActor();
	bHasLastLocation = Leader != nullptr;
	LastLocation = Leader ? Leader->GetActorLocation() : FVector::ZeroVector;
	GroundSpeed = 0.f;
	bHasAcceleration = false;
	RestartRelaxWait();
}

void UDoELeaderAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	const AActor* Leader = GetOwningActor();
	if (!Leader || DeltaSeconds <= 0.f)
	{
		return;
	}

	const FVector Location = Leader->GetActorLocation();
	const FVector Moved = bHasLastLocation ? Location - LastLocation : FVector::ZeroVector;
	LastLocation = Location;
	bHasLastLocation = true;

	// In the mesh's own units: a Leader scaled down to fit a hex takes shorter steps for the same animation.
	const float Scale = FMath::Max(Leader->GetActorScale3D().X, KINDA_SMALL_NUMBER);
	const float Speed = Moved.Size2D() / DeltaSeconds / Scale;
	const bool bWalking = Speed >= MinWalkSpeed && Speed <= MaxWalkSpeed;
	GroundSpeed = bWalking ? Speed : 0.f;
	bHasAcceleration = bWalking;

	if (bWalking)
	{
		RestartRelaxWait();
	}
	else
	{
		StandingSeconds += DeltaSeconds;
		bShouldEnterRelaxState = StandingSeconds >= EnterRelaxStateThreshold;
	}
}

void UDoELeaderAnimInstance::RestartRelaxWait()
{
	StandingSeconds = 0.f;
	bShouldEnterRelaxState = false;
}
