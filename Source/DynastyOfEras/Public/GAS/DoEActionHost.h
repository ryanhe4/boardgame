#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "DoEActionHost.generated.h"

class UDoETileDefinition;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UDoEActionHost : public UInterface
{
	GENERATED_BODY()
};

/**
 * What the action Abilities need from the running game beyond the acting Player's own state: the Market and
 * the tile definitions. The GameMode implements it over FGameFlow (#9); tests use a stand-in. A Player's
 * PlayerState is given its host with ADoEPlayerState::SetActionHost.
 */
class DYNASTYOFERAS_API IDoEActionHost
{
	GENERATED_BODY()

public:
	/** The tile ids in Market Sector 1 to 6; empty for any other Sector. */
	virtual TConstArrayView<FName> GetMarketSector(int32 Sector) const = 0;

	/** Removes one copy of TileId from the Sector. Returns false, changing nothing, if the Sector does not hold it. */
	virtual bool TakeMarketTile(int32 Sector, FName TileId) = 0;

	/** The definition of the tile type with this id, or null if there is none. */
	virtual const UDoETileDefinition* FindTileDefinition(FName TileId) const = 0;
};
