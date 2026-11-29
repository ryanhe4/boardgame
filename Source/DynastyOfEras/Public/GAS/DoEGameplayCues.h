#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectTypes.h"
#include "Rules/DoEHex.h"

class UDoETileDefinition;

/**
 * GameplayCue parameters for board presentation (ADR-0004): tile and city cues carry the Territory hex in Location
 * (X = Q, Y = R) and the tile definition as SourceObject. A GameplayCue Notify reads them back with GetCueHex.
 */
namespace DoE::GAS
{
	DYNASTYOFERAS_API FGameplayCueParameters MakeHexCueParameters(const DoE::Rules::FHex& Hex, const UDoETileDefinition* Tile);

	/** The Territory hex a tile or city cue is about. */
	DYNASTYOFERAS_API DoE::Rules::FHex GetCueHex(const FGameplayCueParameters& Parameters);
}
