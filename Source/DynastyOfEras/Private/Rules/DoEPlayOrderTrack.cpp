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

	int32 FPlayOrderTrack::GetKeptOnTop(int32 Place) const
	{
		return Places.IsValidIndex(Place) ? Places[Place].KeptOnTop : INDEX_NONE;
	}

	bool FPlayOrderTrack::Advance(int32 Player)
	{
		const int32 From = FindPlace(Player);
		if (From == INDEX_NONE)
		{
			return false;
		}
		FPlace& Leaving = Places[From];
		Leaving.Players.Remove(Player);
		if (Leaving.KeptOnTop == Player)
		{
			Leaving.KeptOnTop = INDEX_NONE;
		}
		FPlace& Arriving = Places[FMath::Min(From + 1, NumPlaces() - 1)];
		Arriving.Players.Insert(Player, Arriving.KeptOnTop == INDEX_NONE ? 0 : 1);
		return true;
	}

	bool FPlayOrderTrack::AdvanceAndKeepOnTop(int32 Player)
	{
		if (!Advance(Player))
		{
			return false;
		}
		FPlace& Arrived = Places[FindPlace(Player)];
		// A place keeps at most one Player on top, the first to arrive with a Great Person (ADR-0007): a later one stands
		// just below them, like any Player who advances there, and is not kept on top.
		if (Arrived.KeptOnTop == INDEX_NONE)
		{
			Arrived.KeptOnTop = Player;
		}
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
