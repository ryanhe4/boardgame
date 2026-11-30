# boardgame

Unreal Engine 5.8 project `DynastyOfEras.uproject` at the repo root (engine: `E:\Epic Games\UE_5.8`).

## Build and test

- Build the editor target: `& "E:\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" DynastyOfErasEditor Win64 Development "-Project=E:\project\boradgame\DynastyOfEras.uproject" -WaitMutex`. Build with the editor open: Live Coding is off for the project (`Config/DefaultEditorPerProjectUserSettings.ini`), so UBT builds next to the running editor and the editor hot-reloads the new DLL (`LogHotReload: ... HotReload took` in `Saved/Logs/DynastyOfEras.log`).
- Run the automation tests headless, with the editor open or closed: `& "E:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "E:\project\boradgame\DynastyOfEras.uproject" "-ExecCmds=Automation RunTests DynastyOfEras;Quit" -unattended -nullrhi -nosplash -nosound "-abslog=E:\project\boradgame\Saved\Logs\Headless.log"`. `-abslog` keeps it off the editor's log file. After a C++ change, test this way: the MCP `AutomationTestToolset` keeps running the test code the editor loaded at startup, even after a hot reload.
- Editor work (Blueprints, DataAssets, UMG, levels, PIE) goes through the `unreal-mcp` server in `.mcp.json`. It is only reachable while the editor is running. See `docs/adr/0003`, and `docs/agents/unreal-mcp.md` for which tool to call for each task.

### When `unreal-mcp` does not connect

Start the editor yourself, but only when editor work actually needs it. Do not start it at session start or for C++/headless-test work.

1. Build the editor target first (command above). Stale binaries make the editor open a "rebuild modules?" dialog that you cannot answer.
2. On a successful build, launch the editor in the background: `Start-Process "E:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "E:\project\boradgame\DynastyOfEras.uproject"`.
3. Wait (with Monitor, up to 5 minutes) until `http://127.0.0.1:8000/mcp` answers.
4. Reconnect by calling an `mcp__unreal-mcp__*` tool by name. If that still fails, call the server over HTTP with curl. If the port never answers, stop and tell the user.

Leave the editor running when you are done.

### When to restart the editor

A hot reload covers changes inside function bodies. Restart the editor only when a change adds or changes reflected declarations (`UCLASS`, `USTRUCT`, `UENUM`, `UPROPERTY`, `UFUNCTION`) and the next step is editor work that uses them (Blueprints, DataAssets, PIE), since hot-reloading reflected types can corrupt Blueprints. Ask the user first, save assets through MCP, then close, build and relaunch as above.

## Agent skills

### Issue tracker

Issues live in GitHub Issues for `ryanhe4/boardgame` (via the `gh` CLI). See `docs/agents/issue-tracker.md`.

### Triage labels

Default vocabulary: `needs-triage`, `needs-info`, `ready-for-agent`, `ready-for-human`, `wontfix`. See `docs/agents/triage-labels.md`.

### Domain docs

Single-context: one `GLOSSARY.md` and `docs/adr/` at the repo root. See `docs/agents/domain.md`.
