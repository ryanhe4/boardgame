#pragma once

#include "CoreMinimal.h"
#include "Data/DoEDataTypes.h"
#include "GameFramework/Actor.h"
#include "DoELeaderView.generated.h"

class ADoEGameState;
class ADoEPlayerState;
class ADoETerritoryBoard;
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

	/** The axial hex (X = Q, Y = R) the Leader stands on. */
	UFUNCTION(BlueprintPure, Category = "Leader")
	FIntPoint GetLeaderHex() const { return LeaderHex; }

	/** The Leader look drawn; null when the game has none. */
	UFUNCTION(BlueprintPure, Category = "Leader")
	UDoELeaderDefinition* GetLeaderDefinition() const { return AppliedDefinition; }

	UFUNCTION(BlueprintPure, Category = "Leader")
	USkeletalMeshComponent* GetMesh() const { return Mesh; }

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

	FIntPoint LeaderHex = FIntPoint::ZeroValue;
};
