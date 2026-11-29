# C++ base classes, Blueprint extensions, DataAsset-driven content

> Partly superseded by ADR-0004: numeric player state, action execution and tile effects now go through GAS. The DataAsset and Blueprint extension rules below still hold.

Shared game functionality (game state, action validation, turn flow, scoring, replication) lives in C++ base classes. Additional features and extensions are built as Blueprint subclasses of those classes. Game content, such as tile types, **Era** contents, **Terrain**, the **Territory** map and leader appearance, is defined in `UPrimaryDataAsset` assets rather than hard-coded. This keeps rules authoritative and testable in C++, lets content and balance change without recompiling, and keeps rules separate from presentation so an AI player can be added later.

## Consequences

- New tiles or effects should be possible as data plus, when needed, a Blueprint effect subclass. A new tile should not require edits to the C++ rule core.
- DataAssets are loaded through the Asset Manager (primary asset types), so they must be registered in the project settings.
