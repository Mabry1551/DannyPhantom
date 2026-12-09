"""Places M4 Going Ghost: Sam and Tucker outside Fenton Works in the open world, the rooftop trigger and Tucker's
zap target on the Fenton Works roof, one ghost down the street, and Mom in the lab for the report.
Also hides the Fenton Works rooftop workshop (and its collision) until the story builds it. Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
WP = unreal.WorldPartitionBlueprintLibrary
G = unreal.DPBlueprintGraphTools
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()

# ---- Tucker's target: a DPHitTarget Blueprint that takes Danny's hits ----
TP = "/Game/Missions/Act1/Props/BP_ZapTarget"
if not eal.does_asset_exist(TP):
    f = unreal.BlueprintFactory(); f.set_editor_property("parent_class", unreal.DPHitTarget)
    bp = unreal.AssetToolsHelpers.get_asset_tools().create_asset("BP_ZapTarget", "/Game/Missions/Act1/Props", unreal.Blueprint, f)
    print("target wired:", G.wire_interface_event_to_function(bp, "/Game/Powers/BPIDamageInteraction", "DamagePawn(Enum)", "ReceiveDPHit"))
    cdo = unreal.get_default_object(bp.generated_class())
    cdo.get_editor_property("mesh").set_static_mesh(eal.load_asset("/Engine/BasicShapes/Cylinder"))
    cdo.get_editor_property("mesh").set_material(0, eal.load_asset("/Game/Materials/Placeholder/MI_PH_Yellow"))
    print("target compiles:", G.compile_blueprint(bp), "saved:", eal.save_asset(TP, only_if_is_dirty=False))
target_cls = eal.load_blueprint_class(TP)

# ---- open world ----
les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
C, R = (-48000.0, -27600.0), 5000.0
near = [d for d in WP.get_actor_descs() if d.bounds.max.x > C[0] - R and d.bounds.min.x < C[0] + R and d.bounds.max.y > C[1] - R and d.bounds.min.y < C[1] + R and (d.bounds.max.x - d.bounds.min.x) < 60000]
WP.load_actors([d.guid for d in near])
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
fw = acts["BP_FentonWorks"]
house = next(c for c in fw.get_components_by_class(unreal.StaticMeshComponent) if c.get_name() == "StaticMesh")
o, e = unreal.SystemLibrary.get_component_bounds(house)[:2]
ROOF, HX, HY = o.z + e.z, o.x, o.y
GROUND = -10.0
print("Fenton Works roof z %.0f, centre (%.0f, %.0f), half size (%.0f, %.0f)" % (ROOF, HX, HY, e.x, e.y))
def spawn(cls, label, loc, yaw=0.0, folder="Missions/M4"):
    a = acts.get(label) or eas.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(0, 0, yaw))
    a.set_actor_label(label); a.set_actor_location(unreal.Vector(*loc), False, False); a.set_actor_rotation(unreal.Rotator(0, 0, yaw), False)
    a.set_folder_path(folder); acts[label] = a
    return a
r = acts["Fenton Works Top Relay"]; r.modify(); r.set_editor_property("hide_until_flag", True)
def friend(label, comp, mesh, idle, walk, run, mesh_z, pos):
    a = spawn(unreal.DPStoryNPC, label, (pos[0], pos[1], GROUND + 92.0), 180.0)
    m = a.get_editor_property("mesh")
    m.set_skeletal_mesh_asset(eal.load_asset(mesh)); m.set_editor_property("relative_scale3d", unreal.Vector(0.012, 0.012, 0.012))
    m.set_editor_property("relative_location", unreal.Vector(0, 0, mesh_z))
    a.set_editor_property("idle_animation", eal.load_asset(idle)); a.set_editor_property("walk_animation", eal.load_asset(walk)); a.set_editor_property("run_animation", eal.load_asset(run))
    a.set_editor_property("companion", comp); a.set_editor_property("only_during_missions", ["M4"])
    i = a.get_editor_property("interactable"); i.set_editor_property("interact_tag", "NoTalk"); i.set_editor_property("only_during_objective", True)
S = "/Game/Characters/Sam/Basic/"; T = "/Game/Characters/Tucker/TuckerFoley/"
friend("M4 Sam", unreal.DPCompanion.SAM, S + "SamManson", S + "Animations/Neutral_Idle", S + "Animations/Walking", S + "Animations/Slow_Run", -84.31, (-47150.0, -27430.0))
friend("M4 Tucker", unreal.DPCompanion.TUCKER, T + "TuckerFoley1", T + "Animations/Idle", T + "Animations/Walking_While_Texting", T + "Animations/Run_Forward", -82.69, (-47150.0, -27700.0))
t = spawn(unreal.DPObjectiveTrigger, "M4 Meet Friends", (-47230.0, -27560.0, GROUND + 150.0))
t.set_editor_property("objective_tag", "M4_MeetFriends"); t.get_editor_property("box").set_box_extent(unreal.Vector(260, 420, 200))
t = spawn(unreal.DPObjectiveTrigger, "M4 Rooftop", (HX, HY, ROOF + 190.0))
t.set_editor_property("objective_tag", "M4_Rooftop"); t.get_editor_property("box").set_box_extent(unreal.Vector(e.x * 0.8, e.y * 0.8, 200))
tg = spawn(target_cls, "M4 Zap Target", (HX + e.x * 0.45, HY + e.y * 0.45, ROOF + 130.0))
tg.set_actor_rotation(unreal.Rotator(90, 0, 0), False); tg.set_actor_scale3d(unreal.Vector(1.3, 1.3, 0.12))
tg.set_editor_property("report_tag", "M4_TargetHit"); tg.set_editor_property("hits_to_break", 1)
wv = spawn(unreal.DPGhostWave, "M4 Ghost", (-46750.0, -29400.0, GROUND + 130.0))
wv.set_editor_property("wave_tag", "M4_Ghost"); wv.set_editor_property("ghost_count", 1)
wv.set_editor_property("ghost_class", eal.load_blueprint_class("/Game/AI/Evil/GenericGhost/BP_GenericGhost"))
wv.get_editor_property("area").set_box_extent(unreal.Vector(300, 300, 10))
print("open world saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))

# ---- Fenton Works: Mom and Dad stay in the lab for M4, and the report spot ----
les.load_level("/Game/ThirdPerson/Maps/FentonWorks/FentonWorks")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
for l in ("M3 Maddie", "M3 Jack"):
    acts[l].set_editor_property("only_during_missions", ["M3", "M4"])
ml = acts["M3 Maddie"].get_actor_location()
p = spawn(unreal.DPInteractPoint, "M4 Mom", (ml.x, ml.y, ml.z + 8.0))
i = p.get_editor_property("interactable")
i.set_editor_property("interact_tag", "M4_Mom"); i.set_editor_property("prompt_text", unreal.Text("Talk to Mom"))
i.set_editor_property("interact_radius", 280.0); i.set_editor_property("only_during_objective", True)
p.set_editor_property("only_during_missions", ["M4"])
print("Fenton Works saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))

# ---- mission data ----
bk = "/Game/_Backups/M4/DA_M4_GoingGhost"
if not eal.does_asset_exist(bk):
    print("M4 backup:", bool(eal.duplicate_asset("/Game/Missions/Act1/DA_M4_GoingGhost", bk)), eal.save_asset(bk, only_if_is_dirty=False))
da = eal.load_asset("/Game/Missions/Act1/DA_M4_GoingGhost")
objs = list(da.get_editor_property("objectives"))
P = unreal.DPPower
for n, o in enumerate(objs):
    tag = str(o.get_editor_property("target_tag"))
    if tag == "M4_MeetFriends":
        o.set_editor_property("unlock_powers", [P.GOING_GHOST])           # unlocked before he is asked to do it
    if tag == "M4_WentGhost":
        o.set_editor_property("unlock_powers", [P.FLIGHT]); o.set_editor_property("complete_when_player_is", "GoneGhost?")
        o.set_editor_property("start_following", [unreal.DPCompanion.SAM, unreal.DPCompanion.TUCKER])
    if tag == "M4_Rooftop":
        o.set_editor_property("unlock_powers", []); o.set_editor_property("call_on_player_on_start", "GoGhost,ResetGoghost")   # he changes back by mistake
        o.set_editor_property("text", unreal.Text("Go ghost again and fly to the Fenton Works roof"))
    if tag == "M4_TargetHit":
        o.set_editor_property("unlock_powers", [])
    if tag == "M4_Ghost" and o.get_editor_property("type") == unreal.DPObjectiveType.DEFEAT_GHOSTS:
        o.set_editor_property("call_on_player_on_complete", "GoGhost,ResetGoghost")   # and again after the capture
    if tag == "M4_Mom":
        o.set_editor_property("waypoint_tag", "WP_ToFentonWorks")
    objs[n] = o
da.set_editor_property("objectives", objs)
print("M4 saved:", eal.save_asset("/Game/Missions/Act1/DA_M4_GoingGhost", only_if_is_dirty=False))
for n, o in enumerate(da.get_editor_property("objectives")):
    g = o.get_editor_property
    print("M4", n, "|", g("text"), "|", g("target_tag"), "| powers:", [str(p).split(".")[-1].split(":")[0] for p in g("unlock_powers")], "| when:", g("complete_when_player_is"), "| call:", g("call_on_player_on_start"), g("call_on_player_on_complete"), "| follow:", [str(c).split(".")[-1].split(":")[0] for c in g("start_following")], "| wp:", g("waypoint_tag"))
