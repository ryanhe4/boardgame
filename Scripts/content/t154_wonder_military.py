# Spec #154 review fixes (story 30, #159): some Wonders give Military too.
#
# Re-runnable: sets the Military of the Wonders below and leaves every other value as it is. Wonders already cost
# Materials (#160, Scripts/content/t160_materials_build_costs.py), so the rule that a tile with Military costs Materials
# stays satisfied. Run headless against a built project (see the CLAUDE.md build command):
#   UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script=<this file> -EnablePlugins=PythonScriptPlugin
#     -unattended -nullrhi -nosplash -nosound -abslog=<log>
# Success: "T154 Wonder Military done" and "Python script executed successfully" in the log.
import unreal

TILE_PATH = "/Game/Data/Tiles"

# Initial balance: a Classical and a Medieval Wonder, so Wonder-minded Players have some defence against Barbarians.
WONDER_MILITARY = {
    "DA_Tile_GreatLighthouse": 2,
    "DA_Tile_GrandCathedral": 3,
}

for name, military in WONDER_MILITARY.items():
    tile = unreal.load_asset("%s/%s" % (TILE_PATH, name))
    if tile is None:
        raise RuntimeError("missing " + name)
    if tile.get_editor_property("category") != unreal.DoETileCategory.WONDER:
        raise RuntimeError("%s is not a Wonder" % name)
    if tile.get_editor_property("cost").get_editor_property("materials") <= 0:
        raise RuntimeError("%s costs no Materials; run t160 first" % name)
    tile.set_editor_property("military", military)
    if not unreal.EditorAssetLibrary.save_loaded_asset(tile, False):
        raise RuntimeError("could not save " + name)
    unreal.log("T154 Wonder %s military=%d" % (name, tile.get_editor_property("military")))

unreal.log("T154 Wonder Military done")
