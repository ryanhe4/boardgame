# Ticket #64: the Shrine's Passive gives 1 more Population each time its Player Grows.
#
# Re-runnable: sets DA_Tile_Shrine's Passive to exactly the action bonus below and leaves every other property as it is.
# Run headless against a built project (see Scripts/content and the CLAUDE.md build command):
#   UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script=<this file> -EnablePlugins=PythonScriptPlugin
#     -unattended -nullrhi -nosplash -nosound -abslog=<log>
# Success: "T064 done" and "Python script executed successfully" in the log.
import unreal

SHRINE = "/Game/Data/Tiles/DA_Tile_Shrine"

tile = unreal.load_asset(SHRINE)
if tile is None:
    raise RuntimeError("missing " + SHRINE)

passive = unreal.DoEPassive()
passive.set_editor_property("kind", unreal.DoEPassiveKind.ACTION_BONUS)
passive.set_editor_property("bonus_action", unreal.DoEBonusAction.GROW)
passive.set_editor_property("bonus_population", 1)
tile.set_editor_property("passive", passive)

if not unreal.EditorAssetLibrary.save_loaded_asset(tile, False):
    raise RuntimeError("could not save " + SHRINE)

saved = tile.get_editor_property("passive")
unreal.log("T064 Shrine passive kind=%s action=%s population=%d" % (
    saved.get_editor_property("kind"), saved.get_editor_property("bonus_action"), saved.get_editor_property("bonus_population")))
unreal.log("T064 done")
