# Passives are data evaluated by the pure rule core, not GameplayEffects

A tile's **Passive** (a lasting rule change or end-of-game scoring condition) is a struct on its tile DataAsset, a kind plus its condition and amount, like an **Adjacency Bonus**. The pure C++ rules in `Rules/` evaluate it, because every Passive kind we allow touches judgement those rules own (ADR-0004): an **Action Die** adjustment changes action validation, extra end-of-Era income changes **Production**, and end-of-game **Victory Points** go through `DoEScoring`. The kinds are a closed list: Action Die adjustment for one kind of action or tile, a bonus when taking one action, extra income at the end of each **Era** per matching tile, and end-of-game Victory Points per matching tile or traded resource type. Rule exceptions (such as Acquiring from any **Market Sector**) are left out.

## Considered Options

- **Passives as GameplayEffect or GameplayAbility classes**, as ADR-0002 and ADR-0004 suggest for tile effects: rejected. The pure rules would have to query GAS state to validate an action or score, which breaks ADR-0004's split and the world-free rule tests.

## Consequences

- This narrows ADR-0002's "a new tile should not require edits to the C++ rule core": a new tile using an existing Passive kind is data only, but a new Passive kind needs a C++ change.
- One-time **Build Effects** that give resources still go through GameplayEffects (`OnBuildEffects`). A **Free Action** a Build Effect grants is turn state kept by `FGameFlow`, not a GameplayEffect.
- A Wonder's end-of-game Victory Points become an end-of-game scoring Passive.
- (ADR-0006) A **Great Person**'s effect is the exception: it is always a rule exception, never one of the tile kinds above, so Great Persons and tiles stay distinct. Its kinds are a second closed list, data on the Great Person's DataAsset and evaluated by the same pure rules. Passives kept in the **Pantheon**: Acquiring from a **Market Sector** one away from the Action Die value, one more **Holding Area** slot, placing a category on a **Terrain** that normally forbids it, a **Golden Age** when the two Action Dice differ by one, and **Settlements** two hexes apart instead of three. One-time effects: advancing on the **Play Order Track** and staying on top of that place (ADR-0007). A Great Person's Passive applies alongside tile Passives of the same kind; only tiles of one type apply theirs once.
