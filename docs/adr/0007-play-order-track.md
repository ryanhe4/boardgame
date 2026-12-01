# Play order is a track that effects advance

Play order is no longer fixed for the game with the Round's start Player moving one place each **Era**. It is set at the start of every **Round** by the **Play Order Track**: a fixed number of places, Players on a place further ahead go first, and of Players on one place the one on top goes first. Players start stacked on the first place in a random order. Some **Buildings** advance their Player one place as a **Build Effect**, onto the top of that place, and a **Great Person**'s one-time effect advances its Player and keeps them on top of that place until they leave it. Changes take effect from the next Round, so both **Laps** of a Round and its **Bonus Lap** share one order. We wanted play order to be something Players compete for, which needs the advances to add up.

## Considered Options

- **Fixed order with a one-time "go first next Round"**: rejected. Cheaper, but advances do not add up, so turn order is never worth planning for.
- **Advancing passes the one Player ahead (no places)**: rejected. Repeated advances would build no lead.
- **Changes from the next Lap**: rejected. The order would change inside a Round, in the middle of Free Action chains.

## Consequences

- `FGameFlow` keeps the track as rule state and derives each Round's order from it, instead of one fixed `PlayOrder` and an Era rotation; it replicates with the game progress.
- An advance is turn state like a **Free Action**, not a GameplayEffect (ADR-0005). The track length is rules data.
- A place keeps at most one Player on top. A Player who uses a Great Person to advance onto a place where another Player is already kept on top stands just below that Player and is not kept on top, so the first to arrive keeps the place.
