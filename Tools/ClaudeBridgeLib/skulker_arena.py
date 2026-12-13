"""Skulker, part A: makes BP_SkulkerBoss (stand-in look: the generic ghost, bigger), places the boss-fight test set-up
in the park (folder Missions/M10/Arena, only present during M10) and points M10's fight at him instead of the old
stand-in wave (which is kept but retired). Open world. Safe to run again."""
import math, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if w.get_name() != "OpenWorldMap":
    assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
    les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap"); w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
G = unreal.DPBlueprintGraphTools; T = unreal.DPObjectiveType
# ---- the Blueprint ----
BP = "/Game/Bosses/Skulker/BP_SkulkerBoss"
if not eal.does_asset_exist(BP):
    f = unreal.BlueprintFactory(); f.set_editor_property("parent_class", unreal.DPSkulkerBoss)
    bp = unreal.AssetToolsHelpers.get_asset_tools().create_asset("BP_SkulkerBoss", "/Game/Bosses/Skulker", unreal.Blueprint, f)
    print("hits wired:", G.wire_interface_event_to_function(bp, "/Game/Powers/BPIDamageInteraction", "DamagePawn(Enum)", "ReceiveDPHit"))
bp = eal.load_asset(BP)
ghost = unreal.get_default_object(eal.load_blueprint_class("/Game/AI/Evil/GenericGhost/BP_GenericGhost")).mesh
cdo = unreal.get_default_object(bp.generated_class()); m = cdo.mesh
m.set_skeletal_mesh_asset(ghost.get_skeletal_mesh_asset())
for k in ("anim_class", "relative_location", "relative_rotation", "relative_scale3d"):
    try: m.set_editor_property(k, ghost.get_editor_property(k))
    except Exception as ex: print("  could not copy", k, str(ex)[:60])
print("BP_SkulkerBoss:", G.compile_with_report(bp)[:80], "saved:", eal.save_asset(BP, only_if_is_dirty=False))
# ---- the park ----
WP = unreal.WorldPartitionBlueprintLibrary
WP.load_actors([d.guid for d in WP.get_actor_descs() if str(d.label).startswith(("M10 ", "M8 Ember", "Park"))])
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
F = "Missions/M10/Arena"; PX = -39500.0; CX, CY = PX, -43900.0
def spawn(cls, label, loc, yaw=0.0):
    a = acts.get(label) or eas.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(0, 0, yaw))
    a.set_actor_label(label); a.set_actor_location(unreal.Vector(*loc), False, False); a.set_actor_rotation(unreal.Rotator(0, 0, yaw), False); a.set_folder_path(F); acts[label] = a
    return a
stage = acts.get("M8 Ember"); sz = stage.get_actor_location().z if stage else 262.0
sk = spawn(eal.load_blueprint_class(BP), "M10 Skulker", (PX, -45150.0, sz + 120.0), 90.0)
sk.set_actor_scale3d(unreal.Vector(1.5, 1.5, 1.5)); sk.set_editor_property("leash_radius", 3000.0)
for i, (x, y) in enumerate(((PX - 1100, -43200), (PX + 1100, -43200), (PX - 1100, -44500), (PX + 1100, -44500)), 1):
    l = spawn(unreal.DPFloodLamp, "M10 Flood Lamp %d" % i, (x, y, 0.0), math.degrees(math.atan2(CY - y, CX - x))); l.set_editor_property("only_during_missions", ["M10"])
g = spawn(unreal.DPGenerator, "M10 Generator", (PX + 300.0, -42300.0, 0.0)); g.set_editor_property("only_during_missions", ["M10"])
v = spawn(unreal.DPStakeoutVan, "M10 Stakeout Van (Jack)", (PX - 700.0, -42200.0, 0.0), -90.0)
v.set_editor_property("only_during_missions", ["M10"]); v.set_editor_property("cage_location_is_local", False); v.set_editor_property("cage_location", unreal.Vector(PX + 850.0, -44750.0, 92.0))
old = acts.get("M10 Skulker (stand-in)")
if old: old.modify(); old.set_editor_property("wave_tag", "M10_Retired"); old.set_folder_path("Missions/M10/Retired")
# ---- the mission ----
P = "/Game/Missions/Act1/DA_M10_TheHunter"; m10 = eal.load_asset(P); objs = list(m10.get_editor_property("objectives"))
def obj(text, typ, tag, start="None", done="None"):
    o = unreal.DPObjective()
    for k, val in (("text", unreal.Text(text)), ("type", typ), ("target_tag", tag), ("dialogue_on_start", start), ("dialogue_on_complete", done), ("secret_rule_off", True)): o.set_editor_property(k, val)
    return o
i = next((k for k, o in enumerate(objs) if str(o.get_editor_property("target_tag")) == "M10_Boss"), None)
if i is not None:
    start, done = objs[i].get_editor_property("dialogue_on_start"), objs[i].get_editor_property("dialogue_on_complete")
    objs[i:i + 1] = [obj("Defeat Skulker", T.CUSTOM, "M10_Skulker", start=start), obj("Capture Skulker with the thermos", T.INTERACT, "M10_SkulkerCapture", done=done)]
    m10.set_editor_property("objectives", objs)
print("M10 steps:", [(str(o.get_editor_property("text")), str(o.get_editor_property("target_tag"))) for o in m10.get_editor_property("objectives")], "saved:", eal.save_asset(P, only_if_is_dirty=False))
print("arena placed; old wave retired:", bool(old), "saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
