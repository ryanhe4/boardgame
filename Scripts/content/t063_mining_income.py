# Ticket #63: the Quarry, Mine and Coal Mine get the Mining Trait, and the Mine's Passive pays 1 Population for each
# Mining tile at the end of every Era.
#
# Re-runnable: adds Tile.Trait.Mining to the three tiles' Traits, sets DA_Tile_Mine's Passive to exactly the Era-end
# income below, and leaves every other property as it is. Run headless against a built project (see Scripts/content and
# the CLAUDE.md build command):
#   UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script=<this file> -EnablePlugins=PythonScriptPlugin
#     -unattended -nullrhi -nosplash -nosound -abslog=<log>
# Success: "T063 done" and "Python script executed successfully" in the log.
import unreal

MINING = "Tile.Trait.Mining"


def mining_tag():
    tag = unreal.GameplayTag()
    if not tag.import_text('(TagName="%s")' % MINING):
        raise RuntimeError("no tag " + MINING)
    return tag


for name in ("Quarry", "Mine", "CoalMine"):
    path = "/Game/Data/Tiles/DA_Tile_" + name
    tile = unreal.load_asset(path)
    if tile is None:
        raise RuntimeError("missing " + path)

    names = [str(t.get_editor_property("tag_name")) for t in tile.get_editor_property("trait_tags").get_editor_property("gameplay_tags")]
    if MINING not in names:
        names.append(MINING)
    traits = unreal.GameplayTagContainer()
    if not traits.import_text("(GameplayTags=(%s))" % ",".join('(TagName="%s")' % n for n in names)):
        raise RuntimeError("could not build the Traits of " + path)
    tile.set_editor_property("trait_tags", traits)

    if name == "Mine":
        passive = unreal.DoEPassive()
        passive.set_editor_property("kind", unreal.DoEPassiveKind.ERA_END_INCOME)
        passive.set_editor_property("condition", unreal.DoEPassiveCondition.TRAIT)
        passive.set_editor_property("condition_trait", mining_tag())
        passive.set_editor_property("bonus_population", 1)
        tile.set_editor_property("passive", passive)

    if not unreal.EditorAssetLibrary.save_loaded_asset(tile, False):
        raise RuntimeError("could not save " + path)
    unreal.log("T063 %s traits=%s passive=%s" % (
        name, tile.get_editor_property("trait_tags").export_text(), tile.get_editor_property("passive").export_text()))
unreal.log("T063 done")
