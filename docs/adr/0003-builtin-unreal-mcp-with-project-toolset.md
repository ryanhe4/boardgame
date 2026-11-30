# Built-in Unreal MCP for editor work

Agents do editor-side work through the Unreal MCP plugin that ships with UE 5.8 (`ModelContextProtocol`, experimental). That work covers creating Blueprint subclasses of our C++ base classes, authoring DataAssets, building UMG widgets, placing actors in levels, running PIE and running Automation Tests. The built-in `EditorToolset` already covers all of this:

- `BlueprintTools`: create, set_parent, variables (including replication), functions, events, node create/connect, compile, graph DSL read/write.
- `DataAssetTools`, `ObjectTools`: create DataAssets and get/set properties.
- `StringTableTools`, `UMGToolSet`, `SceneTools`, `AutomationTestToolset`, `LogsToolset`.

We only add a project toolset (`UFUNCTION(meta=(AICallable))` in the editor module) for operations those toolsets cannot do. The C++ rule core and base classes are still written as source files, not through MCP.

## Considered Options

- **Community unreal-mcp plugin**: rejected because it needs an extra Python server and is not tied to the engine version (no guarantee for 5.8). The built-in toolsets already cover Blueprint graph editing.

## Consequences

- The plugin and its toolsets are enabled in the `.uproject`, editor-only. `AllToolsets` is enabled as well, so the server lists every engine toolset, including the `editor_toolset.toolsets.*` ones (DataAssetTools, ObjectTools, AssetTools, BlueprintTools, ...). Server auto-start on port 8000 is committed in `Config/DefaultEditorPerProjectUserSettings.ini`, and `.mcp.json` at the repo root points Claude Code at `http://127.0.0.1:8000/mcp`. The server binds to localhost and is only reachable while the editor is running.
- Tool search is on by default, so clients see only `list_toolsets`, `describe_toolset` and `call_tool`, and discover the rest on demand. Toolset names are full paths such as `editor_toolset.toolsets.data_asset.DataAssetTools`.
- The plugin is experimental, so its API may change between engine versions.
- Blueprints still only extend and configure C++ base classes (ADR-0002). Being able to edit graphs is not a reason to move rule logic into Blueprints.
- Checked end to end on UE 5.8.2 (#19–#23): Blueprint child of a C++ base, components, class defaults, compile errors, DataAssets with int/enum/array/struct/soft reference saved across a restart, Korean String Tables, Automation Tests and logs all work with the built-in toolsets. No step needed a project toolset, so none exists yet. Usage is in `docs/agents/unreal-mcp.md`.
