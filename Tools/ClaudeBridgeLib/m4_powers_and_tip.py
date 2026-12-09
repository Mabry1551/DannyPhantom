"""M4 ending: after Danny reaches Mom he first thinks about practising his powers (this unlocks the ecto orb and the
finger blast), then Mom brings up the concert. M3: a game tip about the thermos after the first capture in the house.
Any map. Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
T, P = unreal.DPObjectiveType, unreal.DPPower
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue")
before = dt.export_to_csv_string().splitlines()
def row(key, who, line): return '%s,"%s","None","%s","0.000000","None"' % (key, who, line)
new = [row("M4_Powers_1", "Danny", "Two ghosts so far, and I only scraped through both times."),
       row("M4_Powers_2", "Danny", "If this keeps happening I have to get better. That spark from my finger, and that glowing ball I nearly threw..."),
       row("M4_Powers_3", "Danny", "They're weak, but they're mine. Time to start practising.")]
have = {l.split(",")[0] for l in before}
add = [l for l in new if l.split(",")[0] not in have]
if add:
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add))
    after = dt.export_to_csv_string().splitlines()
    if after[:len(before)] != before or len(after) != len(before) + len(add):
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
    print("dialogue rows added:", len(add), "saved:", eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))

m4 = eal.load_asset("/Game/Missions/Act1/DA_M4_GoingGhost")
objs = list(m4.get_editor_property("objectives"))
i = next(k for k, o in enumerate(objs) if str(o.get_editor_property("target_tag")) == "M4_Mom" and o.get_editor_property("type") == T.INTERACT)
objs[i].set_editor_property("dialogue_on_complete", "M4_Powers"); objs[i].set_editor_property("unlock_powers", [P.ECTO_BALL, P.FINGER_ZAP])
if not any(o.get_editor_property("type") == T.PLAY_DIALOGUE and str(o.get_editor_property("target_tag")) == "M4_Mom" for o in objs):
    o = unreal.DPObjective(); o.set_editor_property("type", T.PLAY_DIALOGUE); o.set_editor_property("target_tag", "M4_Mom"); objs.insert(i + 1, o)
m4.set_editor_property("objectives", objs)
print("M4 steps:", [(str(o.get_editor_property("text")), str(o.get_editor_property("target_tag"))) for o in m4.get_editor_property("objectives")][-3:], "saved:", eal.save_asset(m4.get_path_name().split(".")[0], only_if_is_dirty=False))

m3 = eal.load_asset("/Game/Missions/Act1/DA_M3_SomethingsWrong")
objs = list(m3.get_editor_property("objectives"))
i = next(k for k, o in enumerate(objs) if str(o.get_editor_property("target_tag")) == "M3_Ghost")
objs[i].set_editor_property("tip_on_complete", unreal.Text("The Fenton Thermos holds one ghost at a time. Take it to the Ghost Portal in the lab and hold Interact to send the ghost back for good. If you empty it anywhere else, the ghost gets out again."))
m3.set_editor_property("objectives", objs)
print("M3 tip set on:", objs[i].get_editor_property("text"), "saved:", eal.save_asset(m3.get_path_name().split(".")[0], only_if_is_dirty=False))
