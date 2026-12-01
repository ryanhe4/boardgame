#pragma once

#include "CoreMinimal.h"
#include "Rules/DoEActions.h"
#include "Rules/DoETileSpec.h"

/**
 * What a Player does with a Great Person they just earned (ADR-0006). FGameFlow keeps the game's pool and each
 * turn's choices still to make; these rules judge a choice and say what it gives.
 */
namespace DoE::Rules
{
	/** How many Great People a Pantheon holds at most. */
	inline constexpr int32 PantheonSize = 2;

	/** What a Player does with a Great Person they earned. */
	enum class EGreatPersonChoice : uint8
	{
		/** Spend it for a fixed amount of Gold; also what a choice that runs out of time takes. */
		Gold,
		/** Spend it for a fixed amount of Population. */
		Population,
		/** Keep it in the Pantheon for its Passive, for good: only a Great Person with a Passive, and only while the Pantheon has room. */
		Pantheon,
		/** Use its one-time effect at once, which takes it out of the game: only a Great Person with a one-time effect. */
		UseNow,
	};

	/** The fixed amounts a spent Great Person gives, from the game's rules data. */
	struct FGreatPersonRules
	{
		int32 Gold = 0;
		int32 Population = 0;
	};

	/**
	 * Judges a choice for GreatPerson, the Great Person the Player has to choose for next (null when they have no
	 * choice left), given the Great People already in their Pantheon. Choice is unset when the request chose nothing.
	 * Keeping a Great Person without a Passive, or using one without a one-time effect, is GreatPersonChoiceNotAllowed;
	 * keeping one in a full Pantheon is PantheonFull.
	 */
	DYNASTYOFERAS_API EActionRejection CheckGreatPersonChoice(const FTileSpec* GreatPerson, TOptional<EGreatPersonChoice> Choice,
		TConstArrayView<FName> Pantheon);

	/**
	 * The rules for a Player whose Pantheon holds Great People with these Passives: the normal rules with each
	 * Passive's exception added. A Holding Area slot adds up; the other kinds are one away or two apart however many apply.
	 */
	DYNASTYOFERAS_API FRuleModifiers PantheonRuleModifiers(TConstArrayView<FGreatPersonPassive> Passives);

	/** What a choice gives in Gold or Population: nothing for keeping it. */
	DYNASTYOFERAS_API FPlayerStock GreatPersonGain(EGreatPersonChoice Choice, const FGreatPersonRules& Rules);
}
