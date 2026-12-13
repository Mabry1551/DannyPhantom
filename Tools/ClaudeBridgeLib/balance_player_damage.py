"""Lowers how much each hit takes from Danny (numbers typed into the player Blueprint's damage events).
Big hit 40% -> 25%, medium 25% -> 15%, small 10% -> 6% as Phantom and 20% -> 10% as Fenton.
Backs the Blueprint up first (once). Safe to run again; edit NEW below to retune."""
import unreal
eal = unreal.EditorAssetLibrary
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
BP = "/Game/ThirdPerson/Blueprints/BP_MainCharacter"; BK = "/Game/_Backups/Balance/BP_MainCharacter_before_balance"
if not eal.does_asset_exist(BK): print("backup made:", bool(eal.duplicate_asset(BP, BK)), eal.save_asset(BK, only_if_is_dirty=False))
bp = eal.load_asset(BP); G = unreal.DPBlueprintGraphTools
#        node                           pin                 was          new
NEW = [("K2Node_PromotableOperator_23", "B",               "0.250000", "0.150000"),     # Damage Medium
       ("K2Node_PromotableOperator_19", "B",               "0.400000", "0.250000"),     # Damage Major
       ("K2Node_VariableSet_75",        "DamageAmplifier", "0.100000", "0.060000"),     # Damage Minor as Phantom
       ("K2Node_VariableSet_62",        "DamageAmplifier", "0.200000", "0.100000")]     # Damage Minor as Fenton
print("before:", G.describe_nodes(bp, "EventGraph", [n for n, _, _, _ in NEW])[:4])
for node, pin, was, new in NEW:
    old = G.set_pin_default(bp, "EventGraph", node, pin, new)
    print(node, pin, ":", old, "->", new, "" if old in (was, new) else "  (was not the value expected: check this one)")
    if not old: raise RuntimeError("could not set " + node)
print("compile:", G.compile_with_report(bp)[:200])
print("saved:", eal.save_asset(BP, only_if_is_dirty=False))
