#pragma once

#include "CoreMinimal.h"
#include "Data/DoEDefinitionAsset.h"
#include "Data/DoEDataTypes.h"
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

/** One Era, as content (ADR-0002): which Era it is and the tiles it brings to the Market. */
UCLASS(BlueprintType)
class DYNASTYOFERAS_API UDoEEraDefinition : public UDoEDefinitionAsset
{
	GENERATED_BODY()

public:
	UDoEEraDefinition();

	/** The Era for the rule core. Unset if an entry has no tile or a count below 1, if two entries name the same tile, if a Wonder has more than one copy, if an entry's tile cannot be Acquired (DoE::Rules::IsAcquirable), or if an entry's tile is invalid (UDoETileDefinition::ToTileSpec). */
	TOptional<DoE::Rules::FEraSpec> ToEraSpec() const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Era")
	EDoEEra Era = EDoEEra::Ancient;

	/** One entry per tile type. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Era")
	TArray<FDoEEraMarketEntry> MarketTiles;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Era|Display")
	FText DisplayName;
};
