#include "GAS/DoEActionHost.h"

#include "Data/DoETileDefinition.h"

TOptional<DoE::Rules::FTileSpec> IDoEActionHost::FindTileSpec(FName TileId) const
{
	const UDoETileDefinition* Definition = FindTileDefinition(TileId);
	return Definition ? Definition->ToTileSpec() : TOptional<DoE::Rules::FTileSpec>();
}
