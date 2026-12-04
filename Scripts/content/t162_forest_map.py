"""#162: puts Forest hexes on the standard Territory map (DA_TerritoryMap_Standard).

Idempotent: sets the listed hexes to Forest and leaves every other hex as it is. Re-run after taking another
branch's copy of the asset on a merge conflict. Run headless (build the editor target first, so EDoETerrain has Forest):

  UnrealEditor-Cmd.exe <worktree>/DynastyOfEras.uproject -run=pythonscript -script=<this file>
      -EnablePlugins=PythonScriptPlugin -unattended -nullrhi -nosplash -nosound -abslog=<log>

Success is the log line "Python script executed successfully" (the exit code is 1 because of an unrelated
GameFeatureData error line every run logs).
"""
import unreal

MAP_PATH = "/Game/Data/DA_TerritoryMap_Standard"

# Away from the Capital (none next to it), spread over the map: (Q, R).
FOREST_HEXES = [(1, -2), (-1, -1), (3, -1), (-3, 0), (-2, 2)]

territory_map = unreal.load_asset(MAP_PATH)
if territory_map is None:
    raise RuntimeError("Cannot load " + MAP_PATH)

wanted = set(FOREST_HEXES)
found = set()
hexes = []
for old in territory_map.get_editor_property("hexes"):
    key = (old.get_editor_property("q"), old.get_editor_property("r"))
    map_hex = unreal.DoEMapHex()
    map_hex.set_editor_property("q", key[0])
    map_hex.set_editor_property("r", key[1])
    map_hex.set_editor_property("terrain", old.get_editor_property("terrain"))
    if key in wanted:
        map_hex.set_editor_property("terrain", unreal.DoETerrain.FOREST)
        found.add(key)
    hexes.append(map_hex)
missing = wanted - found
if missing:
    raise RuntimeError("Hexes not on the map: %s" % sorted(missing))

territory_map.set_editor_property("hexes", hexes)
if not unreal.EditorAssetLibrary.save_loaded_asset(territory_map, only_if_is_dirty=False):
    raise RuntimeError("Saving " + MAP_PATH + " failed")

for map_hex in territory_map.get_editor_property("hexes"):
    unreal.log("FOREST162 (%d, %d) %s" % (map_hex.get_editor_property("q"), map_hex.get_editor_property("r"), map_hex.get_editor_property("terrain")))
