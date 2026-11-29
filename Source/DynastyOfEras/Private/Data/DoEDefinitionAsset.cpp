#include "Data/DoEDefinitionAsset.h"

FPrimaryAssetId UDoEDefinitionAsset::GetPrimaryAssetId() const
{
	// The class default object is the type itself, not an asset of it.
	if (HasAnyFlags(RF_ClassDefaultObject))
	{
		return FPrimaryAssetId();
	}
	return FPrimaryAssetId(DefinitionType, GetFName());
}
