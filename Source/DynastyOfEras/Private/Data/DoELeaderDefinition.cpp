#include "Data/DoELeaderDefinition.h"

const FPrimaryAssetType UDoELeaderDefinition::PrimaryAssetType(TEXT("LeaderDefinition"));

FPrimaryAssetId UDoELeaderDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetFName());
}
