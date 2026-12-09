"""Builds LS_M1_Dash: Dash walks up to Danny in the main hall, they trade their three lines, and Dash shoves him back
into the lockers on the west wall. Then adds the cutscene step to M1 after "Get past Dash". Safe to run again.
Stand-in acting: Dash only has idle and walk animations, so the shove is done by moving him."""
import sys, importlib, unreal
sys.path.insert(0, unreal.Paths.project_saved_dir() + "ClaudeBridge/lib")
import cine; importlib.reload(cine)
from cine import Scene, MESH_YAW, eal, eas
w = cine.world(); assert w.get_name() == "Casper_High", w.get_name()
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
FZ = -174.45
A = "/Game/Characters/danny/DannyFenton/Animations/"
# lines: Dash 0.4-3.3, Danny 3.3-6.5, Dash 6.5-9.0; shove at 8.6
T_ARRIVE, T_DANNY, T_NOPE, T_SHOVE, T = 2.2, 3.3, 6.5, 8.6, 11.2
S = Scene("LS_M1_Dash", T)
dz, hz = FZ + 7.0, FZ + 3.0
D0, D1 = (560.0, 290.0), (312.0, 290.0)            # Danny: where he stands, and against the lockers (locker fronts are at x 265)
H0, H1, H2, H3 = (760.0, 560.0), (668.0, 300.0), (610.0, 295.0), (700.0, 720.0)
danny = S.person("Danny", "/Game/Characters/danny/DannyFenton/DannyFenton1", 0.7212)
S.transform(danny, [(0.0, *D0, dz, 0 + MESH_YAW, 0), (T_SHOVE, *D0, dz, 0 + MESH_YAW, 0), (T_SHOVE + 0.32, *D1, dz, 0 + MESH_YAW, 0), (T, *D1, dz, 0 + MESH_YAW, 0)], scale=0.7212)
S.anim(danny, A + "Breathing_Idle", 0.0, T_SHOVE)
S.anim(danny, A + "Hit_Reaction", T_SHOVE, T_SHOVE + 1.1)
S.anim(danny, A + "Crouch_Idle", T_SHOVE + 1.1, T)
dash = S.person("Dash", "/Game/Characters/Dash/SK_Dash", 1.1)
face0 = cine.look((*H0, 0), (*H1, 0))[0]; face3 = cine.look((*H2, 0), (*H3, 0))[0]
S.transform(dash, [(0.0, *H0, hz, face0 + MESH_YAW, 0), (T_ARRIVE, *H1, hz, 180 + MESH_YAW, 0), (T_SHOVE - 0.15, *H1, hz, 180 + MESH_YAW, 0), (T_SHOVE + 0.12, *H2, hz, 180 + MESH_YAW, 0),
                   (T_SHOVE + 0.9, *H2, hz, 180 + MESH_YAW, 0), (T_SHOVE + 1.4, *H2, hz, face3 + MESH_YAW, 0), (T, *H3, hz, face3 + MESH_YAW, 0)], scale=1.1)
S.anim(dash, "/Game/Characters/Dash/Animations/Dash_Walk", 0.0, T_ARRIVE)
S.anim(dash, "/Game/Characters/Dash/Animations/Dash_Idle", T_ARRIVE, T_SHOVE + 1.4)
S.anim(dash, "/Game/Characters/Dash/Animations/Dash_Walk", T_SHOVE + 1.4, T)
head = FZ + 150.0
shots = [S.shot("Cam 1 Dash Arrives", (470.0, 60.0, FZ + 165.0), (640.0, 330.0, FZ + 125.0), 0.0, T_DANNY, 30.0, pos2=(490.0, 90.0, FZ + 165.0)),
         S.shot("Cam 2 Danny", (700.0, 400.0, head + 15.0), (D0[0], D0[1], head - 12.0), T_DANNY, T_NOPE, 50.0),
         S.shot("Cam 3 Dash", (520.0, 200.0, head), (H1[0], H1[1], head + 25.0), T_NOPE, T_SHOVE - 0.5, 50.0),
         S.shot("Cam 4 Shove", (640.0, -40.0, FZ + 140.0), (430.0, 290.0, FZ + 105.0), T_SHOVE - 0.5, T, 28.0)]
S.cuts(shots)
actors = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
b = S.seq.add_possessable(actors["M1 Dash NPC"])
sec = b.add_track(unreal.MovieSceneVisibilityTrack).add_section(); sec.set_range_seconds(0.0, T); sec.get_all_channels()[0].set_default(False)
S.save()

# where the player is put when it ends: by the lockers
if "M1 Dash End" not in actors:
    tp = eas.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(340.0, 290.0, -82.0), unreal.Rotator(0, 0, 90))
    tp.set_actor_label("M1 Dash End"); tp.set_folder_path("Missions/M1"); tp.tags = ["M1_DashEnd"]
da = eal.load_asset("/Game/Missions/Act1/DA_M1_ANormalDay")
objs = list(da.get_editor_property("objectives"))
have = any(o.get_editor_property("cutscene").get_asset_name() == "LS_M1_Dash" for o in objs if hasattr(o.get_editor_property("cutscene"), "get_asset_name"))
if not have:
    bk = "/Game/_Backups/M1Dash/DA_M1_ANormalDay"
    if not eal.does_asset_exist(bk): print("backup:", bool(eal.duplicate_asset("/Game/Missions/Act1/DA_M1_ANormalDay", bk)), eal.save_asset(bk, only_if_is_dirty=False))
    i = next(n for n, o in enumerate(objs) if str(o.get_editor_property("target_tag")) == "M1_Dash")
    objs[i].set_editor_property("dialogue_on_complete", "None")
    new = unreal.DPObjective()
    new.set_editor_property("type", unreal.DPObjectiveType.CUTSCENE); new.set_editor_property("cutscene", S.seq)
    new.set_editor_property("dialogue_on_start", "M1_Dash"); new.set_editor_property("teleport_player_to", "M1_DashEnd")
    objs.insert(i + 1, new)
    da.set_editor_property("objectives", objs)
    print("M1 saved:", eal.save_asset("/Game/Missions/Act1/DA_M1_ANormalDay", only_if_is_dirty=False))
for n, o in enumerate(eal.load_asset("/Game/Missions/Act1/DA_M1_ANormalDay").get_editor_property("objectives")):
    g = o.get_editor_property
    print("M1", n, "|", g("text"), "|", str(g("type")).split(".")[-1].split(":")[0], "|", g("target_tag"), "| start:", g("dialogue_on_start"), "| done:", g("dialogue_on_complete"), "| tp:", g("teleport_player_to"))
print("map saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/CasperHigh/Casper_High"))
