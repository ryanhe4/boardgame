#pragma once

#include "CoreMinimal.h"
#include "Data/DoEDataTypes.h"
#include "Data/DoEDefinitionAsset.h"
#include "DoELeaderDefinition.generated.h"

class UAnimInstance;
class UAnimMontage;
class UNiagaraSystem;
class USkeletalMesh;
class UStaticMesh;

/** A Leader's name and look, as content (ADR-0002). This asset holds no rule data. */
UCLASS(BlueprintType)
class DYNASTYOFERAS_API UDoELeaderDefinition : public UDoEDefinitionAsset
{
	GENERATED_BODY()

public:
	UDoELeaderDefinition();

	/** The weapon the Leader holds in Era: its own WeaponMeshByEra entry, else the nearest earlier Era's, else none (null). */
	TSoftObjectPtr<UStaticMesh> GetWeaponMeshFor(EDoEEra Era) const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leader")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leader|Display")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leader|Display")
	TSoftClassPtr<UAnimInstance> AnimClass;

	/** The Linked Anim Layer that gives AnimClass this look's animations (a child of MasterAnimLayer_Leader). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leader|Display")
	TSoftClassPtr<UAnimInstance> AnimLayerClass;

	/** How much the Mesh is scaled on the board, so the Leader fits inside one hex. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leader|Display", meta = (ClampMin = 0.01))
	float Scale = 1.f;

	/**
	 * The vector parameter of the Mesh's materials that takes the Player's Player Color, such as a tint the material
	 * multiplies into its masked area only. None leaves the materials untinted.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leader|Display")
	FName TintParameter;

	/** The weapon the Leader holds in each Era. An Era left out, or left empty, keeps the previous Era's weapon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leader|Display")
	TMap<EDoEEra, TSoftObjectPtr<UStaticMesh>> WeaponMeshByEra;

	/** The socket on Mesh the weapon is attached to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leader|Display")
	FName WeaponSocket;

	/**
	 * The montage the Leader plays at the Roll Gathering (#104) to strike its dice with its fist, its weapon put away.
	 * The dice start rolling on the board view's settings, not on a notify in this montage: the Leader starts it so that
	 * DiceStrikeHitSeconds comes as the dice start. None: the Leader just stands, and the dice roll at the same time.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leader|Display")
	TSoftObjectPtr<UAnimMontage> DiceRollMontage;

	/**
	 * Seconds into DiceRollMontage at which the fist hits the table (its frame divided by its frame rate). Measure it from
	 * the animation, such as the frame the hands are lowest, so the dice start rolling as the fist lands.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leader|Display", meta = (ClampMin = 0, Units = "s"))
	float DiceStrikeHitSeconds = 0.f;

	/**
	 * The scalar parameter of the Mesh's and the weapon's materials that dissolves them: 0 solid, 1 gone, such as
	 * DissolveAmount of MF_ComputeCombatHitDissolveFX. The Roll Gathering (#104) fades the Leader out and in with it.
	 * None leaves the materials as they are: the Leader then vanishes and appears at once.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leader|Display")
	FName DissolveParameter;

	/** The effect played where the Leader teleports from and where it lands, in the Roll Gathering. None plays nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leader|Display")
	TSoftObjectPtr<UNiagaraSystem> TeleportEffect;
};
