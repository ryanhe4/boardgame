#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Data/DoEDataTypes.h"
#include "Rules/DoETerritory.h"
#include "DoETerritoryMapDefinition.generated.h"

/** The Terrain of one Territory hex, in axial coordinates. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEMapHex
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Q = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 R = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EDoETerrain Terrain = EDoETerrain::Plains;
};

/**
 * The Territory map every Player starts from, as content (ADR-0002): the Terrain of each hex.
 * The Capital is not set here; the rule core always puts it at the center.
 */
UCLASS(BlueprintType, Blueprintable)
class DYNASTYOFERAS_API UDoETerritoryMapDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	/**
	 * The map for the rule core (FTerritory::CreateInitial checks its shape).
	 * Unset if two entries name the same hex, since one would silently override the other.
	 */
	TOptional<DoE::Rules::FTerritoryMap> ToTerritoryMap() const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Map")
	TArray<FDoEMapHex> Hexes;
};
