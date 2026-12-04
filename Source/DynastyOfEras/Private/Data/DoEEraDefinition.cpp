#include "Data/DoEEraDefinition.h"

#include "Data/DoEBarbarianDefinition.h"
#include "Data/DoETileDefinition.h"
#include "Rules/DoEActions.h"

UDoEEraDefinition::UDoEEraDefinition()
{
	DefinitionType = TEXT("EraDefinition");
}

namespace
{
	/** Converts one list of entries; false if any entry is invalid (see ToEraSpec). */
	bool ConvertEntries(const TArray<FDoEEraMarketEntry>& Entries, int32 MaxWonderCopies, TArray<DoE::Rules::FMarketEntry>& OutEntries)
	{
		for (const FDoEEraMarketEntry& Entry : Entries)
		{
			if (Entry.Tile == nullptr || Entry.Count < 1 || !Entry.Tile->ToTileSpec().IsSet())
			{
				return false;
			}
			// The Market and the Black Market only offer tiles that can be Acquired.
			if (!DoE::Rules::IsAcquirable(DoE::Data::ToRules(Entry.Tile->Category)))
			{
				return false;
			}
			if (Entry.Tile->Category == EDoETileCategory::Wonder && Entry.Count > MaxWonderCopies)
			{
				return false;
			}
			const FName TileId = Entry.Tile->GetTileId();
			if (OutEntries.ContainsByPredicate([TileId](const DoE::Rules::FMarketEntry& Added) { return Added.TileId == TileId; }))
			{
				return false;
			}
			OutEntries.Add({ TileId, Entry.Count });
		}
		return true;
	}
}

TOptional<DoE::Rules::FEraSpec> UDoEEraDefinition::ToEraSpec() const
{
	DoE::Rules::FEraSpec Spec;
	Spec.Era = DoE::Data::ToRules(Era);
	// Only one copy of a Wonder exists in the whole game, and none in the Black Market, where 2 Gold would buy it.
	if (!ConvertEntries(MarketTiles, 1, Spec.MarketTiles) || !ConvertEntries(BlackMarketTiles, 0, Spec.BlackMarketTiles))
	{
		return {};
	}
	for (const UDoEBarbarianDefinition* Card : BarbarianCards)
	{
		if (Card == nullptr || !Card->ToPenalty().IsSet())
		{
			return {};
		}
	}
	return Spec;
}
