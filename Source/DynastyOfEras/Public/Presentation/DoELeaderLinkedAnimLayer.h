#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "DoELeaderLinkedAnimLayer.generated.h"

class UDoELeaderAnimInstance;

/**
 * The parent of a Leader's Linked Anim Layers (MasterAnimLayer_Leader and its per-look children, #98). A layer reads
 * how the Leader moves from the main animation it is linked into, through these accessors.
 */
UCLASS()
class DYNASTYOFERAS_API UDoELeaderLinkedAnimLayer : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** The Leader's main animation this layer is linked into; null when it is not linked into one. */
	UFUNCTION(BlueprintPure, Category = "Leader", meta = (BlueprintThreadSafe))
	UDoELeaderAnimInstance* GetLeaderAnimInstance() const;

	/** The main animation's ground speed, in the mesh's own units per second; 0 when not linked. */
	UFUNCTION(BlueprintPure, Category = "Leader", meta = (BlueprintThreadSafe))
	float GetGroundSpeed() const;

	/** Whether the Leader is walking; false when not linked. */
	UFUNCTION(BlueprintPure, Category = "Leader", meta = (BlueprintThreadSafe))
	bool HasAcceleration() const;

	/** Whether the Leader has stood still long enough to Relax; false when not linked. */
	UFUNCTION(BlueprintPure, Category = "Leader", meta = (BlueprintThreadSafe))
	bool ShouldEnterRelaxState() const;
};
