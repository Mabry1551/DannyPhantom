"""Places the rest of M3 in Fenton Works: the search trigger at the lab stairs, Maddie and Jack in the lab, the
Fenton Thermos (only there during M3), the ghost that comes through the portal, and the report to Mom.
Safe to run again."""
import math, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert w.get_name() == "FentonWorks"
LAB = -317.0
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
def floor_at(x, y):
    h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, LAB + 200), unreal.Vector(x, y, LAB - 60), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)
    return round(h.to_tuple()[4].z) if h else None
def spawn(cls, label, loc, yaw=0.0):
    a = acts.get(label) or eas.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(0, 0, yaw))
    a.set_actor_label(label); a.set_actor_location(unreal.Vector(*loc), False, False); a.set_actor_rotation(unreal.Rotator(0, 0, yaw), False)
    a.set_folder_path("Missions/M3"); acts[label] = a
    return a

# 1. search trigger: the same spot as the M2 lab trigger (the lab stairs)
ref = acts["M2 Lab"]; rl = ref.get_actor_location()
t = spawn(unreal.DPObjectiveTrigger, "M3 Search", (rl.x, rl.y, rl.z))
t.set_editor_property("objective_tag", "M3_Search"); t.get_editor_property("box").set_box_extent(unreal.Vector(400, 220, 150))

# 2. Mom and Dad in the lab (M3 only)
def parent(label, bp_path, pos, face_to, idle, tag, prompt):
    cdo = unreal.get_default_object(eal.load_blueprint_class(bp_path)); m = cdo.mesh
    yaw = math.degrees(math.atan2(face_to[1] - pos[1], face_to[0] - pos[0]))
    a = spawn(unreal.DPStoryNPC, label, (pos[0], pos[1], LAB + 92.0), yaw)
    am = a.get_editor_property("mesh")
    am.set_skeletal_mesh_asset(m.get_skeletal_mesh_asset())
    am.set_editor_property("relative_scale3d", m.get_editor_property("relative_scale3d"))
    am.set_editor_property("relative_location", m.get_editor_property("relative_location"))
    am.set_editor_property("relative_rotation", m.get_editor_property("relative_rotation"))
    a.set_editor_property("idle_animation", eal.load_asset(idle))
    a.set_editor_property("only_during_missions", ["M3"])
    i = a.get_editor_property("interactable")
    i.set_editor_property("interact_tag", tag); i.set_editor_property("prompt_text", unreal.Text(prompt))
    i.set_editor_property("only_during_objective", True); i.set_editor_property("interact_radius", 280.0)
    print(label, "at", pos, "floor", floor_at(*pos))
    return a
J = "/Game/Characters/Jack/JackFenton/"; M = "/Game/Characters/Maddie/MaddieFenton/"
MOM = (9950.0, -2150.0)
parent("M3 Maddie", M + "BP_Maddie", MOM, (rl.x, rl.y), M + "Animations/Idle", "M3_Mom", "Talk to Mom")
parent("M3 Jack", J + "BP_Jack", (10330.0, -1720.0), (10640.0, -1852.0), J + "Animations/Working_On_Device", "NoTalk", "Talk")
def point(label, loc, tag, prompt, radius, missions=("M3",)):
    a = spawn(unreal.DPInteractPoint, label, loc)
    i = a.get_editor_property("interactable")
    i.set_editor_property("interact_tag", tag); i.set_editor_property("prompt_text", unreal.Text(prompt))
    i.set_editor_property("interact_radius", float(radius)); i.set_editor_property("only_during_objective", True)
    a.set_editor_property("only_during_missions", list(missions))
    return a
point("M3 Mom Report", (MOM[0], MOM[1], LAB + 100.0), "M3_Mom2", "Talk to Mom", 280)

# 3. the thermos, where the old pickup used to sit (lab storage shelf); shown during M3 only, gone once taken
th = point("M3 Thermos", (9902.0, -3376.0, -155.0) if "M3 Thermos" not in acts else tuple(getattr(acts["M3 Thermos"].get_actor_location(), k) for k in "xyz"), "M3_Thermos", "Take the Fenton Thermos", 330)
p = th.get_editor_property("prop")
p.set_static_mesh(eal.load_asset("/Game/Objects/Thermos/Plutonium_Canister_0820214244_texture"))
p.set_material(0, eal.load_asset("/Game/Objects/Thermos/Material_001"))
p.set_editor_property("relative_scale3d", unreal.Vector(0.2985, 0.4305, 0.2581))
print("thermos: floor under it", floor_at(9902.0, -3376.0), " nearest lab floor", floor_at(9902.0, -3200.0))

# 4. the ghost that came through the portal
wave = spawn(unreal.DPGhostWave, "M3 Ghost", (9700.0, -2500.0, LAB + 120.0))
wave.set_editor_property("wave_tag", "M3_Ghost"); wave.set_editor_property("ghost_count", 1)
wave.set_editor_property("ghost_class", eal.load_blueprint_class("/Game/AI/Evil/GenericGhost/BP_GenericGhost"))
wave.get_editor_property("area").set_box_extent(unreal.Vector(350, 300, 10))
print("map saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))

# 5. mission data: taking the thermos puts it in Danny's hand (his own Gets Thermos event)
da = eal.load_asset("/Game/Missions/Act1/DA_M3_SomethingsWrong")
objs = list(da.get_editor_property("objectives"))
for n, o in enumerate(objs):
    if str(o.get_editor_property("target_tag")) == "M3_Thermos":
        o.set_editor_property("call_on_player_on_complete", "Gets Thermos"); objs[n] = o
da.set_editor_property("objectives", objs)
print("M3 saved:", eal.save_asset("/Game/Missions/Act1/DA_M3_SomethingsWrong", only_if_is_dirty=False), "next mission:", da.get_editor_property("next_mission").get_name() if da.get_editor_property("next_mission") else None)
dlg = unreal.DPDialogueSubsystem
for n, o in enumerate(da.get_editor_property("objectives")):
    g = o.get_editor_property
    missing = [str(s) for s in (g("dialogue_on_start"), g("dialogue_on_complete")) if str(s) != "None" and not dlg.load_scene(s)]
    print("M3", n, "|", g("text"), "|", g("type"), "|", g("target_tag"), "| start:", g("dialogue_on_start"), "| done:", g("dialogue_on_complete"), "| powers:", g("unlock_powers"), "| call:", g("call_on_player_on_complete"), "| MISSING DIALOGUE:" if missing else "", missing or "")
tags = {"M3_Jazz", "M3_Mom", "M3_Thermos", "M3_Mom2"}
have = set()
for a in eas.get_all_level_actors():
    for c in a.get_components_by_class(unreal.DPInteractableComponent): have.add(str(c.get_editor_property("interact_tag")))
print("interact tags missing in the level:", sorted(tags - have))
