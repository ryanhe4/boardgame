# Ticket #168: the standard Technology sets, 3 to 4 per Era (ADR-0009), and their list in the standard game rules.
#
# Re-runnable, and a superset of t167_technologies.py (the same three first Technologies with the same values): creates
# the Technology DataAssets under /Game/Data/Technologies if missing, sets every value below, and sets
# DA_GameRules_Standard.Technologies to exactly these, in this order. Run headless against a built project:
#   UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script=<this file> -EnablePlugins=PythonScriptPlugin
#     -unattended -nullrhi -nosplash -nosound -abslog=<log>
# Success: "T168 done" and "Python script executed successfully" in the log.
import unreal

TECH_PATH = "/Game/Data/Technologies"
RULES_PATH = "/Game/Data/Rules/DA_GameRules_Standard"

E = unreal.DoEEra
K = unreal.DoETechnologyEffectKind
S = unreal.DoETerritoryStat
CAT = unreal.DoETileCategory
TER = unreal.DoETerrain


def production(condition, value, **amounts):
    return dict(kind=K.TILE_PRODUCTION, condition=condition, value=value, production=amounts)


def tile_value(condition, value, stat, amount):
    return dict(kind=K.TILE_VALUE, condition=condition, value=value, stat=stat, amount=amount)


def amount_only(kind, amount):
    return dict(kind=kind, amount=amount)


# name: (display name, description, Era, prerequisite, effect). A prerequisite is listed before what needs it.
TECHNOLOGIES = [
    # Ancient
    ("DA_Technology_Agriculture", u"농업", u"시대가 끝날 때 개발 타일마다 식량 +1",
     E.ANCIENT, None, production("category", CAT.DEVELOPMENT, food=1)),
    ("DA_Technology_Mining", u"채광", u"시대가 끝날 때 언덕 위 타일마다 자재 +1",
     E.ANCIENT, None, production("terrain", TER.HILLS, materials=1)),
    ("DA_Technology_BronzeWorking", u"청동기", u"벌목할 때마다 자재 +1",
     E.ANCIENT, None, amount_only(K.CHOP_MATERIALS, 1)),
    ("DA_Technology_Sailing", u"항해술", u"배가 고른 창고 구역의 다음 구역 상품도 가져온다",
     E.ANCIENT, None, amount_only(K.SHIP_STOREHOUSE_SECTORS, 1)),
    # Classical
    ("DA_Technology_Currency", u"화폐", u"시대가 끝날 때 건물 타일마다 금 +1",
     E.CLASSICAL, "DA_Technology_Mining", production("category", CAT.BUILDING, gold=1)),
    ("DA_Technology_Irrigation", u"관개", u"시대가 끝날 때 강 위 타일마다 식량 +1",
     E.CLASSICAL, "DA_Technology_Agriculture", production("terrain", TER.RIVER, food=1)),
    ("DA_Technology_IronWorking", u"철기", u"언덕 위 타일마다 군사력 +1",
     E.CLASSICAL, "DA_Technology_BronzeWorking", tile_value("terrain", TER.HILLS, S.MILITARY, 1)),
    ("DA_Technology_Philosophy", u"철학", u"정착지 타일마다 문화 +1",
     E.CLASSICAL, None, tile_value("category", CAT.SETTLEMENT, S.CULTURE, 1)),
    # Medieval
    ("DA_Technology_Engineering", u"공학", u"시대가 끝날 때 건물 타일마다 자재 +1",
     E.MEDIEVAL, "DA_Technology_Mining", production("category", CAT.BUILDING, materials=1)),
    ("DA_Technology_Feudalism", u"봉건제", u"정착지 타일마다 군사력 +1",
     E.MEDIEVAL, "DA_Technology_IronWorking", tile_value("category", CAT.SETTLEMENT, S.MILITARY, 1)),
    ("DA_Technology_Theology", u"신학", u"건물 타일마다 문화 +1",
     E.MEDIEVAL, "DA_Technology_Philosophy", tile_value("category", CAT.BUILDING, S.CULTURE, 1)),
    # Renaissance
    ("DA_Technology_Astronomy", u"천문학", u"언덕 위 타일마다 과학 +1",
     E.RENAISSANCE, None, tile_value("terrain", TER.HILLS, S.SCIENCE, 1)),
    ("DA_Technology_Navigation", u"항법", u"배가 고른 창고 구역의 다음 구역 상품도 가져온다(항해술과 합쳐진다)",
     E.RENAISSANCE, "DA_Technology_Sailing", amount_only(K.SHIP_STOREHOUSE_SECTORS, 1)),
    ("DA_Technology_Banking", u"은행업", u"시대가 끝날 때 정착지 타일마다 금 +1",
     E.RENAISSANCE, "DA_Technology_Currency", production("category", CAT.SETTLEMENT, gold=1)),
    ("DA_Technology_Gunpowder", u"화약", u"건물 타일마다 군사력 +1",
     E.RENAISSANCE, "DA_Technology_Feudalism", tile_value("category", CAT.BUILDING, S.MILITARY, 1)),
    # Industrial
    ("DA_Technology_Industrialization", u"산업화", u"시대가 끝날 때 개발 타일마다 자재 +1",
     E.INDUSTRIAL, "DA_Technology_Engineering", production("category", CAT.DEVELOPMENT, materials=1)),
    ("DA_Technology_Railroad", u"철도", u"벌목할 때마다 자재 +2",
     E.INDUSTRIAL, "DA_Technology_BronzeWorking", amount_only(K.CHOP_MATERIALS, 2)),
    ("DA_Technology_ScientificMethod", u"과학적 방법", u"정착지 타일마다 과학 +1",
     E.INDUSTRIAL, "DA_Technology_Astronomy", tile_value("category", CAT.SETTLEMENT, S.SCIENCE, 1)),
]


def make_or_load(name):
    path = "%s/%s" % (TECH_PATH, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    cls = unreal.load_class(None, "/Script/DynastyOfEras.DoETechnologyDefinition")
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, TECH_PATH, cls, factory)


def build_effect(old, spec):
    effect = old
    effect.set_editor_property("kind", spec["kind"])
    # Reset every field, so a re-run leaves no value of an earlier kind behind.
    effect.set_editor_property("condition", unreal.DoETechnologyCondition.TERRAIN)
    effect.set_editor_property("condition_terrain", TER.PLAINS)
    effect.set_editor_property("condition_category", CAT.DEVELOPMENT)
    effect.set_editor_property("stat", S.SCIENCE)
    effect.set_editor_property("amount", spec.get("amount", 0))
    amounts = effect.get_editor_property("production")
    for resource in ("gold", "food", "materials", "luxuries"):
        amounts.set_editor_property(resource, spec.get("production", {}).get(resource, 0))
    effect.set_editor_property("production", amounts)
    if "condition" in spec:
        if spec["condition"] == "category":
            effect.set_editor_property("condition", unreal.DoETechnologyCondition.TILE_CATEGORY)
            effect.set_editor_property("condition_category", spec["value"])
        else:
            effect.set_editor_property("condition", unreal.DoETechnologyCondition.TERRAIN)
            effect.set_editor_property("condition_terrain", spec["value"])
    if "stat" in spec:
        effect.set_editor_property("stat", spec["stat"])
    return effect


assets = {}
for name, display, description, era, prerequisite, spec in TECHNOLOGIES:
    tech = make_or_load(name)
    tech.set_editor_property("display_name", display)
    tech.set_editor_property("description", description)
    tech.set_editor_property("era", era)
    tech.set_editor_property("prerequisite", assets[prerequisite] if prerequisite else None)
    tech.set_editor_property("effect", build_effect(tech.get_editor_property("effect"), spec))
    if not unreal.EditorAssetLibrary.save_loaded_asset(tech, False):
        raise RuntimeError("could not save " + name)
    assets[name] = tech
    unreal.log("T168 technology %s" % name)

rules = unreal.load_asset(RULES_PATH)
rules.set_editor_property("technologies", [assets[t[0]] for t in TECHNOLOGIES])
if not unreal.EditorAssetLibrary.save_loaded_asset(rules, False):
    raise RuntimeError("could not save " + RULES_PATH)
unreal.log("T168 done: %d Technologies" % len(rules.get_editor_property("technologies")))
