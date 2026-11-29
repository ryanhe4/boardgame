# Built-in Unreal MCP plus a project toolset for editor work

Agents do editor-side work through the Unreal MCP plugin that ships with UE 5.8 (`ModelContextProtocol`, experimental). That work covers creating Blueprint subclasses of our C++ base classes, authoring DataAssets, building UMG widgets, placing actors in levels, running PIE and running Automation Tests. The built-in toolsets cover UMG, editor operations, logs and tests, but not general Blueprint graph editing. For Blueprint and DataAsset authoring we write our own editor-only toolset of `UFUNCTION(meta=(AICallable))` functions. The C++ rule core and base classes are still written as source files, not through MCP.

## Considered Options

- **Community unreal-mcp plugin**: can wire Blueprint nodes. We rejected it because it needs an extra Python server, is not tied to the engine version (no guarantee for 5.8), and node-level graph editing is rarely needed when logic lives in C++ (ADR-0002).

## Consequences

- The plugin is enabled in the `.uproject`. Server auto-start on port 8000 is committed in `Config/DefaultEditorPerProjectUserSettings.ini`, and `.mcp.json` at the repo root points Claude Code at `http://127.0.0.1:8000/mcp`. The server binds to localhost and is only reachable while the editor is running.
- The plugin is experimental, so its API may change between engine versions. Our toolset is the only place that should depend on it.
- If Blueprint graph logic ever becomes necessary, extend our toolset before adopting the community plugin.
