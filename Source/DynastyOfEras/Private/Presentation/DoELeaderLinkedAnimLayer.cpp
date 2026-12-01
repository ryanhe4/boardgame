#include "Presentation/DoELeaderLinkedAnimLayer.h"

#include "Components/SkeletalMeshComponent.h"
#include "Presentation/DoELeaderAnimInstance.h"

void UDoELeaderLinkedAnimLayer::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	CacheLeaderAnimInstance();
}

void UDoELeaderLinkedAnimLayer::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	// Again each update: the layer can be linked into a main animation, or relinked, after it was initialised.
	CacheLeaderAnimInstance();
}

void UDoELeaderLinkedAnimLayer::CacheLeaderAnimInstance()
{
	// A linked layer lives on the same mesh as the main animation it is linked into.
	const USkeletalMeshComponent* Mesh = Cast<USkeletalMeshComponent>(GetOuter());
	LeaderAnimInstance = Mesh ? Cast<UDoELeaderAnimInstance>(Mesh->GetAnimInstance()) : nullptr;
}

float UDoELeaderLinkedAnimLayer::GetGroundSpeed() const
{
	return LeaderAnimInstance ? LeaderAnimInstance->GetGroundSpeed() : 0.f;
}

bool UDoELeaderLinkedAnimLayer::HasAcceleration() const
{
	return LeaderAnimInstance && LeaderAnimInstance->HasAcceleration();
}

bool UDoELeaderLinkedAnimLayer::ShouldEnterRelaxState() const
{
	return LeaderAnimInstance && LeaderAnimInstance->ShouldEnterRelaxState();
}
