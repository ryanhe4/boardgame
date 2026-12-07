#pragma once

#include "CoreMinimal.h"
#include "DoEPendingActionKind.generated.h"

namespace DoE::Rules { enum class EPendingActionKind : uint8; }

/** The kind of an action a Build Effect left waiting in the active Player's turn. Mirrors DoE::Rules::EPendingActionKind. */
UENUM(BlueprintType)
enum class EDoEPendingActionKind : uint8
{
	/** An action of any kind, with any die value the Player picks. */
	FreeAction,
	/** A Build from the Holding Area that skips only the Tile Value condition, with a Tile Value the Player picks. */
	LimitedBuild,
	/** A Sell of every Ware of one kind the Player picks, whatever its number, without an Action Die (ADR-0010). */
	LimitedSell,
	/** A limited Acquire: without an Action Die, from any Market Sector, of a tile its targets allow (ADR-0010). */
	LimitedAcquire,
};

namespace DoE::Data
{
	/** The rules core's kind for Kind. */
	DYNASTYOFERAS_API DoE::Rules::EPendingActionKind ToRules(EDoEPendingActionKind Kind);

	/** The mirrored kind for the rules core's Kind. */
	DYNASTYOFERAS_API EDoEPendingActionKind FromRules(DoE::Rules::EPendingActionKind Kind);
}
