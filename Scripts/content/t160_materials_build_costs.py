# Ticket #160: Build costs in Materials. Only Wonders and tiles with Military cost anything to Build, and they pay in
# Materials alone; every other tile costs nothing.
#
# Re-runnable: walks every tile DataAsset under /Game/Data/Tiles and /Game/Data/GreatPeople and sets its Cost. A Wonder
# takes its Materials from WONDER_MATERIALS below, a tile with Military keeps its Materials (Barracks 2, Walls 3 from
# Scripts/content/t159_military_tiles.py), everything else gets a zero cost. Run headless against a built project:
#   UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script=<this file> -EnablePlugins=PythonScriptPlugin
#     -unattended -nullrhi -nosplash -nosound -abslog=<log>
# Success: "T160 done" and "Python script executed successfully" in the log.
import unreal

TILE_FOLDERS = ["/Game/Data/Tiles", "/Game/Data/GreatPeople"]

# The Wonders' Materials, rising with the Era (docs/content/m1-draft-balance.md).
WONDER_MATERIALS = {
    "DA_Tile_MegalithTemple": 3,
    "DA_Tile_GreatLighthouse": 4,
    "DA_Tile_GrandCathedral": 5,
    "DA_Tile_RoyalAcademy": 6,
    "DA_Tile_ExpositionHall": 7,
}

tile_class = unreal.DoETileDefinition
for folder in TILE_FOLDERS:
    for path in unreal.EditorAssetLibrary.list_assets(folder, recursive=True, include_folder=False):
        tile = unreal.load_asset(path)
        if not isinstance(tile, tile_class):
            continue
        name = tile.get_name()
        cost = tile.get_editor_property("cost")
        if tile.get_editor_property("category") == unreal.DoETileCategory.WONDER:
            if name not in WONDER_MATERIALS:
                raise RuntimeError("no Materials cost decided for Wonder " + name)
            materials = WONDER_MATERIALS[name]
        elif tile.get_editor_property("military") > 0:
            materials = cost.get_editor_property("materials")
            if materials <= 0:
                raise RuntimeError("tile with Military has no Materials cost: " + name)
        else:
            materials = 0
        before = (cost.get_editor_property("gold"), cost.get_editor_property("food"), cost.get_editor_property("materials"),
                  cost.get_editor_property("luxuries"))
        if before == (0, 0, materials, 0):
            unreal.log("T160 tile %s materials=%d (unchanged)" % (name, materials))
            continue
        cost.set_editor_property("gold", 0)
        cost.set_editor_property("food", 0)
        cost.set_editor_property("materials", materials)
        cost.set_editor_property("luxuries", 0)
        tile.set_editor_property("cost", cost)
        if not unreal.EditorAssetLibrary.save_loaded_asset(tile, False):
            raise RuntimeError("could not save " + name)
        unreal.log("T160 tile %s materials=%d" % (name, materials))

unreal.log("T160 done")
