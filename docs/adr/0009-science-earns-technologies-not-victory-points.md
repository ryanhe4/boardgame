# Science earns Technologies, not Victory Points

**Science** no longer scores at the end of each **Era**; only **Culture** does. Instead, each time the Science on a **Player**'s **Territory** reaches the next of a fixed list of thresholds (the same for everyone, never reset), they learn one **Technology** of their choice among those of the current or an earlier Era whose single prerequisite they have learned. A Technology is not a tile: it never enters the **Market** or the **Holding Area**, every Player can learn every one, and it only grants a bonus or a rule exception that reads the board (a **Terrain**, a tile category or a **Trait**). We chose this to fold a Civilization-style tech tree into the existing Science value without adding an action or a resource, and without making a tile drafted by dice unbuildable.

## Considered Options

- **Technologies as tiles drafted from the Market**, like the yellow tiles of the board game it borrows from: rejected. They would crowd the Market Sectors and the three Holding Area slots.
- **A Research action that spends an Action Die**: rejected. It adds an action where Science already exists as a value.
- **Science as a resource spent on Technologies**: rejected. Science would stop being a lasting value like Culture and **Military**, and spending would make the Era-end comparison meaningless anyway.
- **Technologies as Build prerequisites** (no Barracks without Iron Working): rejected. A tile Acquired without its prerequisite would block a Holding Area slot, and gating Acquire would make the Market differ per Player.

## Consequences

- The Era-end Science scoring in `DoEScoring` is removed; Culture's stays as it is.
- Learning a Technology is a waiting point inside the turn after the Build that crosses a threshold, with a timer like a **Great Person** choice; a timeout picks one at random. A Build crossing two thresholds learns two.
- Technology effects are a third closed list of kinds, data on a Technology DataAsset and evaluated by the pure rules, as ADR-0005 and ADR-0006 do for tile and Great Person Passives.
