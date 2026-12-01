#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "DoELeaderLinkedAnimLayer.generated.h"

class UDoELeaderAnimInstance;

/**
 * The parent of a Leader's Linked Anim Layers (MasterAnimLayer_Leader and its per-look children, #98). A layer reads
 * how the Leader moves from the main animation it is linked into, through these accessors. It finds that main
 * animation on the game thread, each animation update, so the accessors are safe to call from worker threads.
 */
UCLASS()
class DYNASTYOFERAS_API UDoELeaderLinkedAnimLayer : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	/** The Leader's main animation this layer is linked into, as of the last animation update; null when it is not linked into one. */
	UFUNCTION(BlueprintPure, Category = "Leader", meta = (BlueprintThreadSafe))
	UDoELeaderAnimInstance* GetLeaderAnimInstance() const { return LeaderAnimInstance; }

	/** The main animation's ground speed, in the mesh's own units per second; 0 when not linked. */
	UFUNCTION(BlueprintPure, Category = "Leader", meta = (BlueprintThreadSafe))
	float GetGroundSpeed() const;

	/** Whether the Leader is walking; false when not linked. */
	UFUNCTION(BlueprintPure, Category = "Leader", meta = (BlueprintThreadSafe))
	bool HasAcceleration() const;

	/** Whether the Leader has stood still long enough to Relax; false when not linked. */
	UFUNCTION(BlueprintPure, Category = "Leader", meta = (BlueprintThreadSafe))
	bool ShouldEnterRelaxState() const;

private:
	/** Finds the main animation this layer is linked into. Game thread only: it reads the mesh. */
	void CacheLeaderAnimInstance();

	UPROPERTY(Transient)
	TObjectPtr<UDoELeaderAnimInstance> LeaderAnimInstance;
};
