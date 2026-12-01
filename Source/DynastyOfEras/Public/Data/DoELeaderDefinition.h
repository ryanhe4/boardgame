#pragma once

#include "CoreMinimal.h"
#include "Data/DoEDefinitionAsset.h"
#include "DoELeaderDefinition.generated.h"

class UAnimInstance;
class USkeletalMesh;

/** A Leader's name and look, as content (ADR-0002). This asset holds no rule data. */
UCLASS(BlueprintType)
class DYNASTYOFERAS_API UDoELeaderDefinition : public UDoEDefinitionAsset
{
	GENERATED_BODY()

public:
	UDoELeaderDefinition();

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
};
