#pragma once

#include "CoreMinimal.h"
#include "Rules/DoETileSpec.h"

namespace DoE::Test
{
	/**
	 * A tile lookup that knows no tile type, for rules calls on a Territory none of whose placed tiles needs its rules
	 * (no Livestock): pass it where a DoE::Rules::FTileSpecLookup is asked for.
	 */
	inline TOptional<DoE::Rules::FTileSpec> NoTileSpec(FName TileId)
	{
		return {};
	}
}
