# boardgame

Unreal Engine 5.8 project `DynastyOfEras.uproject` at the repo root (engine: `E:\Epic Games\UE_5.8`).

## Build and test

- Build the editor target: `& "E:\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" DynastyOfErasEditor Win64 Development "-Project=E:\project\boradgame\DynastyOfEras.uproject" -WaitMutex`
- Run the automation tests headless: `& "E:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "E:\project\boradgame\DynastyOfEras.uproject" "-ExecCmds=Automation RunTests DynastyOfEras;Quit" -unattended -nullrhi -nosplash -nosound`. Use this only while the editor is closed. While it is open, run tests through the MCP `AutomationTestToolset` instead, because both write the same `Saved/Logs/DynastyOfEras.log`.
- Editor work (Blueprints, DataAssets, UMG, levels, PIE) goes through the `unreal-mcp` server in `.mcp.json`. It is only reachable while the editor is running. See `docs/adr/0003`, and `docs/agents/unreal-mcp.md` for which tool to call for each task.

### When `unreal-mcp` does not connect

Start the editor yourself, but only when editor work actually needs it. Do not start it at session start or for C++/headless-test work.

1. Build the editor target first (command above). Stale binaries make the editor open a "rebuild modules?" dialog that you cannot answer.
2. On a successful build, launch the editor in the background: `Start-Process "E:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "E:\project\boradgame\DynastyOfEras.uproject"`.
3. Wait (with Monitor, up to 5 minutes) until `http://127.0.0.1:8000/mcp` answers.
4. Reconnect by calling an `mcp__unreal-mcp__*` tool by name. If that still fails, call the server over HTTP with curl. If the port never answers, stop and tell the user.

Leave the editor running when you are done. If a C++ rebuild is needed while the editor is open, ask the user before closing it.

## Agent skills

### Issue tracker

Issues live in GitHub Issues for `ryanhe4/boardgame` (via the `gh` CLI). See `docs/agents/issue-tracker.md`.

### Triage labels

Default vocabulary: `needs-triage`, `needs-info`, `ready-for-agent`, `ready-for-human`, `wontfix`. See `docs/agents/triage-labels.md`.

### Domain docs

Single-context: one `GLOSSARY.md` and `docs/adr/` at the repo root. See `docs/agents/domain.md`.
