"""Dec 17, stage D item 2 (tutorial): human Danny can punch whatever power is picked on the wheel (the attack button
used to do nothing unless the basic attack was picked), a soft FentonPunch balance row, the TutorialOver flag set at
the end of M2, and Danny's line when a door or bus is not open yet. Backs up what it changes. Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary; G = unreal.DPBlueprintGraphTools
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")

# ---- balance: FentonPunch, a third of the first ghost punch
dt = eal.load_asset("/Game/Balance/DT_Attacks"); lines = dt.export_to_csv_string().splitlines(); before = list(lines)
p1 = next(l for l in lines if l.startswith("Punch1,")); dmg = float(p1.split(",")[3].strip('"'))
row = 'FentonPunch,"Human punch","Danny","%.6f","0.600000","0.000000","0.000000","0","Danny Fenton without his powers: a third of the first ghost punch"' % round(dmg / 3.0, 1)
have = {l.split(",")[0]: i for i, l in enumerate(lines)}
if "FentonPunch" in have: lines[have["FentonPunch"]] = row
else: lines.append(row)
unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(lines)); after = dt.export_to_csv_string().splitlines()
if len(after) != len(lines) or any(a.split(",")[0] != b.split(",")[0] for a, b in zip(after, lines)):
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("balance table changed unexpectedly; put back")
print("Punch1", dmg, "-> FentonPunch", round(dmg / 3.0, 1), "| rows", len(after) - 1, "| saved:", eal.save_asset("/Game/Balance/DT_Attacks", only_if_is_dirty=False))

# ---- dialogue
D = {"Tutorial_Locked": [("Danny", "Not now. I should get home first. Mom and Dad said they had something to show me.")]}
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue"); before = dt.export_to_csv_string().splitlines()
def drow(key, who, line): return '%s,"%s","None","%s","0.000000","None"' % (key, who, line)
have = {l.split(",")[0] for l in before}
add = [drow("%s_%d" % (k, i + 1), who, line) for k, ls in D.items() for i, (who, line) in enumerate(ls) if "%s_%d" % (k, i + 1) not in have]
if add:
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add)); after = dt.export_to_csv_string().splitlines()
    if after[:len(before)] != before or len(after) != len(before) + len(add):
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
    print("dialogue rows added:", len(add), eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))

# ---- M2 ends the tutorial
P = "/Game/Missions/Act1/DA_M2_ThePortal"; B = "/Game/_Backups/Tutorial/DA_M2_ThePortal"
if not eal.does_asset_exist(B): eal.duplicate_asset(P, B); eal.save_asset(B, only_if_is_dirty=False)
m = eal.load_asset(P); objs = list(m.get_editor_property("objectives")); last = objs[-1]
fl = [str(x) for x in last.get_editor_property("set_story_flags")]
if "TutorialOver" not in fl: last.set_editor_property("set_story_flags", fl + ["TutorialOver"])
m.set_editor_property("objectives", objs); print("M2 last step", last.get_editor_property("target_tag"), "flags", [str(x) for x in last.get_editor_property("set_story_flags")], "saved:", eal.save_asset(P, only_if_is_dirty=False))

# ---- BP_MainCharacter: human attack with any power picked -> the basic attack (punch)
P = "/Game/ThirdPerson/Blueprints/BP_MainCharacter"; B = "/Game/_Backups/Tutorial/BP_MainCharacter"
bp = eal.load_asset(P)
d = G.describe_nodes(bp, "EventGraph", ["K2Node_SwitchEnum_4", "K2Node_CallFunction_157", "K2Node_IfThenElse_94", "K2Node_IfThenElse_95"])
print("\n".join(str(x)[:160] for x in d))
assert "BasicAttack" in str(d[1]), "the human attack call is not where it was; nothing changed"
if not eal.does_asset_exist(B): print("backup:", bool(eal.duplicate_asset(P, B)), eal.save_asset(B, only_if_is_dirty=False))
wired = []
for pin in ("NewEnumerator0", "NewEnumerator1", "NewEnumerator2", "NewEnumerator3", "NewEnumerator4", "NewEnumerator8", "NewEnumerator9", "NewEnumerator10"):
    wired.append((pin, G.connect_pins(bp, "EventGraph", "K2Node_SwitchEnum_4", pin, "K2Node_CallFunction_157", "execute")))
for n in ("K2Node_IfThenElse_94", "K2Node_IfThenElse_95"):          # finger gun or thermos picked but not his yet: punch
    wired.append((n, G.connect_pins(bp, "EventGraph", n, "else", "K2Node_CallFunction_157", "execute")))
print("wired:", wired)
print("compile:", G.compile_with_report(bp)[:300], "| saved:", eal.save_asset(P, only_if_is_dirty=False))
