#include "Rules/DoEGameFlow.h"

#include "Rules/DoEActionDie.h"

namespace DoE::Rules
{
	TOptional<FGameFlow> FGameFlow::Start(int32 NumPlayers, const TArray<FEraSpec>& Eras, int32 Seed)
	{
		if (NumPlayers < MinPlayers || NumPlayers > MaxPlayers || Eras.Num() != NumEras)
		{
			return {};
		}
		for (int32 Index = 0; Index < NumEras; ++Index)
		{
			if (Eras[Index].Era != static_cast<EEra>(Index))
			{
				return {};
			}
		}

		FGameFlow Flow(Eras, Seed);
		for (int32 Seat = 0; Seat < NumPlayers; ++Seat)
		{
			Flow.PlayOrder.Add(Seat);
		}
		for (int32 Last = NumPlayers - 1; Last > 0; --Last)
		{
			Flow.PlayOrder.Swap(Last, Flow.Random.RandRange(0, Last));
		}
		Flow.Dice.SetNum(NumPlayers);
		Flow.RollDice();
		return Flow;
	}

	int32 FGameFlow::GetActiveSeat() const
	{
		if (bGameOver)
		{
			return INDEX_NONE;
		}
		return PlayOrder[TurnIndex % NumPlayers()];
	}

	TOptional<int32> FGameFlow::GetDieValue(int32 Seat, int32 DieIndex) const
	{
		if (const FActionDice* Found = FindDice(Seat, DieIndex))
		{
			return Found->Values[DieIndex - 1];
		}
		return {};
	}

	bool FGameFlow::IsDieUsed(int32 Seat, int32 DieIndex) const
	{
		const FActionDice* Found = FindDice(Seat, DieIndex);
		return Found != nullptr && Found->bUsed[DieIndex - 1];
	}

	void FGameFlow::RollDice()
	{
		// Every Player rolls at once; seat order only fixes how the stream is consumed.
		for (FActionDice& SeatDice : Dice)
		{
			for (int32 Die = 0; Die < 2; ++Die)
			{
				SeatDice.Values[Die] = Random.RandRange(ActionDieMin, ActionDieMax);
				SeatDice.bUsed[Die] = false;
			}
		}
	}

	const FGameFlow::FActionDice* FGameFlow::FindDice(int32 Seat, int32 DieIndex) const
	{
		if (!Dice.IsValidIndex(Seat) || DieIndex < 1 || DieIndex > 2)
		{
			return nullptr;
		}
		return &Dice[Seat];
	}
}
