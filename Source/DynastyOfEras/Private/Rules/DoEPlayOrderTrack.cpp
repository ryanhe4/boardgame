#include "Rules/DoEPlayOrderTrack.h"

namespace DoE::Rules
{
	TOptional<FPlayOrderTrack> FPlayOrderTrack::Start(int32 NumPlaces, const TArray<int32>& StartStack)
	{
		if (NumPlaces < 1 || StartStack.IsEmpty())
		{
			return {};
		}
		for (int32 Index = 0; Index < StartStack.Num(); ++Index)
		{
			if (StartStack.Find(StartStack[Index]) != Index)
			{
				return {};
			}
		}
		FPlayOrderTrack Track;
		Track.Places.SetNum(NumPlaces);
		Track.Places[0].Players = StartStack;
		return Track;
	}

	TConstArrayView<int32> FPlayOrderTrack::GetPlayersAt(int32 Place) const
	{
		return Places.IsValidIndex(Place) ? TConstArrayView<int32>(Places[Place].Players) : TConstArrayView<int32>();
	}

	bool FPlayOrderTrack::Advance(int32 Player)
	{
		const int32 From = FindPlace(Player);
		if (From == INDEX_NONE)
		{
			return false;
		}
		Places[From].Players.Remove(Player);
		Places[FMath::Min(From + 1, NumPlaces() - 1)].Players.Insert(Player, 0);
		return true;
	}

	TArray<int32> FPlayOrderTrack::GetOrder() const
	{
		TArray<int32> Order;
		for (int32 Place = NumPlaces() - 1; Place >= 0; --Place)
		{
			Order.Append(Places[Place].Players);
		}
		return Order;
	}

	int32 FPlayOrderTrack::FindPlace(int32 Player) const
	{
		return Places.IndexOfByPredicate([Player](const FPlace& Place) { return Place.Players.Contains(Player); });
	}
}
