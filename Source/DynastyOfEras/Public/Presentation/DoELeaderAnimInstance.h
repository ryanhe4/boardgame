#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "DoELeaderAnimInstance.generated.h"

/**
 * The parent of a Leader's main AnimBP (ABP_Leader, #98). Each frame it reads how its Leader view moves and turns it
 * into the values the Locomotion layer blends on. Motion is taken from the view's own location from one frame to the
 * next, so it follows however the view is moved (walking along hexes, #97) without the view reporting it.
 */
UCLASS()
class DYNASTYOFERAS_API UDoELeaderAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	/** How fast the Leader walks over the board, in the mesh's own unscaled units per second, so the walk matches its feet. */
	UFUNCTION(BlueprintPure, Category = "Leader", meta = (BlueprintThreadSafe))
	float GetGroundSpeed() const { return GroundSpeed; }

	/** Whether the Leader is walking. */
	UFUNCTION(BlueprintPure, Category = "Leader", meta = (BlueprintThreadSafe))
	bool HasAcceleration() const { return bHasAcceleration; }

	/** Whether the Leader has stood still long enough to play a Relax animation. */
	UFUNCTION(BlueprintPure, Category = "Leader", meta = (BlueprintThreadSafe))
	bool ShouldEnterRelaxState() const { return bShouldEnterRelaxState; }

	/** Starts the wait for the next Relax over. Call it when a Relax animation ends, on the game thread: it is not thread safe. */
	UFUNCTION(BlueprintCallable, Category = "Leader")
	void RestartRelaxWait();

	/** How long the Leader stands still before it Relaxes, in seconds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Leader", meta = (ClampMin = 0))
	float EnterRelaxStateThreshold = 5.f;

	/** Slower than this (unscaled units per second) counts as standing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Leader", meta = (ClampMin = 0))
	float MinWalkSpeed = 3.f;

	/** Faster than this (unscaled units per second) is a jump into place, not a walk, and counts as standing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Leader", meta = (ClampMin = 0))
	float MaxWalkSpeed = 2000.f;

protected:
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Leader")
	float GroundSpeed = 0.f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Leader")
	bool bHasAcceleration = false;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Leader")
	bool bShouldEnterRelaxState = false;

private:
	FVector LastLocation = FVector::ZeroVector;
	bool bHasLastLocation = false;
	float StandingSeconds = 0.f;
};
