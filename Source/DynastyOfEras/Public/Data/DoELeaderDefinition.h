#pragma once

#include "CoreMinimal.h"
#include "Data/DoEDataTypes.h"
#include "Data/DoEDefinitionAsset.h"
#include "DoELeaderDefinition.generated.h"

class UAnimInstance;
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

	/** How much the Mesh is scaled on the board, so the Leader fits inside one hex. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leader|Display", meta = (ClampMin = 0.01))
	float Scale = 1.f;

	/** The weapon the Leader holds in each Era. An Era left out, or left empty, keeps the previous Era's weapon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leader|Display")
	TMap<EDoEEra, TSoftObjectPtr<UStaticMesh>> WeaponMeshByEra;

	/** The socket on Mesh the weapon is attached to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leader|Display")
	FName WeaponSocket;
};
