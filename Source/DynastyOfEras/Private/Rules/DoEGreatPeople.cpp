#include "Rules/DoEGreatPeople.h"

namespace DoE::Rules
{
	EActionRejection CheckGreatPersonChoice(FName GreatPersonId, TOptional<EGreatPersonChoice> Choice)
	{
		if (GreatPersonId.IsNone())
		{
			return EActionRejection::NoGreatPersonChoice;
		}
		// Every Great Person can be spent for Gold or Population; only a missing choice is refused for now.
		return Choice.IsSet() ? EActionRejection::None : EActionRejection::GreatPersonChoiceNotAllowed;
	}

	FPlayerStock GreatPersonGain(EGreatPersonChoice Choice, const FGreatPersonRules& Rules)
	{
		FPlayerStock Gain;
		switch (Choice)
		{
		case EGreatPersonChoice::Gold:
			Gain.Resources.Gold = Rules.Gold;
			break;
		case EGreatPersonChoice::Population:
			Gain.Population = Rules.Population;
			break;
		}
		return Gain;
	}
}
