#include "Data/DoETileDefinition.h"

#include "GAS/DoEGameplayTags.h"

const FPrimaryAssetType UDoETileDefinition::PrimaryAssetType(TEXT("TileDefinition"));

FPrimaryAssetId UDoETileDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetTileId());
}

DoE::Rules::FTileSpec UDoETileDefinition::ToTileSpec() const
{
	DoE::Rules::FTileSpec Spec;
	Spec.TileId = GetTileId();
	Spec.Category = DoE::Data::ToRules(Category);
	for (const EDoETerrain Terrain : AllowedTerrain)
	{
		Spec.AllowedTerrain.AddUnique(DoE::Data::ToRules(Terrain));
	}
	Spec.BaseVictoryPoints = BaseVictoryPoints;
	Spec.Cost = Cost.ToRules();
	Spec.Production = Production.ToRules();
	Spec.Culture = Culture;
	Spec.Science = Science;
	for (const FDoEAdjacencyBonus& Bonus : AdjacencyBonuses)
	{
		Spec.AdjacencyBonuses.Add(Bonus.ToRules());
	}
	return Spec;
}

FGameplayTag UDoETileDefinition::GetCategoryTag() const
{
	switch (Category)
	{
	case EDoETileCategory::Settlement: return DoE::Tags::Tile_Category_Settlement;
	case EDoETileCategory::Development: return DoE::Tags::Tile_Category_Development;
	case EDoETileCategory::Building: return DoE::Tags::Tile_Category_Building;
	case EDoETileCategory::Wonder: return DoE::Tags::Tile_Category_Wonder;
	case EDoETileCategory::GreatPerson: return DoE::Tags::Tile_Category_GreatPerson;
	}
	checkNoEntry();
	return FGameplayTag();
}
