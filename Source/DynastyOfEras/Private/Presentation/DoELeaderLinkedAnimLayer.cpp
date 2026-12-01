#include "Presentation/DoELeaderLinkedAnimLayer.h"

#include "Components/SkeletalMeshComponent.h"
#include "Presentation/DoELeaderAnimInstance.h"

UDoELeaderAnimInstance* UDoELeaderLinkedAnimLayer::GetLeaderAnimInstance() const
{
	// A linked layer lives on the same mesh as the main animation it is linked into.
	const USkeletalMeshComponent* Mesh = Cast<USkeletalMeshComponent>(GetOuter());
	return Mesh ? Cast<UDoELeaderAnimInstance>(Mesh->GetAnimInstance()) : nullptr;
}

float UDoELeaderLinkedAnimLayer::GetGroundSpeed() const
{
	const UDoELeaderAnimInstance* Leader = GetLeaderAnimInstance();
	return Leader ? Leader->GetGroundSpeed() : 0.f;
}

bool UDoELeaderLinkedAnimLayer::HasAcceleration() const
{
	const UDoELeaderAnimInstance* Leader = GetLeaderAnimInstance();
	return Leader && Leader->HasAcceleration();
}

bool UDoELeaderLinkedAnimLayer::ShouldEnterRelaxState() const
{
	const UDoELeaderAnimInstance* Leader = GetLeaderAnimInstance();
	return Leader && Leader->ShouldEnterRelaxState();
}
