# Great Persons are spent or kept in a Pantheon; Wonders give Upgrades

A **Great Person** is no longer spent by an **Inspire** action to **Upgrade** a placed tile. On earning one at a **City Completion** (drawn at random from the Great Persons nobody has earned yet, one copy of each per game), the Player decides once: spend it for a fixed amount of **Gold** or **Population**, or, by what it has, keep it in their **Pantheon** (at most two, never released) for its **Passive**, or use its one-time effect at once. Upgrades now come from **Wonders**: a Built Wonder marks one or two empty neighboring hexes, picked at random among those some tile's **Terrain** allows, and whatever tile is later Built there is Upgraded. We chose this over the Inspire plan (#38) because no tile had an Upgrade effect yet (#76), so Inspire left only a mark, while keeping Great Persons gives the **Leader** a role in the rules and reuses the Passive machinery of ADR-0005.

## Considered Options

- **Keep Inspire as planned**: a one-use Great Person spends an **Action Die** to Upgrade a chosen tile. Rejected: Upgrade effects were unresolved, and it leaves the Leader without a rule role.
- **Pantheon only, no spending**: rejected. Lasting Passives from early City Completions would snowball; spending keeps a short-term choice.
- **Let the Player pick the hexes a Wonder upgrades, or upgrade placed neighbors**: rejected. A random mark on empty hexes, visible to all, makes Players plan around it instead of adding a pick.

## Consequences

- The Inspire Ability, its event tag, target data field, rejection reasons and the Great Person's upgradable categories (#41) are removed. The placed tile's Upgrade state stays; a Build onto a marked hex sets it, for any category, Settlement and Wonder included (#76 decides what each gets).
- The marks are new Territory state, replicated with it, and stay after a tile is Built on them.
- Great Person choices are a waiting point inside the turn with a timer, like a Free Action; a timeout spends for Gold.
