#include "Data/DoEEraDefinition.h"

#include "Data/DoETileDefinition.h"
#include "Rules/DoEActions.h"

UDoEEraDefinition::UDoEEraDefinition()
{
	DefinitionType = TEXT("EraDefinition");
}

TOptional<DoE::Rules::FEraSpec> UDoEEraDefinition::ToEraSpec() const
{
	DoE::Rules::FEraSpec Spec;
	Spec.Era = DoE::Data::ToRules(Era);
	for (const FDoEEraMarketEntry& Entry : MarketTiles)
	{
		if (Entry.Tile == nullptr || Entry.Count < 1 || !Entry.Tile->ToTileSpec().IsSet())
		{
			return {};
		}
		// The Market only offers tiles that can be Acquired.
		if (!DoE::Rules::IsAcquirable(DoE::Data::ToRules(Entry.Tile->Category)))
		{
			return {};
		}
		// Only one copy of a Wonder exists in the whole game.
		if (Entry.Tile->Category == EDoETileCategory::Wonder && Entry.Count > 1)
		{
			return {};
		}
		const FName TileId = Entry.Tile->GetTileId();
		if (Spec.MarketTiles.ContainsByPredicate([TileId](const DoE::Rules::FMarketEntry& Added) { return Added.TileId == TileId; }))
		{
			return {};
		}
		Spec.MarketTiles.Add({ TileId, Entry.Count });
	}
	return Spec;
}
