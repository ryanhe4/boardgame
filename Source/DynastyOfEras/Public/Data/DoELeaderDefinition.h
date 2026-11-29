#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DoELeaderDefinition.generated.h"

class UAnimInstance;
class USkeletalMesh;

/** A Leader's look, as content (ADR-0002). Presentation only: no rule reads it. */
UCLASS(BlueprintType, Blueprintable)
class DYNASTYOFERAS_API UDoELeaderDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leader")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leader|Display")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Leader|Display")
	TSoftClassPtr<UAnimInstance> AnimClass;
};
