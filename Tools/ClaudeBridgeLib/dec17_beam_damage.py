"""Dec 17: the Ecto Beam only dealt damage on its very first tick. In BP_MainCharacter's BeamLoop the damage sat behind
"hit sound is NOT yet playing"; this adds the missing wire so it is also dealt while the sound is playing (as the Ice
Beam already does). One wire added, nothing removed. A backup copy is made first."""
import unreal
eal = unreal.EditorAssetLibrary; G = unreal.DPBlueprintGraphTools
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
P = "/Game/ThirdPerson/Blueprints/BP_MainCharacter"; B = "/Game/_Backups/Beam/BP_MainCharacter"
if not eal.does_asset_exist(B): print("backup:", bool(eal.duplicate_asset(P, B)), eal.save_asset(B, only_if_is_dirty=False))
bp = eal.load_asset(P)
print(G.describe_nodes(bp, "EventGraph", ["K2Node_MacroInstance_6", "K2Node_IfThenElse_71"]))
ok = G.connect_pins(bp, "EventGraph", "K2Node_MacroInstance_6", "Is Valid", "K2Node_IfThenElse_71", "execute")
print("wired:", ok)
if ok: print("compile:", G.compile_with_report(bp)[:200], "| saved:", eal.save_asset(P, only_if_is_dirty=False))
