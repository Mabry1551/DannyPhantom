"""Wires the end of M2 (LS_M2_Goodbye) and the start of M3 (LS_M3_Wake, Jazz in the hallway). Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert w.get_name() == "FentonWorks"
GROUND = -27.0
LAND, LAND_FACE = (8712.5, -112.5), -142.0
JAZZ = (8450.0, -450.0)

# ---- dialogue ----
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue")
names = [str(n) for n in unreal.DataTableFunctionLibrary.get_data_table_row_names(dt)]
ROWS = [("Danny", "I'm... me again. Okay. That's good. That's really good."),
        ("Sam", "We should go before your parents get back. Are you going to be okay?"),
        ("Danny", "Ask me tomorrow."),
        ("Tucker", "Text us if you start floating. Or glowing. Or anything, really."),
        ("Sam", "Get some sleep, Danny.")]
if "M2_Goodbye_1" not in names:
    before = dt.export_to_csv_string().splitlines()
    new = ['M2_Goodbye_%d,"%s","None","%s","0.000000","None"' % (i + 1, s, l) for i, (s, l) in enumerate(ROWS)]
    ok = unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + new))
    after = dt.export_to_csv_string().splitlines()
    if not ok or after[:len(before)] != before or len(after) != len(before) + len(new):
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before))
        raise RuntimeError("dialogue import did not round-trip; table restored")
    print("goodbye lines added, saved:", eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))
print("goodbye scene:", [(str(x.speaker), str(x.line)) for x in unreal.DPDialogueSubsystem.load_scene("M2_Goodbye")])

# ---- level: where Danny lands, and Jazz ----
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
def spawn(cls, label, loc, yaw=0.0):
    a = acts.get(label) or eas.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(0, 0, yaw))
    a.set_actor_label(label); a.set_actor_location(unreal.Vector(*loc), False, False); a.set_actor_rotation(unreal.Rotator(0, 0, yaw), False)
    a.set_folder_path("Missions/M3"); acts[label] = a
    return a
tp = spawn(unreal.TargetPoint, "M3 Kitchen", (LAND[0], LAND[1], GROUND + 92.0), LAND_FACE); tp.tags = ["M3_Kitchen"]
import math
jazz_yaw = math.degrees(math.atan2(LAND[1] - JAZZ[1], LAND[0] - JAZZ[0]))
jazz_cls = eal.load_blueprint_class("/Game/Characters/Jazz/BP_Jazz")
jz = spawn(jazz_cls, "M3 Jazz (BP_Jazz)", (JAZZ[0], JAZZ[1], GROUND + 91.0), jazz_yaw)
ip = spawn(unreal.DPInteractPoint, "M3 Jazz Talk", (JAZZ[0], JAZZ[1], GROUND + 100.0))
i = ip.get_editor_property("interactable")
i.set_editor_property("interact_tag", "M3_Jazz"); i.set_editor_property("prompt_text", unreal.Text("Talk to Jazz"))
i.set_editor_property("interact_radius", 260.0); i.set_editor_property("only_during_objective", True)
print("placed:", [(l, tuple(round(v) for v in (acts[l].get_actor_location().x, acts[l].get_actor_location().y, acts[l].get_actor_location().z))) for l in ("M3 Kitchen", "M3 Jazz (BP_Jazz)", "M3 Jazz Talk")])
print("map saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))

# ---- M2: goodbye scene after the "what just happened" dialogue ----
da = eal.load_asset("/Game/Missions/Act1/DA_M2_ThePortal")
objs = list(da.get_editor_property("objectives"))
if not any(o.get_editor_property("cutscene") and o.get_editor_property("cutscene").get_name() == "LS_M2_Goodbye" for o in objs):
    o = unreal.DPObjective()
    o.set_editor_property("type", unreal.DPObjectiveType.CUTSCENE)
    o.set_editor_property("target_tag", "M2_Goodbye")
    o.set_editor_property("cutscene", eal.load_asset("/Game/Cinematics/Act1/LS_M2_Goodbye"))
    o.set_editor_property("dialogue_on_start", "M2_Goodbye"); o.set_editor_property("dialogue_delay", 2.5)
    o.set_editor_property("stop_following", [unreal.DPCompanion.SAM, unreal.DPCompanion.TUCKER])
    o.set_editor_property("call_on_player_on_complete", "SetFenton")
    o.set_editor_property("teleport_player_to", "M2_AfterTransform")
    objs.append(o); da.set_editor_property("objectives", objs)
    print("M2 saved:", eal.save_asset("/Game/Missions/Act1/DA_M2_ThePortal", only_if_is_dirty=False))

# ---- M3: the wake-up cutscene, then Jazz ----
bk = "/Game/_Backups/M3Wake/DA_M3_SomethingsWrong"
if not eal.does_asset_exist(bk):
    print("M3 backup:", bool(eal.duplicate_asset("/Game/Missions/Act1/DA_M3_SomethingsWrong", bk)), eal.save_asset(bk, only_if_is_dirty=False))
da3 = eal.load_asset("/Game/Missions/Act1/DA_M3_SomethingsWrong")
objs = list(da3.get_editor_property("objectives"))
o = objs[0]
o.set_editor_property("type", unreal.DPObjectiveType.CUTSCENE); o.set_editor_property("text", unreal.Text(""))
o.set_editor_property("cutscene", eal.load_asset("/Game/Cinematics/Act1/LS_M3_Wake"))
o.set_editor_property("dialogue_on_start", "M3_Fall"); o.set_editor_property("dialogue_delay", 5.0)
o.set_editor_property("teleport_player_to", "M3_Kitchen"); o.set_editor_property("call_on_player_on_start", "SetFenton")
objs[0] = o
o = objs[1]; o.set_editor_property("text", unreal.Text("Talk to Jazz")); objs[1] = o
da3.set_editor_property("objectives", objs)
print("M3 saved:", eal.save_asset("/Game/Missions/Act1/DA_M3_SomethingsWrong", only_if_is_dirty=False))
for name, d in (("M2", da), ("M3", da3)):
    for n, o in enumerate(d.get_editor_property("objectives")):
        g = o.get_editor_property
        print(name, n, "|", g("text"), "|", g("type"), "|", g("target_tag"), "| start:", g("dialogue_on_start"), "| cs:", g("cutscene").get_name() if g("cutscene") else None, "| tp:", g("teleport_player_to"), "| call:", g("call_on_player_on_start"), g("call_on_player_on_complete"), "| stop:", g("stop_following"))
