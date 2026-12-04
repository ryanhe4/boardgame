# Ticket #159: Barracks and Walls, the Military tiles, and their places in the Era Markets.
#
# Re-runnable: creates the two tile DataAssets if missing, sets every value below, and sets (or adds) their Market
# entries in the Era assets. Run headless against a built project (see docs: Scripts/content and the CLAUDE.md
# build command):
#   UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script=<this file> -EnablePlugins=PythonScriptPlugin
#     -unattended -nullrhi -nosplash -nosound -abslog=<log>
# Success: "T159 done" and "Python script executed successfully" in the log.
import unreal

TILE_PATH = "/Game/Data/Tiles"
ERA_PATH = "/Game/Data/Eras"

# Costs are in Materials only, as #154 has Wonders and Military tiles pay for a Build (#160).
TILES = {
    "DA_Tile_Barracks": dict(display_name=u"병영", base_victory_points=1, materials=2, military=2),
    "DA_Tile_Walls": dict(display_name=u"성벽", base_victory_points=1, materials=3, military=3),
}

# Market copies per Era: Barracks in every Era, Walls from the Classical Era on.
MARKETS = {
    "DA_Era_Ancient": {"DA_Tile_Barracks": 3},
    "DA_Era_Classical": {"DA_Tile_Barracks": 3, "DA_Tile_Walls": 2},
    "DA_Era_Medieval": {"DA_Tile_Barracks": 3, "DA_Tile_Walls": 2},
    "DA_Era_Renaissance": {"DA_Tile_Barracks": 3, "DA_Tile_Walls": 2},
    "DA_Era_Industrial": {"DA_Tile_Barracks": 3, "DA_Tile_Walls": 2},
}


def make_or_load_tile(name):
    path = "%s/%s" % (TILE_PATH, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    cls = unreal.load_class(None, "/Script/DynastyOfEras.DoETileDefinition")
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, TILE_PATH, cls, factory)


tiles = {}
for name, values in TILES.items():
    tile = make_or_load_tile(name)
    tile.set_editor_property("category", unreal.DoETileCategory.BUILDING)
    # Not Coast: #154 keeps Coast for Ships and Harbors, and nothing goes on Mountain.
    tile.set_editor_property("allowed_terrain", [unreal.DoETerrain.PLAINS, unreal.DoETerrain.HILLS, unreal.DoETerrain.RIVER])
    tile.set_editor_property("base_victory_points", values["base_victory_points"])
    cost = tile.get_editor_property("cost")
    cost.set_editor_property("gold", 0)
    cost.set_editor_property("food", 0)
    cost.set_editor_property("materials", values["materials"])
    cost.set_editor_property("luxuries", 0)
    tile.set_editor_property("cost", cost)
    tile.set_editor_property("military", values["military"])
    tile.set_editor_property("display_name", values["display_name"])
    if not unreal.EditorAssetLibrary.save_loaded_asset(tile, False):
        raise RuntimeError("could not save " + name)
    tiles[name] = tile
    unreal.log("T159 tile %s military=%d" % (name, tile.get_editor_property("military")))

for era_name, counts in MARKETS.items():
    era = unreal.load_asset("%s/%s" % (ERA_PATH, era_name))
    entries = list(era.get_editor_property("market_tiles"))
    for tile_name, count in counts.items():
        tile = tiles[tile_name]
        found = False
        for entry in entries:
            if entry.get_editor_property("tile") == tile:
                entry.set_editor_property("count", count)
                found = True
        if not found:
            entry = unreal.DoEEraMarketEntry()
            entry.set_editor_property("tile", tile)
            entry.set_editor_property("count", count)
            entries.append(entry)
    era.set_editor_property("market_tiles", entries)
    if not unreal.EditorAssetLibrary.save_loaded_asset(era, False):
        raise RuntimeError("could not save " + era_name)
    unreal.log("T159 era %s market=%s" % (era_name, [(e.tile.get_name(), e.count) for e in era.get_editor_property("market_tiles")]))

unreal.log("T159 done")
