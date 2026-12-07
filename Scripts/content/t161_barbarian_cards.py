# Ticket #161: the Barbarian cards and each Era's candidates.
#
# Re-runnable: creates the Barbarian card DataAssets if missing, sets every value below, and sets every Era asset's
# barbarian_cards to exactly its list. Run headless against a built project (see Scripts/content and the CLAUDE.md
# build command):
#   UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script=<this file> -EnablePlugins=PythonScriptPlugin
#     -unattended -nullrhi -nosplash -nosound -abslog=<log>
# Success: "T161 done" and "Python script executed successfully" in the log.
import unreal

CARD_PATH = "/Game/Data/Barbarians"
ERA_PATH = "/Game/Data/Eras"

# Losses grow with the Eras: Gold and resources early, Victory Points later. Initial balance (#154 leaves final numbers
# to content work).
CARDS = {
    "DA_Barbarian_Raiders": dict(display_name=u"약탈자", gold_loss=2),
    "DA_Barbarian_Herders": dict(display_name=u"유목민 습격", food_loss=2),
    "DA_Barbarian_Pirates": dict(display_name=u"해적", gold_loss=2, luxuries_loss=1),
    "DA_Barbarian_Warband": dict(display_name=u"전투 부대", materials_loss=2, victory_points_loss=1),
    "DA_Barbarian_Horde": dict(display_name=u"대군세", gold_loss=3, victory_points_loss=2),
    "DA_Barbarian_Vikings": dict(display_name=u"바이킹", materials_loss=2, luxuries_loss=1, victory_points_loss=2),
    "DA_Barbarian_Mercenaries": dict(display_name=u"용병 반란", gold_loss=4, victory_points_loss=3),
    "DA_Barbarian_Rebels": dict(display_name=u"반란군", food_loss=2, materials_loss=2, victory_points_loss=3),
    "DA_Barbarian_Insurgents": dict(display_name=u"폭동", gold_loss=5, victory_points_loss=4),
    "DA_Barbarian_Anarchists": dict(display_name=u"무정부주의자", materials_loss=3, luxuries_loss=2, victory_points_loss=4),
}

ERAS = {
    "DA_Era_Ancient": ["DA_Barbarian_Raiders", "DA_Barbarian_Herders"],
    "DA_Era_Classical": ["DA_Barbarian_Pirates", "DA_Barbarian_Warband"],
    "DA_Era_Medieval": ["DA_Barbarian_Horde", "DA_Barbarian_Vikings"],
    "DA_Era_Renaissance": ["DA_Barbarian_Mercenaries", "DA_Barbarian_Rebels"],
    "DA_Era_Industrial": ["DA_Barbarian_Insurgents", "DA_Barbarian_Anarchists"],
}

# Each loss key in CARDS above, and the field of the card's `loss` (FDoEStockAmounts) it sets. Since the #154 review
# fixes a card's losses are one `loss` struct (resources and Victory Points) instead of five loose properties.
LOSSES = {
    "gold_loss": ("resources", "gold"),
    "food_loss": ("resources", "food"),
    "materials_loss": ("resources", "materials"),
    "luxuries_loss": ("resources", "luxuries"),
    "victory_points_loss": (None, "victory_points"),
}


def make_or_load_card(name):
    path = "%s/%s" % (CARD_PATH, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    cls = unreal.load_class(None, "/Script/DynastyOfEras.DoEBarbarianDefinition")
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, CARD_PATH, cls, factory)


cards = {}
for name, values in CARDS.items():
    card = make_or_load_card(name)
    card.set_editor_property("display_name", values["display_name"])
    loss = unreal.DoEStockAmounts()
    resources = unreal.DoEResourceAmounts()
    for key, (part, field) in LOSSES.items():
        (resources if part == "resources" else loss).set_editor_property(field, values.get(key, 0))
    loss.set_editor_property("resources", resources)
    card.set_editor_property("loss", loss)
    unreal.log("T161 card %s: %s" % (name, card.get_editor_property("loss")))
    if not unreal.EditorAssetLibrary.save_loaded_asset(card):
        raise RuntimeError("could not save %s" % name)
    cards[name] = card

for era_name, card_names in ERAS.items():
    era = unreal.load_asset("%s/%s" % (ERA_PATH, era_name))
    era.set_editor_property("barbarian_cards", [cards[name] for name in card_names])
    if not unreal.EditorAssetLibrary.save_loaded_asset(era):
        raise RuntimeError("could not save %s" % era_name)
    unreal.log("T161 %s: %s" % (era_name, ", ".join(card_names)))

unreal.log("T161 done")
