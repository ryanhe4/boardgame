#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Rules/DoETileSpec.h"
#include "DoEEraDefinition.generated.h"

class UDoETileDefinition;

/** How many copies of one tile an Era puts into the Market. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEEraMarketEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UDoETileDefinition> Tile;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = 1))
	int32 Count = 1;
};

/** One Era, as content (ADR-0002): its place in the Era order and the tiles it brings to the Market. */
UCLASS(BlueprintType, Blueprintable)
class DYNASTYOFERAS_API UDoEEraDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	/** The Era for the rule core. Unset if an entry has no tile or a count below 1. */
	TOptional<DoE::Rules::FEraSpec> ToEraSpec() const;

	/** Position in the fixed Era order: Ancient is 0, Industrial is 4. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Era", meta = (ClampMin = 0))
	int32 Order = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Era")
	TArray<FDoEEraMarketEntry> MarketTiles;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Era|Display")
	FText DisplayName;
};
