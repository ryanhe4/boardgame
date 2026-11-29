#pragma once

#include "CoreMinimal.h"
#include "Data/DoETileDefinition.h"
#include "GAS/DoEActionHost.h"
#include "DoETestActionHost.generated.h"

/** Test-only action host: a Market the test fills by hand and tile definitions it creates. */
UCLASS(NotBlueprintable, HideDropdown)
class UDoETestActionHost : public UObject, public IDoEActionHost
{
	GENERATED_BODY()

public:
	virtual TConstArrayView<FName> GetMarketSector(int32 Sector) const override
	{
		return Sector >= 1 && Sector <= 6 ? TConstArrayView<FName>(Market[Sector - 1]) : TConstArrayView<FName>();
	}

	virtual bool TakeMarketTile(int32 Sector, FName TileId) override
	{
		return Sector >= 1 && Sector <= 6 && Market[Sector - 1].RemoveSingle(TileId) == 1;
	}

	virtual const UDoETileDefinition* FindTileDefinition(FName TileId) const override
	{
		const TObjectPtr<UDoETileDefinition>* Found = Tiles.Find(TileId);
		return Found ? Found->Get() : nullptr;
	}

	/** Creates a tile definition allowed on Plains, owned by this host. */
	UDoETileDefinition& AddTile(FName TileId, EDoETileCategory Category = EDoETileCategory::Development)
	{
		UDoETileDefinition* Tile = NewObject<UDoETileDefinition>(this, TileId);
		Tile->Category = Category;
		Tile->AllowedTerrain = { EDoETerrain::Plains };
		Tiles.Add(TileId, Tile);
		return *Tile;
	}

	TArray<FName> Market[6];

private:
	UPROPERTY()
	TMap<FName, TObjectPtr<UDoETileDefinition>> Tiles;
};
