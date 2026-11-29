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
};
