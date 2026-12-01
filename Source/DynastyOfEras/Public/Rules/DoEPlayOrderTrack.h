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

		/**
		 * Moves Player one place ahead, onto the top of that place; on the last place already, to its top. False,
		 * changing nothing, for a Player not on the track.
		 */
		bool Advance(int32 Player);

		/** Every Player once: furthest place first, and on one place the Player on top first. */
		TArray<int32> GetOrder() const;

	private:
		/** One place of the track. A struct so a Great Person's "kept on top" (#86) has a home next to the stack. */
		struct FPlace
		{
			/** Top first. */
			TArray<int32> Players;
		};

		/** The place Player is on; INDEX_NONE if they are not on the track. */
		int32 FindPlace(int32 Player) const;

		TArray<FPlace> Places;
	};
}
