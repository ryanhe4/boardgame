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

1. `list_properties(instance)` to get the exact names.
2. `get_properties(instance, [names])` to read the current values and their format. The result is a JSON string.
3. `set_properties(instance, values)`: `values` is a **JSON string**, not an object. Passing an object silently returns `false`.
4. `get_properties` again to confirm the write.

For UMG widgets and slots, steps 1–3 are mandatory in that order (`UMGToolSet` says so): their property names differ per class and cannot be guessed.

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
4. Class defaults: call `ObjectTools.set_properties` on the **Blueprint asset** path. ObjectTools redirects to the CDO. After the C++ parent gains a property, compile the Blueprint (step 5) before PIE: until then a value set on the new property reads back from the CDO but PIE spawns the actor without it (#96).
5. `BlueprintTools.compile_blueprint(blueprint)`. It returns `null` on success. On failure the tool call errors with `Compile Errors: [...]`. Pass `warnings_as_errors: true` to fail on warnings too.
6. Read back from the CDO: `BlueprintTools.get_default_object(blueprint)` returns `.../BP_X.Default__BP_X_C`. Pass that to `ObjectTools.get_properties` and to `ActorTools.get_components`.

Graph edits: `get_graph(blueprint, "EventGraph")`, `find_node_types(graph, filter, context_pins=[])`, `create_node`, `get_node_infos` (gives pin IDs), `connect_pins`. Wire a node's exec pin before compiling: the compiler skips nodes with no exec connection and reports nothing for them. To check that errors are reported, connect `ReceiveBeginPlay` (from `add_event`) to a `SetStaticMesh` node and leave its Target unconnected. `compile_blueprint` then fails with the compiler message. Rule logic stays in C++ (ADR-0002).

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

These run the test code the editor loaded at startup. A hot reload does not replace it, even after `DiscoverTests` (checked for #11 with a deliberately broken assertion). After a C++ change, run the headless command in `CLAUDE.md` instead.

`AutomationTestToolset.AutomationTestToolset`:

1. `DiscoverTests({})` once per editor session.
2. `ListTests(nameFilter="DynastyOfEras", tagFilter="")`.
3. `RunTestsByFilter(filterExpression="StartsWith:DynastyOfEras")`, or `RunTests(testNames=[...])`. Both block until done and return every test's state, errors and warnings. The full suite returns about 50k characters.
4. `GetTestStatus({})` for pass and fail counts, `GetTestResults({})` for details of the last run.

## Logs

`EditorToolset.LogsToolset`:

- `GetLogEntries(category, pattern, maxEntries)`. `category` **defaults to `"LogsToolset"`**, so pass `""` for all categories or a name such as `"LogDynastyOfEras"`. `pattern` is a regex (`""` for all). `maxEntries` counts from the end of the log.
- `GetLogCategories(filter)`, `SetVerbosity(category, verbosity)`.

## Levels

`SceneTools` has no "new level" tool. Make a level by copying an engine template (done for #78):

1. `AssetTools.duplicate(path="/Engine/Maps/Templates/Template_Default", new_path="/Game/Maps/L_X")`. `Template_Default` is the Basic template (light, sky, fog, floor) and does not use World Partition.
2. `AssetTools.save_assets(asset_paths=["/Game/Maps/L_X"])` writes `Content/Maps/L_X.umap`.
3. `SceneTools.load_level` refuses while the open level has unsaved changes, including the untitled level the editor opens when the startup map is missing. Point `EditorStartupMap` at the new level and restart the editor instead.

The project's `L_Board` holds only lighting and floor. The board itself is spawned at runtime per viewer (#11), so do not place board Blueprints in it.

A machine's own `Saved/Config/WindowsEditor/EditorPerProjectUserSettings.ini` overrides the committed PIE settings (for example `PlayNumberOfClients=4` left over from #11). Read `/Script/UnrealEd.Default__LevelEditorPlaySettings` before `StartPIE`.

## Meshes

`StaticMeshTools.import_file(folder_path, asset_name, source_file)` imports an OBJ as a StaticMesh. It keeps the file's axes as they are, so write the OBJ in Unreal axes (Z up). Check the result with `get_bounds(mesh)`. `SM_HexTile` was made this way from the generated `SourceArt/Board/SM_HexTile.obj` (#78).

## Assets and cleanup

`AssetTools`: `find_assets`, `exists`, `load_asset`, `move`, `duplicate`, `delete(path)`. `delete` also removes a whole folder such as `/Game/McpProbe`.

## Probe scenario

The editor module has probe classes for re-checking the toolsets: `ADoEMcpProbeActor` and `UDoEMcpProbeAsset` (`/Script/DynastyOfErasEditor.*`). The asset has one int, enum, array, struct and soft reference property. They never ship. Work under `/Game/McpProbe`. The check passes when all of these hold:

1. **Blueprint:** `get_parent` returns `/Script/DynastyOfErasEditor.DoEMcpProbeActor`. After compiling, the CDO reads back the `ProbeValue` and `ProbeKind` you set, and `get_components` lists the component you added.
2. **DataAsset:** after `save_assets` and an editor restart, every row of the value table above reads back as listed.
3. **Strings:** a Korean `set_entry` reads back unchanged from `get_entry`.
4. **Tests:** `RunTestsByFilter("StartsWith:DynastyOfEras")` reports `"failed": 0`.
5. **Logs:** `GetLogEntries(category="LogDynastyOfEras")` returns entries.
6. **Cleanup:** `AssetTools.delete("/Game/McpProbe")` returns `true`, and `Content/McpProbe` is gone from disk.

## Multiplayer PIE

Verified for #11 with a 4-player listen server:

1. Set the play settings **in memory** with `ObjectTools.set_properties` on `/Script/UnrealEd.Default__LevelEditorPlaySettings` (`PlayNumberOfClients`, `PlayNetMode: "PIE_ListenServer"`, `NewWindowWidth`, `NewWindowHeight`). `ConfigSettingsToolset.SetSectionProperties` writes the default ini files instead.
2. To try another GameMode, set `GlobalDefaultGameMode` the same way on `/Script/EngineSettings.Default__GameMapsSettings`. A GameMode Blueprint child with content and `AutoStartPlayerCount` starts the game on its own.
3. `EditorAppToolset.StartPIE(options={bSimulate: false, playMode: "PlayMode_InEditorFloating", warmupSeconds: 8})`, and `StopPIE({})` at the end. Restore the settings from step 1 afterwards.
4. PIE objects are readable with `ObjectTools` under `/Temp/UEDPIE_<N>_<Level>.<Level>:PersistentLevel.<Actor>.<Component>`. N is 0 for the server and 1 to 3 for the clients.
5. To look at the result, use `EditorAppToolset.CaptureEditorImage({})` or `SlateInspectorToolset.Screenshot(ref)`. The result is too large for the conversation, so decode the base64 `data` field from the saved file into a PNG.
6. To click UMG buttons, use `SlateInspectorToolset`: `Observe("")`, `Snapshot("")` to get button refs per PIE window, `Click(ref)`, then `Unobserve`.
7. `CaptureViewport` needs `annotations` (pass zeros and any class). It captures the editor level, not PIE, so it suits quick render checks with actors placed by `SceneTools.add_to_scene_from_class` and removed with `remove_from_scene`.

## Not yet verified

`UMGToolSet` and `ProgrammaticToolset` were not part of #19's scenarios. Check them with `describe_toolset` before first use, and add a section here once a call order works.

## Project toolset

Whether a project toolset exists, and why, is recorded in ADR-0003.
