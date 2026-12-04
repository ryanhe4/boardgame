# Ticket #167: the first standard Technologies (ADR-0009) and their list in the standard game rules.
#
# Superseded by t168_technologies.py, which makes the same three and the rest of the standard set. Running this one
# after it cuts DA_GameRules_Standard.Technologies back to three: run t168_technologies.py instead.
#
# Re-runnable: creates the Technology DataAssets under /Game/Data/Technologies if missing, sets every value below, and
# sets DA_GameRules_Standard.Technologies to exactly these, in this order. The final Technology sets per Era are #168's;
# these are a starting set with the one effect kind #167 has (extra Production per matching tile). Run headless against
# a built project:
#   UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script=<this file> -EnablePlugins=PythonScriptPlugin
#     -unattended -nullrhi -nosplash -nosound -abslog=<log>
# Success: "T167 done" and "Python script executed successfully" in the log.
import unreal

TECH_PATH = "/Game/Data/Technologies"
RULES_PATH = "/Game/Data/Rules/DA_GameRules_Standard"

# name: (display name, description, Era, prerequisite, condition, condition value, production)
TECHNOLOGIES = [
    ("DA_Technology_Agriculture", u"농업", u"시대가 끝날 때 개발 타일마다 식량 +1",
     unreal.DoEEra.ANCIENT, None, "category", unreal.DoETileCategory.DEVELOPMENT, dict(food=1)),
    ("DA_Technology_Mining", u"채광", u"시대가 끝날 때 언덕 위 타일마다 자재 +1",
     unreal.DoEEra.ANCIENT, None, "terrain", unreal.DoETerrain.HILLS, dict(materials=1)),
    ("DA_Technology_Currency", u"화폐", u"시대가 끝날 때 건물 타일마다 금 +1",
     unreal.DoEEra.CLASSICAL, "DA_Technology_Mining", "category", unreal.DoETileCategory.BUILDING, dict(gold=1)),
]


def make_or_load(name):
    path = "%s/%s" % (TECH_PATH, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    cls = unreal.load_class(None, "/Script/DynastyOfEras.DoETechnologyDefinition")
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, TECH_PATH, cls, factory)


assets = {}
for name, display, description, era, prerequisite, condition, value, production in TECHNOLOGIES:
    tech = make_or_load(name)
    tech.set_editor_property("display_name", display)
    tech.set_editor_property("description", description)
    tech.set_editor_property("era", era)
    tech.set_editor_property("prerequisite", assets[prerequisite] if prerequisite else None)
    effect = tech.get_editor_property("effect")
    effect.set_editor_property("kind", unreal.DoETechnologyEffectKind.TILE_PRODUCTION)
    if condition == "category":
        effect.set_editor_property("condition", unreal.DoETechnologyCondition.TILE_CATEGORY)
        effect.set_editor_property("condition_category", value)
    else:
        effect.set_editor_property("condition", unreal.DoETechnologyCondition.TERRAIN)
        effect.set_editor_property("condition_terrain", value)
    amounts = effect.get_editor_property("production")
    for resource in ("gold", "food", "materials", "luxuries"):
        amounts.set_editor_property(resource, production.get(resource, 0))
    effect.set_editor_property("production", amounts)
    tech.set_editor_property("effect", effect)
    if not unreal.EditorAssetLibrary.save_loaded_asset(tech, False):
        raise RuntimeError("could not save " + name)
    assets[name] = tech
    unreal.log("T167 technology %s" % name)

rules = unreal.load_asset(RULES_PATH)
rules.set_editor_property("technologies", [assets[t[0]] for t in TECHNOLOGIES])
if not unreal.EditorAssetLibrary.save_loaded_asset(rules, False):
    raise RuntimeError("could not save " + RULES_PATH)
unreal.log("T167 done: %d Technologies" % len(rules.get_editor_property("technologies")))
