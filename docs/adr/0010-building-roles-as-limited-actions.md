# Buildings grant limited actions; only Settlements grant a Free Action

The board game this one borrows from gives each building a narrow, free action: take a building from the board, take a ship or an animal, place a stored tile, sell goods. Here every such **Building** used to grant the same **Free Action**, an action of any kind with any die value, so Buildings felt alike. A **Build Effect** can now grant an **Acquire**, **Build** or **Sell** limited by what it allows: an Acquire of a named category or **Trait** from any **Market Sector**, a Build from the **Holding Area** that skips only the **Tile Value** condition, or a Sell of one kind of **Ware** whatever its number. A Free Action stays, but only a **Settlement** grants it. With these come two placement rules from the same source: a **City Ring** holds at most one Building of each type, and **Livestock** stands outside every City Ring, scoring with the same animal in its **Pasture**.

## Considered Options

- **A Free Action with a filter** (any action, but only some categories): rejected. A Free Action already lets the Player pick the die value, so a filter on it is still stronger than the limited action, and the effect reads as "a Free Action, except" instead of "this Building takes a Building".
- **Limited actions as Passives**: rejected. They happen once, at the Build, which is what a Build Effect is (ADR-0005).
- **Livestock scoring by City Ring**: rejected. Livestock in City Rings would compete with the one-Building-per-type rule for the same six hexes, and a Settlement Built next to Livestock could never complete its ring. A Pasture outside the rings makes Players choose between growing cities and growing herds.

## Consequences

- A limited action is turn state kept by `FGameFlow`, like a Free Action, and shares its waiting point: decline, timer, lost when impossible, the turn goes on while one is left.
- A limited Acquire is lost in a **Bonus Lap** turn, so no Acquire of any kind happens there.
- The Build check gains the City Ring rule and the Livestock rules on every path: an Action Die, a Free Action, or a limited Build.
- The Pasture score is a new kind of **Adjacency Bonus**, worked out from the board when the tile is Built, not stored.
- A Livestock tile's herd size is its base Victory Points on the tile's DataAsset, one asset per animal and herd size, so no per-tile state travels through the Market or the Holding Area.
- Passives gain targets without a new kind (ADR-0005): a Victory Points reward for an action bonus, Sell as an action, and end-of-game counts of Livestock animals, Wares Sold (kinds and count) and City Completions. Passives counting traded resources now count Wares Sold.
