#include "GAS/DoEGameplayCues.h"

#include "Data/DoETileDefinition.h"

namespace DoE::GAS
{
	FGameplayCueParameters MakeHexCueParameters(const DoE::Rules::FHex& Hex, const UDoETileDefinition* Tile)
	{
		FGameplayCueParameters Parameters;
		Parameters.Location = FVector(Hex.Q, Hex.R, 0.0);
		Parameters.SourceObject = Tile;
		return Parameters;
	}

	DoE::Rules::FHex GetCueHex(const FGameplayCueParameters& Parameters)
	{
		return DoE::Rules::FHex(FMath::RoundToInt32(Parameters.Location.X), FMath::RoundToInt32(Parameters.Location.Y));
	}
}
