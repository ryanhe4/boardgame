# Ticket #164: Coast holds only Ships and the Harbor, Mountain holds no tile, and the Harbor replaces the Shipyard.
#
# Re-runnable. It touches only:
#   - AllowedTerrain of every tile and Great Person under /Game/Data: Mountain is removed everywhere, Coast is removed
#     from every tile that is neither a Ship nor the Harbor. A tile left with no Terrain gets the fallback below.
#   - DA_Tile_Harbor (created if missing, values below; Materials cost 0 as it is neither a Wonder nor a Military tile).
#   - The Era Market entries of the Shipyard, which become Harbor entries (Market count 3, Black Market count kept).
#   - DA_Tile_Shipyard, deleted once nothing refers to it.
# Every other property (costs, Military, Observatory values, ...) is left as it is, so it composes with the other
# Scripts/content scripts. Run headless against a built project:
#   UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script=<this file> -EnablePlugins=PythonScriptPlugin
#     -unattended -nullrhi -nosplash -nosound -abslog=<log>
# Success: "T164 done" and "Python script executed successfully" in the log.
import os

import unreal

TILE_PATH = "/Game/Data/Tiles"
ERA_PATH = "/Game/Data/Eras"
HARBOR = "DA_Tile_Harbor"
SHIPYARD = "DA_Tile_Shipyard"
HARBOR_MARKET_COUNT = 3

T = unreal.DoETerrain
# Tiles that only had Coast (or Mountain) get these (docs/content/m1-draft-balance.md).
FALLBACK_TERRAIN = {
    "DA_Tile_GreatLighthouse": [T.PLAINS, T.RIVER],
}

reg = unreal.AssetRegistryHelpers.get_asset_registry()


def tile_assets():
    out = []
    for data in reg.get_assets_by_path("/Game/Data", recursive=True):
        asset = data.get_asset()
        if asset is not None and asset.get_class().get_name() == "DoETileDefinition":
            out.append(asset)
    return out


def save(asset):
    if not unreal.EditorAssetLibrary.save_loaded_asset(asset, False):
        raise RuntimeError("could not save " + asset.get_name())


# 1. The Harbor.
harbor_path = "%s/%s" % (TILE_PATH, HARBOR)
if unreal.EditorAssetLibrary.does_asset_exist(harbor_path):
    harbor = unreal.load_asset(harbor_path)
else:
    cls = unreal.load_class(None, "/Script/DynastyOfEras.DoETileDefinition")
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    harbor = unreal.AssetToolsHelpers.get_asset_tools().create_asset(HARBOR, TILE_PATH, cls, factory)
harbor.set_editor_property("display_name", u"항구")  # "항구"
harbor.set_editor_property("category", unreal.DoETileCategory.DEVELOPMENT)
harbor.set_editor_property("allowed_terrain", [T.COAST])
harbor.set_editor_property("base_victory_points", 3)
cost = harbor.get_editor_property("cost")
for field in ("gold", "food", "materials", "luxuries"):
    cost.set_editor_property(field, 0)
harbor.set_editor_property("cost", cost)
production = harbor.get_editor_property("production")
production.set_editor_property("gold", 2)
production.set_editor_property("food", 0)
production.set_editor_property("materials", 0)
production.set_editor_property("luxuries", 0)
harbor.set_editor_property("production", production)
save(harbor)

# 2. Era Markets: the Shipyard's entries become the Harbor's. When the Shipyard asset is already gone (an Era asset
# taken from another branch after this script ran), its entries load with no tile; an Era that still refers to the
# Shipyard's package gets those empty entries turned into Harbor entries too.
shipyard_package = "%s/%s" % (TILE_PATH, SHIPYARD)
dependency_options = unreal.AssetRegistryDependencyOptions(include_soft_package_references=True,
                                                            include_hard_package_references=True)
for data in reg.get_assets_by_path(ERA_PATH, recursive=False):
    era = data.get_asset()
    if era is None or era.get_class().get_name() != "DoEEraDefinition":
        continue
    dependencies = reg.get_dependencies(data.package_name, dependency_options) or []
    refers_to_shipyard = any(str(d) == shipyard_package for d in dependencies)
    changed = False
    for prop, harbor_count in (("market_tiles", HARBOR_MARKET_COUNT), ("black_market_tiles", None)):
        entries = list(era.get_editor_property(prop))
        new_entries = []
        for entry in entries:
            tile = entry.get_editor_property("tile")
            if tile is None and not refers_to_shipyard:
                raise RuntimeError("%s has a %s entry with no tile" % (era.get_name(), prop))
            if tile is None or tile.get_name() == SHIPYARD:
                count = harbor_count if harbor_count is not None else entry.get_editor_property("count")
                new_entries.append(unreal.DoEEraMarketEntry(tile=harbor, count=count))
                changed = True
            else:
                new_entries.append(entry)
        era.set_editor_property(prop, new_entries)
    if changed:
        save(era)
        unreal.log("T164 era %s: Shipyard -> Harbor" % era.get_name())

# 3. Delete the Shipyard.
shipyard_path = "%s/%s" % (TILE_PATH, SHIPYARD)
if unreal.EditorAssetLibrary.does_asset_exist(shipyard_path):
    if not unreal.EditorAssetLibrary.delete_asset(shipyard_path):
        raise RuntimeError("could not delete " + shipyard_path)
    unreal.log("T164 deleted " + shipyard_path)
# The commandlet may leave the file on disk; remove it so git sees the deletion.
shipyard_file = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()),
                             "Data", "Tiles", SHIPYARD + ".uasset")
if os.path.exists(shipyard_file):
    os.remove(shipyard_file)
    unreal.log("T164 removed file " + shipyard_file)

# 4. Allowed Terrain only.
for tile in tile_assets():
    name = tile.get_name()
    terrain = list(tile.get_editor_property("allowed_terrain"))
    keeps_coast = name == HARBOR or tile.get_editor_property("category") == unreal.DoETileCategory.SHIP
    wanted = [t for t in terrain if t != T.MOUNTAIN and (keeps_coast or t != T.COAST)]
    if not wanted:
        if name not in FALLBACK_TERRAIN:
            raise RuntimeError("%s would have no Terrain left; add it to FALLBACK_TERRAIN" % name)
        wanted = FALLBACK_TERRAIN[name]
    if wanted != terrain:
        tile.set_editor_property("allowed_terrain", wanted)
        save(tile)
        unreal.log("T164 %s terrain %s -> %s" % (name, [str(t) for t in terrain], [str(t) for t in wanted]))
    passive = tile.get_editor_property("great_person_passive")
    if passive.get_editor_property("kind") == unreal.DoEGreatPersonPassiveKind.TERRAIN_EXCEPTION:
        opened = passive.get_editor_property("terrain_exception_terrain")
        if opened in (T.COAST, T.MOUNTAIN):
            raise RuntimeError("%s opens %s by a Terrain exception; decide by hand" % (name, opened))

unreal.log("T164 done")
