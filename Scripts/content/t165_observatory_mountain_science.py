# Ticket #165: the Observatory adds 1 Science for each neighboring Mountain, on top of its own Science.
#
# Re-runnable: sets DA_Tile_Observatory's values per neighboring Terrain to exactly the list below and leaves every
# other property (AllowedTerrain included: Mountain/Coast limits are #164's) as it is. Run headless against a built
# project (see Scripts/content and the CLAUDE.md build command):
#   UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script=<this file> -EnablePlugins=PythonScriptPlugin
#     -unattended -nullrhi -nosplash -nosound -abslog=<log>
# Success: "T165 done" and "Python script executed successfully" in the log.
import unreal

OBSERVATORY = "/Game/Data/Tiles/DA_Tile_Observatory"

tile = unreal.load_asset(OBSERVATORY)
if tile is None:
    raise RuntimeError("missing " + OBSERVATORY)

per_mountain = unreal.DoENeighborTerrainValue()
per_mountain.set_editor_property("terrain", unreal.DoETerrain.MOUNTAIN)
per_mountain.set_editor_property("stat", unreal.DoETerritoryStat.SCIENCE)
per_mountain.set_editor_property("amount_each", 1)
tile.set_editor_property("neighbor_terrain_values", [per_mountain])

if not unreal.EditorAssetLibrary.save_loaded_asset(tile, False):
    raise RuntimeError("could not save " + OBSERVATORY)

values = tile.get_editor_property("neighbor_terrain_values")
unreal.log("T165 Observatory science=%d values=%s" % (
    tile.get_editor_property("science"),
    [(v.get_editor_property("terrain"), v.get_editor_property("stat"), v.get_editor_property("amount_each")) for v in values]))
unreal.log("T165 done")
