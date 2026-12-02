#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DoERollGatheringDie.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 * One die the Roll Gathering (#104) draws in front of a Leader: a Hero-sized SM_Dice. The board view places it and
 * moves it along its roll with SetRollAlpha; the roll is a fixed path, not physics, that always comes to rest with
 * the face of its value up, so the scene plays the same with or without rendering. It is never replicated and holds
 * no rule data: the value comes from the Player's Action Die. Blueprint children set the looks (ADR-0002): the
 * mesh, its faces and its dissolve parameter.
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API ADoERollGatheringDie : public AActor
{
	GENERATED_BODY()

public:
	ADoERollGatheringDie();

	/** Sets the roll: from Start to rest at Landing, both on the surface the die lies on. Puts the die at Start. */
	void SetRollPath(const FVector& Start, const FVector& Landing);

	/** The value (1 to 6) the die comes to rest on. Out of range values are clamped. */
	UFUNCTION(BlueprintCallable, Category = "Die")
	void SetValue(int32 Value);

	UFUNCTION(BlueprintPure, Category = "Die")
	int32 GetValue() const { return TargetValue; }

	/** Places the die Alpha (0 to 1) of the way along its roll: at 1 it lies still at Landing, its value's face up. */
	UFUNCTION(BlueprintCallable, Category = "Die")
	void SetRollAlpha(float Alpha);

	/** Where the die comes to rest: the Landing it was given, raised by half its size so it lies on that surface. */
	UFUNCTION(BlueprintPure, Category = "Die")
	FVector GetRestLocation() const;

	/** The pip count on the face that points up now, read from FaceDirections and the die's rotation. */
	UFUNCTION(BlueprintPure, Category = "Die")
	int32 GetTopValue() const;

	/**
	 * How far the die has dissolved: 0 solid, 1 gone. The board view sets it every frame while the die appears and
	 * vanishes. It goes into DissolveParameter on every material of the die's mesh.
	 */
	UFUNCTION(BlueprintCallable, Category = "Die")
	void SetDissolve(float Amount);

	UFUNCTION(BlueprintPure, Category = "Die")
	float GetDissolve() const { return Dissolve; }

	/**
	 * The scalar parameter of the die's materials that dissolves it, set by a Blueprint child with its materials
	 * (BP_DoERollGatheringDie: MF_ComputeCombatHitDissolveFX's DissolveAmount). None, the default, leaves the materials
	 * as they are: the die then appears and vanishes at once.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Die|Display")
	FName DissolveParameter;

	UFUNCTION(BlueprintPure, Category = "Die")
	UStaticMeshComponent* GetMesh() const { return Mesh; }

	/**
	 * The die's mesh, set by a Blueprint child (BP_DoERollGatheringDie: the third-party SM_Dice, which a clone without
	 * it lacks). With none the die draws nothing but still rolls.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Die|Display")
	TSoftObjectPtr<UStaticMesh> DieMesh;

	/** The edge length of the die in world units, about a Hero's height; the mesh is scaled to it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Die|Display", meta = (ClampMin = 1))
	float DieSize = 80.f;

	/**
	 * Which way, in the mesh's own space, the face with each pip count points: entry 0 for 1 pip, up to entry 5 for 6
	 * pips. Each a unit axis. The default is a plain die (1 +Z, 2 +X, 3 +Y, 4 -Y, 5 -X, 6 -Z); a Blueprint child names
	 * its own mesh's faces (BP_DoERollGatheringDie: SM_Dice's, checked in PIE, 1 -Y, 2 -X, 3 +Z, 4 -Z, 5 +X, 6 +Y).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Die|Display", EditFixedSize)
	TArray<FVector> FaceDirections;

	/*
	 * The roll, a fixed path in two parts. It sets off fast, bouncing and tumbling forward, and slows down until it comes
	 * up onto the edge it last turns over; then it falls over that edge onto its value's face, faster and faster, and
	 * lies still. TipShare is the fall's share of the roll; the tumble takes the rest.
	 */

	/** How many full turns the die makes, from the start of its roll until it lies on its face. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Die|Roll", meta = (ClampMin = 0.25))
	float RollTurns = 1.25f;

	/** How high the die bounces at the first bounce, just after the strike; each next bounce is lower. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Die|Roll", meta = (ClampMin = 0))
	float BounceHeight = 70.f;

	/** How many bounces the die makes at the start of the tumble. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Die|Roll", meta = (ClampMin = 0))
	int32 Bounces = 3;

	/** How much lower each bounce is than the one before (0 to 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Die|Roll", meta = (ClampMin = 0, ClampMax = 1))
	float BounceFalloff = 0.4f;

	/** The share of the tumble the bounces take (0 to 1); the die rolls along the table for the rest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Die|Roll", meta = (ClampMin = 0, ClampMax = 1))
	float BouncingShare = 0.5f;

	/**
	 * How fast the die still turns when it comes up onto its last edge, as a share of its average speed over the tumble
	 * (0 to 1). Low: it nearly stops on the edge before it falls over. 0 stops it there for an instant.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Die|Roll", meta = (ClampMin = 0, ClampMax = 1))
	float EdgeSpeedShare = 0.15f;

	/** The share of the roll (0 to 1) the die takes to fall over its last edge onto its face, at the end. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Die|Roll", meta = (ClampMin = 0, ClampMax = 1))
	float TipShare = 0.2f;

protected:
	virtual void BeginPlay() override;

private:
	/** The rotation the die rests in: its value's face up, turned to face along its roll. */
	FQuat GetRestRotation() const;

	/** The horizontal unit vector the die rolls along. */
	FVector GetHeading() const;

	/** How high the die is in the air, at Tumble (0 to 1) of the way through the tumble's bounces. */
	double GetBounceHeight(float Tumble) const;

	UPROPERTY(VisibleAnywhere, Category = "Die")
	TObjectPtr<UStaticMeshComponent> Mesh;

	FVector RollStart = FVector::ZeroVector;
	FVector RollLanding = FVector::ZeroVector;
	int32 TargetValue = 1;
	float RollAlpha = 0.f;
	float Dissolve = 0.f;
};
