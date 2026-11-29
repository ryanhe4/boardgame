# GAS for player state and actions; pure C++ for board rules

We use the Gameplay Ability System (GAS) for the core game flow, because learning and showcasing GAS is itself a goal of this project, and because GameplayEffects and GameplayTags fit our data-driven tile effects (ADR-0002). We split the work so that each piece of game state has exactly one source of truth:

- **Pure C++ (`Rules/`, no UObjects)** owns judgement and calculation: hex geometry, the **Territory** placement state, **Build** adjacency (±1 with 6 and 1 adjacent, **Capital** exception), **Settlement** distance, **City Ring** and **City Completion** checks, **Action Die** wrap-around, and score calculation. These stay fast unit-testable functions. Non-numeric state (**Territory**, **Holding Area** on the PlayerState; **Market** and current **Era** on the GameState) lives here and is replicated as USTRUCTs.
- **GAS** owns numeric player state and action execution. Each PlayerState has one AbilitySystemComponent (Owner and Avatar are both the PlayerState; the **Leader** pawn is not the Avatar). The AttributeSet holds Gold, Food, Materials, Luxuries, **Population**, **Victory Points** and the two **Action Die** values. Acquire, Build, Trade and Grow are `ServerOnly` GameplayAbilities that call the pure C++ rules. (#7 added a fifth, ClaimGoldenAge, which spends no **Action Die** and takes the **Golden Age** reward.) Costs are Ability Costs, tile effects are GameplayEffects, presentation goes through GameplayCues.

Action requests: the client calls one PlayerController Server RPC with an event tag (`Event.Action.*`) and a custom `FDoEActionTargetData`. The server builds the `FGameplayEventData` itself (it never trusts client-sent identity fields) and calls `HandleGameplayEvent` on that Player's ASC. Each action Ability triggers on its event tag. An AI player enters at the server step. We need this RPC because GAS does not forward client-side gameplay events to `ServerOnly` abilities: client `HandleGameplayEvent` fails the authority check, and remote activation sends no event data (`AbilitySystemComponent_Abilities.cpp`, UE 5.8).

Turn, **Round** and **Era** flow is a GameMode state machine, not an Ability. It opens and closes action Abilities by granting `State.Turn.Active` (their `ActivationRequiredTags`). Used dice are marked with `State.ActionDie.<n>.Used`. The GameMode's decisions come from the pure `FGameFlow` (`Rules/DoEGameFlow.h`, #6), which keeps no Action Die state of its own: it rolls values from its seeded stream for the GameMode to set on the `ActionDie1/2` attributes, and takes each Player's Used tags as input when a turn ends (every turn spends exactly one Action Die) or times out.

## Considered Options

- **GAS as the whole rule engine**: rejected. Board rules would need a world to test, and the finished pure Territory code (#4) would be redone.
- **Pure C++ core as the only source of truth, GAS as a mirror**: rejected. It duplicates state and uses GAS in name only.
- **Client `TryActivateAbility` with replicated TargetData and prediction**: rejected. A turn-based game gains nothing from prediction, and it would give the AI a separate entry path.

## Consequences

- Supersedes ADR-0002's "action validation, turn flow, scoring, replication live in C++ base classes" for numeric state and action execution. ADR-0002's DataAsset and Blueprint extension rules still hold.
- Tile DataAssets reference `OnBuildEffects` (GameplayEffect classes), an optional `GrantedAbility`, and tile tags. Board-dependent bonuses such as **Adjacency Bonus** are computed by the pure Territory rules (see #8 below).
- End-of-game scoring is computed in pure C++ and applied as one GameplayEffect, so the winner is decided from the `VictoryPoints` attribute; only a tie looks further, at **City Completions** and then Gold (#8).
- (#8) Build scoring, Adjacency Bonus included, is likewise computed in pure C++ (`Rules/DoEScoring.h`) and added through the stock-change GameplayEffect, rather than by an Execution Calculation: the scorer needs the Territory before the Leader moves, which the Build Ability already holds. Scoring numbers come from a `ScoringDefinition` DataAsset.
- The GAS layer is tested by Automation Tests that create a world without networking, spawn PlayerStates and fire action events. Replication is checked only in multi-client PIE and the playtest.
