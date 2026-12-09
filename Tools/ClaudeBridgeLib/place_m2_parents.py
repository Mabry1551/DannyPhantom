"""Jack and Maddie in the Fenton Works entry hall for M2: they greet Danny (M2_Arrive), then walk out of the front
door by themselves and stay gone. Also makes the end of M2 use the player's own transformation back to human
(ResetGoghost) before the goodbye scene. Safe to run again."""
import math, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert w.get_name() == "FentonWorks"
GROUND = -27.0
FLAG = "M2_ParentsLeft"
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
start = next(a for a in eas.get_all_level_actors() if a.get_class().get_name() == "PlayerStart" and str(a.player_start_tag) == "Spawn_3")
sp = start.get_actor_location()
zone = next(a for a in eas.get_all_level_actors() if a.get_class().get_name() == "BP_TeleportZone_C")
zl = zone.get_actor_location()
print("front door start:", (round(sp.x), round(sp.y), round(sp.z)), " door zone:", (round(zl.x), round(zl.y), round(zl.z)))

def spawn(cls, label, loc, yaw=0.0):
    a = acts.get(label) or eas.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(0, 0, yaw))
    a.set_actor_label(label); a.set_actor_location(unreal.Vector(*loc), False, False); a.set_actor_rotation(unreal.Rotator(0, 0, yaw), False)
    a.set_folder_path("Missions/M2"); acts[label] = a
    return a
door = spawn(unreal.TargetPoint, "M2 Front Door (parents leave here)", (zl.x + 60.0, zl.y, GROUND + 92.0)); door.tags = ["FW_FrontDoor"]

def parent(label, bp_path, pos, idle, walk):
    cdo = unreal.get_default_object(eal.load_blueprint_class(bp_path))
    m = cdo.mesh
    yaw = math.degrees(math.atan2(sp.y - pos[1], sp.x - pos[0]))
    a = spawn(unreal.DPStoryNPC, label, (pos[0], pos[1], GROUND + 92.0), yaw)
    am = a.get_editor_property("mesh")
    am.set_skeletal_mesh_asset(m.get_skeletal_mesh_asset())
    am.set_editor_property("relative_scale3d", m.get_editor_property("relative_scale3d"))
    rl = m.get_editor_property("relative_location")
    am.set_editor_property("relative_location", unreal.Vector(rl.x, rl.y, rl.z))
    am.set_editor_property("relative_rotation", m.get_editor_property("relative_rotation"))
    a.set_editor_property("idle_animation", eal.load_asset(idle)); a.set_editor_property("walk_animation", eal.load_asset(walk))
    a.set_editor_property("only_during_missions", ["M2"])
    a.set_editor_property("leave_to_tag", "FW_FrontDoor"); a.set_editor_property("gone_after_story_flag", FLAG)
    i = a.get_editor_property("interactable")
    i.set_editor_property("interact_tag", "NoTalk"); i.set_editor_property("only_during_objective", True)
    print(label, "mesh", m.get_skeletal_mesh_asset().get_name(), "scale %.4f" % m.get_editor_property("relative_scale3d").x, "mesh z %.0f" % rl.z, "capsule", cdo.capsule_component.get_unscaled_capsule_half_height(), "at", pos)
    return a
J = "/Game/Characters/Jack/JackFenton/"; M = "/Game/Characters/Maddie/MaddieFenton/"
jack = parent("M2 Jack", J + "BP_Jack", (sp.x + 400.0, sp.y + 110.0), J + "Animations/Talking", J + "Animations/Walking")
maddie = parent("M2 Maddie", M + "BP_Maddie", (sp.x + 430.0, sp.y - 90.0), M + "Animations/Idle", M + "Animations/Walking__1_")
r = spawn(unreal.DPStoryFlagRelay, "M2 Relay Parents Leave", (sp.x + 400.0, sp.y, GROUND + 250.0))
r.set_editor_property("story_flag", FLAG); r.set_editor_property("targets", [jack, maddie]); r.set_editor_property("function_name", "Leave")
print("map saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))

# ---- mission data ----
da = eal.load_asset("/Game/Missions/Act1/DA_M2_ThePortal")
objs = list(da.get_editor_property("objectives"))
o = objs[0]
flags = [str(f) for f in o.get_editor_property("set_story_flags")]
if FLAG not in flags: o.set_editor_property("set_story_flags", flags + [FLAG])
objs[0] = o
gi = next(n for n, o in enumerate(objs) if o.get_editor_property("cutscene") and o.get_editor_property("cutscene").get_name() == "LS_M2_Goodbye")
g = objs[gi]; g.set_editor_property("dialogue_delay", 0.5); objs[gi] = g
if not any(str(o.get_editor_property("call_on_player_on_start")) == "ResetGoghost" for o in objs):
    t = unreal.DPObjective()
    t.set_editor_property("type", unreal.DPObjectiveType.WAIT); t.set_editor_property("wait_seconds", 3.2)
    t.set_editor_property("target_tag", "M2_TurnBack"); t.set_editor_property("call_on_player_on_start", "ResetGoghost")
    objs.insert(gi, t)
da.set_editor_property("objectives", objs)
print("M2 saved:", eal.save_asset("/Game/Missions/Act1/DA_M2_ThePortal", only_if_is_dirty=False))
for n, o in enumerate(da.get_editor_property("objectives")):
    g = o.get_editor_property
    print("M2", n, "|", g("text"), "|", g("type"), "|", g("target_tag"), "| start:", g("dialogue_on_start"), g("dialogue_delay"), "| cs:", g("cutscene").get_name() if g("cutscene") else None, "| wait:", g("wait_seconds"), "| flags:", [str(f) for f in g("set_story_flags")], "| call:", g("call_on_player_on_start"), g("call_on_player_on_complete"))
