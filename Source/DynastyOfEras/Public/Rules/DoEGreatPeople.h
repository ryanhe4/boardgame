#pragma once

#include "CoreMinimal.h"
#include "Rules/DoEActions.h"

/**
 * What a Player does with a Great Person they just earned (ADR-0006). FGameFlow keeps the game's pool and each
 * turn's choices still to make; these rules judge a choice and say what it gives.
 */
namespace DoE::Rules
{
	/** What a Player does with a Great Person they earned. #90 and #86 add keeping it and using it. */
	enum class EGreatPersonChoice : uint8
	{
		/** Spend it for a fixed amount of Gold; also what a choice that runs out of time takes. */
		Gold,
		/** Spend it for a fixed amount of Population. */
		Population,
	};

	/** The fixed amounts a spent Great Person gives, from the game's rules data. */
	struct FGreatPersonRules
	{
		int32 Gold = 0;
		int32 Population = 0;
	};

	/**
	 * Judges a choice for GreatPersonId, the Great Person the Player has to choose for next (None when they have no
	 * choice left). Choice is unset when the request chose nothing.
	 */
	DYNASTYOFERAS_API EActionRejection CheckGreatPersonChoice(FName GreatPersonId, TOptional<EGreatPersonChoice> Choice);

	/** What spending a Great Person by Choice gives. */
	DYNASTYOFERAS_API FPlayerStock GreatPersonGain(EGreatPersonChoice Choice, const FGreatPersonRules& Rules);
}
