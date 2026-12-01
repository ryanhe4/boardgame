#pragma once

#include "CoreMinimal.h"
#include "Data/DoEDataTypes.h"
#include "GameFramework/Actor.h"
#include "DoELeaderView.generated.h"

class ADoEGameState;
class ADoEPlayerState;
class ADoETerritoryBoard;
class UAnimInstance;
class UDoELeaderDefinition;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/**
 * One Player's Leader on their Territory board (#12): a character standing on the Leader hex. Its ADoETerritoryBoard
 * owns it, keeps it attached and calls ShowLeaderOf whenever the shown Territory changes. It only reads replicated
 * state (the Territory's Leader hex and the GameState's Leader look), so it works the same on the server and on
 * clients and the rules never wait for it. Blueprint children set the looks (ADR-0002).
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API ADoELeaderView : public AActor
{
	GENERATED_BODY()

public:
	ADoELeaderView();

	/** Stands Player's Leader on their Leader hex of Board and draws it with the game's Leader look. Null hides it. */
	UFUNCTION(BlueprintCallable, Category = "Leader")
	void ShowLeaderOf(ADoEPlayerState* Player, ADoETerritoryBoard* Board);

	UFUNCTION(BlueprintPure, Category = "Leader")
	ADoEPlayerState* GetShownPlayer() const { return ShownPlayer; }

	/** The axial hex (X = Q, Y = R) the Leader stands on, or walks to. */
	UFUNCTION(BlueprintPure, Category = "Leader")
	FIntPoint GetLeaderHex() const { return LeaderHex; }

	/** Whether the Leader is on its way to its Leader hex. */
	UFUNCTION(BlueprintPure, Category = "Leader")
	bool IsWalking() const { return !Waypoints.IsEmpty(); }

	virtual void Tick(float DeltaSeconds) override;

	/** Seconds the Leader takes to walk from one hex to the next. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leader|Movement", meta = (ClampMin = 0.01))
	float SecondsPerHex = 0.5f;

	/** How fast a walking Leader turns to where it walks (rotation interpolation speed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leader|Movement", meta = (ClampMin = 0))
	float WalkTurnSpeed = 10.f;

	/** How fast a Leader that has stopped turns back to face its owner (rotation interpolation speed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leader|Movement", meta = (ClampMin = 0))
	float RestTurnSpeed = 3.f;

	/** The Leader look drawn; null when the game has none. */
	UFUNCTION(BlueprintPure, Category = "Leader")
	UDoELeaderDefinition* GetLeaderDefinition() const { return AppliedDefinition; }

	UFUNCTION(BlueprintPure, Category = "Leader")
	USkeletalMeshComponent* GetMesh() const { return Mesh; }

	/** The look's animation layer linked into the Leader's main animation; null when the look has none. */
	UFUNCTION(BlueprintPure, Category = "Leader")
	TSubclassOf<UAnimInstance> GetAnimLayerClass() const { return LinkedAnimLayerClass; }

	/** The Player Color the Leader wears: its Player's, or white while they have no Seat. */
	UFUNCTION(BlueprintPure, Category = "Leader")
	FLinearColor GetPlayerColor() const { return PlayerColor; }

	/** The weapon in the Leader's hand, attached to Mesh at the look's WeaponSocket. Hidden, with no mesh, while the Leader holds none. */
	UFUNCTION(BlueprintPure, Category = "Leader")
	UStaticMeshComponent* GetWeapon() const { return Weapon; }

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Puts the GameState's Leader look on the Leader: mesh and animation on Mesh, scale on the actor. */
	UFUNCTION()
	void HandleLeaderDefinitionChanged();

	UFUNCTION()
	void HandleSeatChanged(ADoEPlayerState* Player);

	/** Puts the shown Player's Player Color into the Leader look's TintParameter on every material of Mesh. */
	void ApplyPlayerColor();

	UFUNCTION()
	void HandleEraStarted(EDoEEra Era);

	/** Puts the current Era's weapon of the applied look in the Leader's hand (UDoELeaderDefinition::GetWeaponMeshFor). */
	void UpdateWeapon();

	UPROPERTY()
	TObjectPtr<ADoEGameState> GameState;

	UPROPERTY(VisibleAnywhere, Category = "Leader")
	TObjectPtr<USkeletalMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Leader")
	TObjectPtr<UStaticMeshComponent> Weapon;

	UPROPERTY()
	TObjectPtr<ADoEPlayerState> ShownPlayer;

	UPROPERTY()
	TObjectPtr<UDoELeaderDefinition> AppliedDefinition;

	/** Stands the Leader on LeaderHex at once, facing its owner. */
	void StandOnLeaderHex();
	/** Sets off from where the Leader is along the line of hexes to LeaderHex. */
	void WalkToLeaderHex();
	/** Where the Leader stands on Hex, in the board's space (its relative location, since it is attached to the board). */
	FVector GetStandingLocation(const FIntPoint& Hex) const;
	/** The way the Leader faces standing still, in the board's space: towards its owner. */
	FRotator GetRestRotation() const;

	UPROPERTY()
	TObjectPtr<ADoETerritoryBoard> ShownBoard;
	UPROPERTY()
	TSubclassOf<UAnimInstance> LinkedAnimLayerClass;

	FIntPoint LeaderHex = FIntPoint::ZeroValue;

	/** Whether LeaderHex comes from the shown Player's Territory, not the default before their Territory exists. */
	bool bHasLeaderHex = false;

	/** Hexes still to walk through, the last one LeaderHex. Empty when standing. */
	TArray<FIntPoint> Waypoints;

	/** Where the walk to Waypoints[0] started, in the board's space. */
	FVector SegmentStart = FVector::ZeroVector;

	/** How far along the walk to Waypoints[0] the Leader is, from 0 to 1. */
	float SegmentAlpha = 0.f;

	FLinearColor PlayerColor = FLinearColor::White;
};
