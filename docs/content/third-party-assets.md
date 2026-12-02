# Third-party assets

Some art comes from outside this project and its license does not let us publish it. It lives under `Content/Assets/`, which `.gitignore` keeps out of the repository. A fresh clone opens and passes its tests without it, but the Leader then stands with no mesh and no weapon (see [Committed assets that reference it](#committed-assets-that-reference-it-12)).

## Warrior character (#96)

The Leader's look, `Content/Data/Leaders/DA_Leader_Warrior`, uses the hero character of the maintainer's Warrior project (UE 5.8). Copy these folders from that project's `Content/Assets/` into this project's `Content/Assets/`, keeping the same paths, so the assets' references to each other still resolve:

| Folder | What it holds |
|---|---|
| `HeroCharacter/` | `SK_CharM_Warrior`, the `SK_Hero` skeleton, its animations and materials |
| `Weapons/Axe/` | `SM_DefaultAxe` and its material |
| `MaterialFunctions/` | material functions the character materials use |
| `Dice/` | `SM_Dice`, the die the Roll Gathering rolls, and its materials |
| `Niagara/Impact/`, `Niagara/AxeHeavyAOE/`, `Niagara/GroundRocks/`, `Niagara/MasterMaterial/`, `Niagara/Projectiles/Impact/`, `Niagara/Rage/`, `Niagara/Refraction/` | `NS_TrollImpact`, the impact the dice strike montage plays, and the systems, meshes, materials and textures it uses |

Copy them while the editor is closed:

```powershell
$from = "<Warrior project>\Content\Assets"
$to = "E:\project\boradgame\Content\Assets"
foreach ($folder in "HeroCharacter", "Weapons\Axe", "MaterialFunctions", "Dice", "Niagara\Impact", "Niagara\AxeHeavyAOE", "Niagara\GroundRocks", "Niagara\MasterMaterial", "Niagara\Projectiles\Impact", "Niagara\Rage", "Niagara\Refraction") { New-Item -ItemType Directory -Force "$to\$folder" | Out-Null; Copy-Item "$from\$folder\*" "$to\$folder" -Recurse -Force }
```

Ask the maintainer for the Warrior project if you do not have it.

### Committed assets that reference it (#12)

These committed assets point into `/Game/Assets/`. Without the folders above they still load, with those references left empty, and the editor logs a missing-package warning for each. The automation tests use none of them, so they pass either way.

| Asset | References under `/Game/Assets/` | Without them |
|---|---|---|
| `Content/Data/Leaders/DA_Leader_Warrior` | `HeroCharacter/SK_CharM_Warrior` (Mesh), `Weapons/Axe/SM_DefaultAxe` (every Era's weapon) | The Leader has no mesh and holds no weapon. It still stands and walks on its hex, invisible. |
| `Content/Characters/Leader/Animation/ABP_Leader` | `HeroCharacter/SK_Hero` (its skeleton) | It has no skeleton, so the editor reports it as broken; with no mesh nothing plays it anyway. |
| `Content/Characters/Leader/Animation/BS_Leader_Warrior` | `HeroCharacter/SK_Hero`, and the `Hero_Idle_Axe`, `Hero_Axe_Walk_Fwd` and `Hero_Axe_JogFwd_Loop` animations | The idle and walk blend space is empty. |
| `Content/Characters/Leader/Animation/AnimLayer_Leader_Warrior` | the `Hero_Idle_AxeRelax` animation (its Relax sequence) | No Relax animation plays. |
| `Content/Characters/Leader/Materials/MI_Leader_Warrior_Tinted` | the `CharM_Warrior` textures (`T_CharM_WarriorB_D`, `T_CharM_WarriorB_Mask`, `T_CharM_Warrior_JewelMask`, `T_CharM_Warrior_N`) | The tint material falls back to its parent's default textures. The Player Color is still set on it. |
| `Content/Characters/Leader/Materials/M_Leader_Tinted` | `MaterialFunctions/MF_ComputeCombatHitDissolveFX` (the dissolve, #108) | No dissolve: the Leader vanishes and appears at once in the Roll Gathering. |
| `Content/Characters/Leader/Materials/M_Leader_Weapon_Dissolve` | `Weapons/Axe/` textures (a copy of `M_Blade_Hatchet02`) and `MF_ComputeCombatHitDissolveFX` | The weapon override falls back to default textures and does not dissolve. |
| `Content/Board/Dice/M_Dice_Dissolve` (and its child `MI_Dice_Pips_Dissolve`) | `MF_ComputeCombatHitDissolveFX` | The dice do not dissolve. |
| `Content/Data/Leaders/AM_Hero_DiceStrike` | `HeroCharacter/Animations/Axe/Hero_Axe_JumpAttack`, `HeroCharacter/SK_Hero`, `Niagara/Impact/NS_TrollImpact` (its impact notify) | The Leader just stands at the Roll Gathering, with no impact effect. |
| `Content/Board/BP_DoERollGatheringDie` | `Dice/SM_Dice` (its `DieMesh`, a soft reference) | The dice draw nothing but still roll. |

`ALI_Leader`, `MasterAnimLayer_Leader`, `BP_DoELeaderView` and `NS_LeaderTeleport` reference nothing under `/Game/Assets/`.

The Paladin RPG Set from Fab was considered and dropped: it supports UE 5.7 only.
