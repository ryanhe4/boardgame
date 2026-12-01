#include "Rules/DoEGreatPeople.h"

namespace DoE::Rules
{
	EActionRejection CheckGreatPersonChoice(const FTileSpec* GreatPerson, TOptional<EGreatPersonChoice> Choice,
		TConstArrayView<FName> Pantheon)
	{
		if (GreatPerson == nullptr)
		{
			return EActionRejection::NoGreatPersonChoice;
		}
		if (!Choice.IsSet())
		{
			return EActionRejection::GreatPersonChoiceNotAllowed;
		}
		if (Choice.GetValue() == EGreatPersonChoice::Pantheon)
		{
			if (!GreatPerson->GreatPersonPassive.IsSet())
			{
				return EActionRejection::GreatPersonChoiceNotAllowed;
			}
			if (Pantheon.Num() >= PantheonSize)
			{
				return EActionRejection::PantheonFull;
			}
		}
		if (Choice.GetValue() == EGreatPersonChoice::UseNow && !GreatPerson->GreatPersonOneShot.IsSet())
		{
			return EActionRejection::GreatPersonChoiceNotAllowed;
		}
		// Every Great Person can be spent for Gold or Population.
		return EActionRejection::None;
	}

	FRuleModifiers PantheonRuleModifiers(TConstArrayView<FGreatPersonPassive> Passives)
	{
		FRuleModifiers Modifiers;
		for (const FGreatPersonPassive& Passive : Passives)
		{
			if (Passive.Kind.IsType<FAcquireFromNeighboringSector>())
			{
				Modifiers.AcquireSectorReach = 1;
			}
			else if (Passive.Kind.IsType<FExtraHoldingAreaSlot>())
			{
				++Modifiers.HoldingAreaSlots;
			}
			else if (const FTerrainException* Exception = Passive.Kind.TryGet<FTerrainException>())
			{
				Modifiers.TerrainExceptions.AddUnique(*Exception);
			}
			else if (Passive.Kind.IsType<FGoldenAgeOnNeighboringDice>())
			{
				Modifiers.GoldenAgeReach = 1;
			}
			else if (Passive.Kind.IsType<FSettlementsTwoApart>())
			{
				Modifiers.MinSettlementDistance = 2;
			}
		}
		return Modifiers;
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
		case EGreatPersonChoice::Pantheon:
		case EGreatPersonChoice::UseNow:
			break;
		}
		return Gain;
	}
}
