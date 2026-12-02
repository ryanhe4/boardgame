#pragma once

#include "CoreMinimal.h"
#include "Data/DoEDataTypes.h"
#include "GameFramework/Actor.h"
#include "Rules/DoEHex.h"
#include "DoELeaderView.generated.h"

class ADoEGameState;
class ADoEPlayerState;
class ADoETerritoryBoard;
class UAnimInstance;
class UAnimMontage;
class UDoELeaderDefinition;
class UMaterialInterface;
class USkeletalMeshComponent;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDoEOnTeleportEffectPlayed, FVector, WorldLocation);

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
	FIntPoint GetLeaderHex() const { return FIntPoint(LeaderHex.Q, LeaderHex.R); }

	/** Whether the Leader is on its way to its Leader hex. */
	UFUNCTION(BlueprintPure, Category = "Leader")
	bool IsWalking() const { return !Waypoints.IsEmpty(); }

	virtual void Tick(float DeltaSeconds) override;

	/**
	 * The Roll Gathering (#104) takes the Leader off its hex: it stops walking and turning, and stays wherever
	 * TeleportToGathering puts it, while a new Leader hex is only remembered, until ReturnToLeaderHex.
	 */
	UFUNCTION(BlueprintCallable, Category = "Leader|Roll Gathering")
	void HoldForRollGathering();

	/** Whether the Roll Gathering holds the Leader off its hex. */
	UFUNCTION(BlueprintPure, Category = "Leader|Roll Gathering")
	bool IsHeldForRollGathering() const { return bHeldForRollGathering; }

	/**
	 * Moves the Leader at once to WorldLocation, facing WorldRotation, and puts its weapon away until ReturnToLeaderHex.
	 * Plays the look's TeleportEffect where the Leader leaves and where it lands.
	 */
	UFUNCTION(BlueprintCallable, Category = "Leader|Roll Gathering")
	void TeleportToGathering(const FVector& WorldLocation, const FRotator& WorldRotation);

	/**
	 * How far the Leader, weapon included, has dissolved: 0 solid, 1 gone. The board view sets it every frame while
	 * the Leader vanishes and appears. It goes into the look's DissolveParameter on every material of Mesh and Weapon;
	 * a look without one leaves the materials as they are.
	 */
	UFUNCTION(BlueprintCallable, Category = "Leader|Roll Gathering")
	void SetDissolve(float Amount);

	UFUNCTION(BlueprintPure, Category = "Leader|Roll Gathering")
	float GetDissolve() const { return Dissolve; }

	/**
	 * Fires each time the look's TeleportEffect is played, with where: once where the Leader leaves and once where it
	 * lands. Never for a look without one. It fires even where nothing renders (a dedicated server, -nullrhi).
	 */
	UPROPERTY(BlueprintAssignable, Category = "Leader|Roll Gathering")
	FDoEOnTeleportEffectPlayed OnTeleportEffectPlayed;

	/**
	 * The Leader strikes its dice: it plays the look's DiceRollMontage from StartSeconds into it; a look without one
	 * just stands. The board view picks the moment and StartSeconds so that the look's DiceStrikeHitSeconds comes as
	 * the dice start rolling.
	 */
	UFUNCTION(BlueprintCallable, Category = "Leader|Roll Gathering")
	void BeginDiceStrike(float StartSeconds = 0.f);

	/** The dice montage the Leader has struck with since BeginDiceStrike, until ReturnToLeaderHex; null otherwise. */
	UFUNCTION(BlueprintPure, Category = "Leader|Roll Gathering")
	UAnimMontage* GetDiceStrikeMontage() const { return DiceStrikeMontage; }

	/** Where in the dice montage the last BeginDiceStrike started it, in seconds. */
	float GetDiceStrikeStartSeconds() const { return DiceStrikeStartSeconds; }

	/** Seconds into the look's DiceRollMontage at which the fist hits the dice; 0 for a look without one. */
	float GetDiceStrikeHitSeconds() const;

	/**
	 * Ends the hold: the Leader stands at once on its latest Leader hex, facing its owner, holding the current Era's
	 * weapon again. Plays the look's TeleportEffect where the Leader leaves and where it lands.
	 */
	UFUNCTION(BlueprintCallable, Category = "Leader|Roll Gathering")
	void ReturnToLeaderHex();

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

	/** Puts Dissolve into the applied look's DissolveParameter on every material of Mesh and Weapon. */
	void ApplyDissolve();

	/** Plays the applied look's TeleportEffect at WorldLocation, if it has one. */
	void PlayTeleportEffect(const FVector& WorldLocation);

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
	/** The way the Leader faces standing still, in the board's space: towards its owner. */
	FRotator GetRestRotation() const;

	UPROPERTY()
	TObjectPtr<ADoETerritoryBoard> ShownBoard;
	UPROPERTY()
	TSubclassOf<UAnimInstance> LinkedAnimLayerClass;

	DoE::Rules::FHex LeaderHex;

	/** Whether LeaderHex comes from the shown Player's Territory, not the default before their Territory exists. */
	bool bHasLeaderHex = false;

	/** Hexes still to walk through, the last one LeaderHex. Empty when standing. */
	TArray<DoE::Rules::FHex> Waypoints;

	/** Where the walk to Waypoints[0] started, in the board's space. */
	FVector SegmentStart = FVector::ZeroVector;

	/** How far along the walk to Waypoints[0] the Leader is, from 0 to 1. */
	float SegmentAlpha = 0.f;

	FLinearColor PlayerColor = FLinearColor::White;

	bool bHeldForRollGathering = false;

	UPROPERTY()
	TObjectPtr<UAnimMontage> DiceStrikeMontage;

	float DiceStrikeStartSeconds = 0.f;

	/** Whether the weapon is put away for the Roll Gathering, from TeleportToGathering until ReturnToLeaderHex. */
	bool bWeaponStowed = false;

	float Dissolve = 0.f;

	/**
	 * The Weapon's own override material for each slot ApplyDissolve gave a dynamic instance, so a new weapon gets
	 * its own materials back instead of the old weapon's dissolving ones.
	 */
	UPROPERTY()
	TMap<int32, TObjectPtr<UMaterialInterface>> WeaponMaterialsBeforeDissolve;
};
