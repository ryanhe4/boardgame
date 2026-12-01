# Third-party assets

Some art comes from outside this project and its license does not let us publish it. It lives under `Content/Assets/`, which `.gitignore` keeps out of the repository. A fresh clone opens and passes its tests without it, but the Leader then stands with no mesh.

## Warrior character (#96)

The Leader's look, `Content/Data/Leaders/DA_Leader_Warrior`, uses the hero character of the maintainer's Warrior project (UE 5.8). Copy these three folders from that project's `Content/Assets/` into this project's `Content/Assets/`, keeping the same paths, so the assets' references to each other still resolve:

| Folder | What it holds |
|---|---|
| `HeroCharacter/` | `SK_CharM_Warrior`, the `SK_Hero` skeleton, its animations and materials |
| `Weapons/Axe/` | `SM_DefaultAxe` and its material |
| `MaterialFunctions/` | material functions the character materials use |

Copy them while the editor is closed:

```powershell
$from = "<Warrior project>\Content\Assets"
$to = "E:\project\boradgame\Content\Assets"
foreach ($folder in "HeroCharacter", "Weapons\Axe", "MaterialFunctions") { New-Item -ItemType Directory -Force "$to\$folder" | Out-Null; Copy-Item "$from\$folder\*" "$to\$folder" -Recurse -Force }
```

Ask the maintainer for the Warrior project if you do not have it.

The Paladin RPG Set from Fab was considered and dropped: it supports UE 5.7 only.
