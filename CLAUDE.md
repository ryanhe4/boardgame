# boardgame

Unreal Engine 5.8 project `DynastyOfEras.uproject` at the repo root (engine: `E:\Epic Games\UE_5.8`).

## Build and test

- Build the editor target: `& "E:\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" DynastyOfErasEditor Win64 Development "-Project=E:\project\boradgame\DynastyOfEras.uproject" -WaitMutex`
- Run the automation tests headless: `& "E:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "E:\project\boradgame\DynastyOfEras.uproject" "-ExecCmds=Automation RunTests DynastyOfEras;Quit" -unattended -nullrhi -nosplash -nosound`
- Editor work (Blueprints, DataAssets, UMG, levels, PIE) goes through the `unreal-mcp` server in `.mcp.json`. It is only reachable while the editor is running. See `docs/adr/0003`.

## Agent skills

### Issue tracker

Issues live in GitHub Issues for `ryanhe4/boardgame` (via the `gh` CLI). See `docs/agents/issue-tracker.md`.

### Triage labels

Default vocabulary: `needs-triage`, `needs-info`, `ready-for-agent`, `ready-for-human`, `wontfix`. See `docs/agents/triage-labels.md`.

### Domain docs

Single-context: one `GLOSSARY.md` and `docs/adr/` at the repo root. See `docs/agents/domain.md`.
