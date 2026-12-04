#pragma once

#include "CoreMinimal.h"
#include "Data/DoEDefinitionAsset.h"
#include "Data/DoEDataTypes.h"
#include "DoEEraDefinition.generated.h"

class UDoEBarbarianDefinition;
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

/** One Era, as content (ADR-0002): which Era it is and the tiles it brings to the Market and the Black Market. */
UCLASS(BlueprintType)
class DYNASTYOFERAS_API UDoEEraDefinition : public UDoEDefinitionAsset
{
	GENERATED_BODY()

public:
	UDoEEraDefinition();

	/**
	 * The Era for the rule core. Unset if an entry of either list has no tile or a count below 1, if two entries of one list
	 * name the same tile, if a Wonder has more than one copy in the Market or any in the Black Market, if an entry's tile
	 * cannot be Acquired (DoE::Rules::IsAcquirable), if an entry's tile is invalid (UDoETileDefinition::ToTileSpec), or if a Barbarian card is missing or invalid
	 * (UDoEBarbarianDefinition::ToPenalty).
	 */
	TOptional<DoE::Rules::FEraSpec> ToEraSpec() const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Era")
	EDoEEra Era = EDoEEra::Ancient;

	/** One entry per tile type. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Era")
	TArray<FDoEEraMarketEntry> MarketTiles;

	/**
	 * The Era's own Black Market tiles, apart from MarketTiles (they may name the same tile types): BlackMarketSize of
	 * them are dealt when the Era starts. One entry per tile type; no Wonder.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Era")
	TArray<FDoEEraMarketEntry> BlackMarketTiles;

	/**
	 * The Barbarian cards the Era may reveal: one of them is drawn when the Era starts and strikes the Players with the
	 * lowest Military when it ends. Empty: no Barbarians in this Era.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Era")
	TArray<TObjectPtr<UDoEBarbarianDefinition>> BarbarianCards;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Era|Display")
	FText DisplayName;
};
