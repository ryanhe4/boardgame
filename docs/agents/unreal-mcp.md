# Unreal MCP guide

How to do editor work through the built-in Unreal MCP server (ADR-0003). Verified on UE 5.8.2 (#19–#23). The plugin is experimental, so tool names and arguments may change when the engine is upgraded. Re-run the probe scenario below after an upgrade.

If the server does not connect, follow "When `unreal-mcp` does not connect" in `CLAUDE.md`.

## Calling conventions

- The client sees only `list_toolsets`, `describe_toolset` and `call_tool`. Pass the full toolset name to `call_tool`, for example `editor_toolset.toolsets.object.ObjectTools`.
- Objects and classes are passed as `{"refPath": "..."}`. Assets use `/Game/Dir/Asset.Asset`. C++ classes use `/Script/<Module>.<ClassWithoutPrefix>`, for example `/Script/DynastyOfEras.DoETileDefinition`.
- `describe_toolset` for `BlueprintTools` is about 70k characters. Read it from the saved file with a script instead of reading it whole.
- Some schemas mark optional-looking arguments as required. If a call fails with "is required by the function input schema", pass the empty value (`[]`, `""`).
- The editor UI is Korean, so node type IDs and pin type names come back localized, for example `컴포넌트|스태틱메시|SetStaticMesh`. Look them up with `find_node_types` instead of guessing.

## Properties (any object)

`ObjectTools`, in this order:

1. `list_properties(instance)` to get the exact names. Required for UMG widgets and slots, whose names cannot be guessed.
2. `set_properties(instance, values)`: `values` is a **JSON string**, not an object. Passing an object silently returns `false`.
3. `get_properties(instance, [names])` to read the values back. The result is also a JSON string.

Value formats:

| Kind | Write | Read back |
|---|---|---|
| int, float, bool | `7` | `7` |
| enum | bare name, `"Second"` | `"Second"` |
| array | `[3, 1, 4]` | `[3, 1, 4]` |
| struct | `{"Label": "수도", "Count": 5}` | `{"label": "수도", "count": 5}`: member names come back in lowerCamelCase |
| object or soft reference | path string, `"/Engine/BasicShapes/Cube.Cube"` | `{"refPath": "..."}` while the target is loaded, a plain path string otherwise |

Korean text round-trips without corruption.

## Blueprint

Make a Blueprint child of a C++ base class (ADR-0002):

1. `BlueprintTools.create(folder_path, asset_name, asset_type={refPath: "/Script/<Module>.<CppClass>"})`. `asset_type` is the parent class.
2. `BlueprintTools.get_parent(blueprint)` to confirm the parent.
3. Components: `ActorTools.add_component(owner=<blueprint>, component_type={refPath: "/Script/Engine.StaticMeshComponent"}, name)`. It returns the component template (`...BP_X_C:Name_GEN_VARIABLE`). Set its properties with `ObjectTools` on that path.
4. Class defaults: call `ObjectTools.set_properties` on the **Blueprint asset** path. ObjectTools redirects to the CDO.
5. `BlueprintTools.compile_blueprint(blueprint)`. It returns `null` on success. On failure the tool call errors with `Compile Errors: [...]`. Pass `warnings_as_errors: true` to fail on warnings too.
6. Read back from the CDO: `BlueprintTools.get_default_object(blueprint)` returns `.../BP_X.Default__BP_X_C`. Pass that to `ObjectTools.get_properties` and to `ActorTools.get_components`.

Graph edits: `get_graph(blueprint, "EventGraph")`, `find_node_types(graph, filter, context_pins=[])`, `create_node`, `get_node_infos` (gives pin IDs), `connect_pins`. A node with no exec connection is skipped by the compiler, so it raises no errors. Rule logic stays in C++ (ADR-0002).

## DataAsset

1. `DataAssetTools.create(folder_path, asset_name, asset_type={refPath: "/Script/<Module>.<DataAssetClass>"})`.
2. `ObjectTools.set_properties` / `get_properties` as above.
3. Save with `AssetTools.save_assets([package paths])`, for example `"/Game/Dir/DA_X"` without the `.DA_X` suffix. An empty list saves every dirty asset. `AssetTools.is_dirty(path)` confirms the save.

Saved values survive an editor restart.

## Strings

`StringTableTools`:

1. `create(folder_path, asset_name)`.
2. `set_entry(string_table, key, value)`. It adds or replaces an entry.
3. `get_entry(string_table, key)`, `list_keys(string_table)`.
4. `get_table_id(string_table)` gives the ID that `FText` references (the asset path).

`import_file` creates a table from a CSV with `Key` and `SourceString` columns. Save with `AssetTools.save_assets`.

## Tests

`AutomationTestToolset.AutomationTestToolset`:

1. `DiscoverTests({})` once per editor session.
2. `ListTests(nameFilter="DynastyOfEras", tagFilter="")`.
3. `RunTestsByFilter(filterExpression="StartsWith:DynastyOfEras")`, or `RunTests(testNames=[...])`. Both block until done and return every test's state, errors and warnings. The full suite returns about 50k characters.
4. `GetTestStatus({})` for pass and fail counts, `GetTestResults({})` for details of the last run.

Use this instead of the headless `UnrealEditor-Cmd` command while the editor is open.

## Logs

`EditorToolset.LogsToolset`:

- `GetLogEntries(category, pattern, maxEntries)`. `category` **defaults to `"LogsToolset"`**, so pass `""` for all categories or a name such as `"LogDynastyOfEras"`. `pattern` is a regex (`""` for all). `maxEntries` counts from the end of the log.
- `GetLogCategories(filter)`, `SetVerbosity(category, verbosity)`.

## Assets and cleanup

`AssetTools`: `find_assets`, `exists`, `load_asset`, `move`, `duplicate`, `delete(path)`. `delete` also removes a whole folder such as `/Game/McpProbe`.

## Probe scenario

The editor module has probe classes for re-checking the toolsets: `ADoEMcpProbeActor` and `UDoEMcpProbeAsset` (`/Script/DynastyOfErasEditor.*`). The asset has one int, enum, array, struct and soft reference property. They never ship. Make assets from them under `/Game/McpProbe`, run the steps above, and delete the folder afterwards.

## Project toolset

None yet. Every step in #19's scenarios worked with the built-in toolsets (#23). Add a project toolset (`UFUNCTION(meta=(AICallable))` in `DynastyOfErasEditor`) only for a step the built-in tools, including `ProgrammaticToolset`, cannot do. Record that step in ADR-0003.
