#pragma once

#include "CoreMinimal.h"

/** Small values that tile rules and the rules that differ between Players (FRuleModifiers) both speak of. */
namespace DoE::Rules
{
	/** An amount of each resource: a tile's cost or what it produces. */
	struct FResources
	{
		int32 Gold = 0;
		int32 Food = 0;
		int32 Materials = 0;
		int32 Luxuries = 0;

		bool operator==(const FResources& Other) const = default;

		FResources& operator+=(const FResources& Other)
		{
			Gold += Other.Gold;
			Food += Other.Food;
			Materials += Other.Materials;
			Luxuries += Other.Luxuries;
			return *this;
		}
	};

	/** The Territory totals a tile adds to while placed. */
	enum class ETerritoryStat : uint8
	{
		Culture,
		Science,
		Military,
	};

	/** One Trait of a tile type, named by its Tile.Trait.* tag. */
	struct FTileTrait
	{
		FName Tag;
	};
}
