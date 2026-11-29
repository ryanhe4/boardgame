#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DoEDefinitionAsset.generated.h"

/**
 * Base of the content definition DataAssets (ADR-0002). Each subclass is one Primary Asset Type,
 * registered in DefaultGame.ini, and an asset's id is its name. The Asset Manager reports two assets
 * of the same type with the same name as a duplicate PrimaryAssetID.
 */
UCLASS(Abstract)
class DYNASTYOFERAS_API UDoEDefinitionAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override final;

protected:
	/** Set by each subclass constructor: the Primary Asset Type its assets register as. */
	FPrimaryAssetType DefinitionType;
};
