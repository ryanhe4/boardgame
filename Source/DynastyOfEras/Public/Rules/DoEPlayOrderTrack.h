#pragma once

#include "CoreMinimal.h"

namespace DoE::Rules
{
	/**
	 * The Play Order Track (ADR-0007): a fixed number of places, each holding a stack of Players. Place 0 is the first
	 * place, where every Player starts; the last place is the furthest ahead. The play order of a Round reads it from the
	 * furthest place back, and on each place from the top down.
	 */
	class DYNASTYOFERAS_API FPlayOrderTrack
	{
	public:
		/**
		 * A track of NumPlaces places with every Player stacked on the first place, StartStack listing them top first.
		 * Unset for no place, no Player, or a Player listed twice.
		 */
		static TOptional<FPlayOrderTrack> Start(int32 NumPlaces, const TArray<int32>& StartStack);

		int32 NumPlaces() const { return Places.Num(); }

		/** The Players on Place 0..NumPlaces-1, top first; empty for any other place. */
		TConstArrayView<int32> GetPlayersAt(int32 Place) const;

		/** The Player kept on top of Place 0..NumPlaces-1 (AdvanceAndKeepOnTop); INDEX_NONE if none is, or for any other place. */
		int32 GetKeptOnTop(int32 Place) const;

		/**
		 * Moves Player one place ahead, onto the top of that place; on the last place already, to its top. A Player kept
		 * on top of that place stays on top, and Player stands just below them. Advancing ends any keeping on top of
		 * Player's own. False, changing nothing, for a Player not on the track.
		 */
		bool Advance(int32 Player);

		/**
		 * Advance, then keeps Player on top of their new place until they next advance (a Great Person's one-time effect,
		 * ADR-0007): Players arriving later stand just below them. A Player already kept on top of that place keeps it,
		 * and Player only stands just below them.
		 */
		bool AdvanceAndKeepOnTop(int32 Player);

		/** Every Player once: furthest place first, and on one place the Player on top first. */
		TArray<int32> GetOrder() const;

	private:
		/** One place of the track. */
		struct FPlace
		{
			/** Top first. */
			TArray<int32> Players;
			/** The Player kept on top of this place, always Players[0]; INDEX_NONE if none is. */
			int32 KeptOnTop = INDEX_NONE;
		};

		/** The place Player is on; INDEX_NONE if they are not on the track. */
		int32 FindPlace(int32 Player) const;

		TArray<FPlace> Places;
	};
}
