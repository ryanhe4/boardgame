#include "Data/DoEEraDefinition.h"

#include "Data/DoETileDefinition.h"

const FPrimaryAssetType UDoEEraDefinition::PrimaryAssetType(TEXT("EraDefinition"));

FPrimaryAssetId UDoEEraDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetFName());
}

TOptional<DoE::Rules::FEraSpec> UDoEEraDefinition::ToEraSpec() const
{
	DoE::Rules::FEraSpec Spec;
	Spec.Order = Order;
	for (const FDoEEraMarketEntry& Entry : MarketTiles)
	{
		if (Entry.Tile == nullptr || Entry.Count < 1)
		{
			return {};
		}
		Spec.MarketTiles.Add({ Entry.Tile->GetTileId(), Entry.Count });
	}
	return Spec;
}
