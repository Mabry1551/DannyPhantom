"""M2 portal scenes (replaces the old LS_M2_Transform blockout) and the things around them. Safe to run again.
 - LS_M2_Transform: Danny walks into the portal to the switch, says his lines, presses it (stand-in animation), the
   switch turns green, the doors shut, open and the portal lights; fade to black; fade in on Danny Phantom lying on
   the lab floor; he gets up.
 - LS_M2_After: Danny, Sam and Tucker stand in a circle and talk (the player is held in the scene).
 - The switch no longer turns green when used; the relays turn it green and run the doors at set times in the scene.
 - A stand-in locker holding the jumpsuit.
The switch position is read from the level, so if the switch is moved, run this again."""
import sys, importlib, math, unreal
sys.path.insert(0, unreal.Paths.project_saved_dir() + "ClaudeBridge/lib")
import cine; importlib.reload(cine)
from cine import Scene, MESH_YAW, eal, eas
w = cine.world(); assert w.get_name() == "FentonWorks", w.get_name()
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
LAB_Z, IN_Z = -317.0, -270.0
F = "/Game/Characters/danny/DannyFenton/Animations/"; PH = "/Game/Characters/danny/DannyPhantom/Animations/"
sw = acts["BPSwitch"].get_actor_location(); SWITCH = (sw.x, sw.y, sw.z)
MID = (10800.0, -1852.0)
d = math.hypot(MID[0] - sw.x, MID[1] - sw.y)
STAND = (sw.x + (MID[0] - sw.x) / d * 85.0, sw.y + (MID[1] - sw.y) / d * 85.0)          # 85 cm in front of the switch
face_sw = cine.look((*STAND, 0), (sw.x, sw.y, 0))[0]
print("switch at (%.0f, %.0f, %.0f); Danny stands at (%.0f, %.0f)" % (sw.x, sw.y, sw.z, *STAND))

# ---------------- LS_M2_Transform ----------------
T_IN, T_PRESS, T_GREEN, T_SHUT, T_OPEN, T_BLACK, T_UPSTART, T = 4.6, 11.4, 12.1, 13.2, 15.2, 18.2, 21.2, 27.0
DIE = eal.load_asset(PH + "Die").get_play_length()
S = Scene("LS_M2_Transform", T)
start, step = (10330.0, -1852.0), (10610.0, -1852.0)
fen = S.person("Danny (Fenton)", "/Game/Characters/danny/DannyFenton/DannyFenton1", 0.7212)
t_step = T_IN * 0.62
S.transform(fen, [(0.0, *start, LAB_Z + 7, 0 + MESH_YAW, 0), (t_step - 0.25, step[0] - 30, step[1], LAB_Z + 7, 0 + MESH_YAW, 0), (t_step, step[0] + 40, step[1], IN_Z + 7, 0 + MESH_YAW, 0),
                  (T_IN, *STAND, IN_Z + 7, cine.look((*step, 0), (*STAND, 0))[0] + MESH_YAW, 0), (T_IN + 0.6, *STAND, IN_Z + 7, face_sw + MESH_YAW, 0),
                  (T_BLACK, *STAND, IN_Z + 7, face_sw + MESH_YAW, 0), (T_BLACK + 0.04, *cine.AWAY, MESH_YAW, 0), (T, *cine.AWAY, MESH_YAW, 0)], scale=0.7212)
S.anim(fen, F + "Walking", 0.0, T_IN)
S.anim(fen, F + "Breathing_Idle", T_IN, T_PRESS)
S.anim(fen, F + "Standing_1H_Magic_Attack_01", T_PRESS, T_PRESS + 1.1)          # stand-in for pressing the switch
S.anim(fen, F + "Breathing_Idle", T_PRESS + 1.1, T)
out = (10400.0, -1852.0)
pha = S.person("Danny (Phantom)", "/Game/Characters/danny/DannyPhantom/DannyPhantom", 0.7212)
S.transform(pha, [(0.0, *cine.AWAY, 180 + MESH_YAW, 0), (T_BLACK, *cine.AWAY, 180 + MESH_YAW, 0), (T_BLACK + 0.04, *out, LAB_Z + 7, 180 + MESH_YAW, 0), (T, *out, LAB_Z + 7, 180 + MESH_YAW, 0)], scale=0.7212)
S.anim(pha, PH + "Die", 0.0, T_UPSTART, start_at=DIE - 0.07)          # held on the last pose: lying on the floor
S.anim(pha, PH + "Die", T_UPSTART, T_UPSTART + DIE, reverse=True)     # the fall played backwards = getting up
S.anim(pha, PH + "Idle", T_UPSTART + DIE, T)
for label, mesh, idle, y, dz in (("Sam", "/Game/Characters/Sam/Basic/SamManson", "/Game/Characters/Sam/Basic/Animations/Neutral_Idle", -1720.0, 7.7),
                                 ("Tucker", "/Game/Characters/Tucker/TuckerFoley/TuckerFoley1", "/Game/Characters/Tucker/TuckerFoley/Animations/Idle", -1995.0, 9.3)):
    b = S.person(label, mesh, 0.012); pos = (10240.0, y, LAB_Z + dz); f = cine.look(pos, (10640.0, -1852.0, 0))[0] + MESH_YAW
    S.transform(b, [(0.0, *pos, f, 0), (T, *pos, f, 0)], scale=0.012); S.anim(b, idle, 0.0, T)
MOUTH = (10640.0, -1852.0, -150.0); head_in = (STAND[0], STAND[1], IN_Z + 125.0)
shots = [S.shot("Cam 1 Walk In", (10130.0, -1990.0, -190.0), (10560.0, -1852.0, -190.0), 0.0, T_IN, 26.0, pos2=(10240.0, -1960.0, -190.0)),
         S.shot("Cam 2 Inside", (10900.0, -1790.0, IN_Z + 140.0), head_in, T_IN, T_PRESS - 0.3, 24.0, pos2=(10870.0, -1800.0, IN_Z + 140.0)),
         S.shot("Cam 3 Switch", (STAND[0] + 150.0, STAND[1] + 95.0, sw.z + 25.0), (sw.x, sw.y, sw.z), T_PRESS - 0.3, T_SHUT, 35.0),
         S.shot("Cam 4 Lab Wide", (9980.0, -1650.0, -170.0), MOUTH, T_SHUT, T_BLACK + 0.9, 24.0, pos2=(10110.0, -1710.0, -180.0)),
         S.shot("Cam 5 On The Floor", (10190.0, -1700.0, -265.0), (out[0], out[1], LAB_Z + 35.0), T_BLACK + 0.9, T_UPSTART + 1.2, 32.0),
         S.shot("Cam 6 Gets Up", (10170.0, -1930.0, -215.0), (out[0], out[1], LAB_Z + 110.0), T_UPSTART + 1.2, T, 35.0)]
S.cuts(shots)
S.fade([(0.0, 0.0), (T_BLACK - 0.9, 0.0), (T_BLACK - 0.1, 1.0), (T_BLACK + 1.0, 1.0), (T_BLACK + 2.0, 0.0), (T, 0.0)])
S.save()

# ---------------- LS_M2_After: the three in a circle ----------------
# lines: Tucker 0-2.9, Sam 2.9-7.35, Danny 7.35-9.85, Danny 9.85-12.55, Sam 12.55-17.5, Tucker 17.5-22.3
T2 = 22.8
A = Scene("LS_M2_After", T2)
CEN, RAD = (10290.0, -1852.0), 118.0
spots = {"Danny": 0.0, "Sam": 125.0, "Tucker": 235.0}
pos = {k: (CEN[0] + RAD * math.cos(math.radians(a)), CEN[1] + RAD * math.sin(math.radians(a))) for k, a in spots.items()}
cast = {"Danny": ("/Game/Characters/danny/DannyPhantom/DannyPhantom", 0.7212, PH + "Idle", 7.0), "Sam": ("/Game/Characters/Sam/Basic/SamManson", 0.012, "/Game/Characters/Sam/Basic/Animations/Neutral_Idle", 7.7),
        "Tucker": ("/Game/Characters/Tucker/TuckerFoley/TuckerFoley1", 0.012, "/Game/Characters/Tucker/TuckerFoley/Animations/Idle", 9.3)}
for k, (mesh, sc, idle, dz) in cast.items():
    b = A.person(k, mesh, sc); f = cine.look((*pos[k], 0), (*CEN, 0))[0] + MESH_YAW
    A.transform(b, [(0.0, *pos[k], LAB_Z + dz, f, 0), (T2, *pos[k], LAB_Z + dz, f, 0)], scale=sc); A.anim(b, idle, 0.0, T2)
HEAD = LAB_Z + 150.0
def single(name, who, t0, t1, side=1.0):
    """Over the circle from the far side, looking at one of them."""
    px, py = pos[who]; vx, vy = px - CEN[0], py - CEN[1]; n = math.hypot(vx, vy)
    cam = (CEN[0] - vx / n * 190.0 - vy / n * 70.0 * side, CEN[1] - vy / n * 190.0 + vx / n * 70.0 * side, HEAD + 8.0)
    return A.shot(name, cam, (px, py, HEAD - 12.0), t0, t1, 45.0)
wide_a = A.shot("Cam Wide", (9990.0, -1700.0, LAB_Z + 185.0), (CEN[0], CEN[1], LAB_Z + 110.0), 0.0, 2.9, 30.0, pos2=(10020.0, -1715.0, LAB_Z + 180.0))
wide_b = A.shot("Cam Wide 2", (10080.0, -2060.0, LAB_Z + 175.0), (CEN[0], CEN[1], LAB_Z + 110.0), 12.55, 17.5, 30.0)
A.cuts([wide_a, single("Cam Sam", "Sam", 2.9, 7.35), single("Cam Danny", "Danny", 7.35, 12.55, -1.0), wide_b, single("Cam Tucker", "Tucker", 17.5, T2)])
A.save()

# ---------------- relays: nothing happens on the interact itself ----------------
for label, delay in (("M2 Relay Switch", T_GREEN), ("M2 Relay Portal", T_SHUT), ("M2 Relay Doors", T_OPEN)):
    acts[label].modify(); acts[label].set_editor_property("delay", delay)
    print(label, "fires", delay, "s after the scene starts")

# ---------------- "step into the portal" replaces "press the switch" as the thing the player does ----------------
sp = acts["M2 Switch"]; sp.modify(); sp.set_actor_location(unreal.Vector(10560.0, -1852.0, -225.0), False, False)
i = sp.get_components_by_class(unreal.DPInteractableComponent)[0]
i.set_editor_property("prompt_text", unreal.Text("Go inside and turn it on")); i.set_editor_property("interact_radius", 260.0)

# ---------------- the jumpsuit: a locker with the suit hanging in it ----------------
for a in list(eas.get_all_level_actors()):
    if str(a.get_folder_path()) == "Missions/M2/Jumpsuit Locker": eas.destroy_actor(a)
def box(label, x0, x1, y0, y1, z0, z1, mat):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), unreal.Rotator(0, 0, 0))
    c = a.static_mesh_component; c.set_static_mesh(eal.load_asset("/Engine/BasicShapes/Cube")); c.set_material(0, eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + mat))
    a.set_actor_scale3d(unreal.Vector(abs(x1 - x0) / 100.0, abs(y1 - y0) / 100.0, abs(z1 - z0) / 100.0)); a.set_actor_label(label); a.set_folder_path("Missions/M2/Jumpsuit Locker")
    return a
h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(10350, -2250, -200), unreal.Vector(11250, -2250, -200), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)
WX = h.to_tuple()[4].x if h else 10626.0          # the wall it stands against
Y0, Y1, Z0, Z1, DEEP = -2310.0, -2190.0, LAB_Z, LAB_Z + 215.0, 62.0
box("Suit Locker Back", WX - 6, WX - 1, Y0, Y1, Z0, Z1, "Metal"); box("Suit Locker Left", WX - DEEP, WX - 1, Y0, Y0 + 5, Z0, Z1, "Metal"); box("Suit Locker Right", WX - DEEP, WX - 1, Y1 - 5, Y1, Z0, Z1, "Metal")
box("Suit Locker Top", WX - DEEP, WX - 1, Y0, Y1, Z1 - 5, Z1, "Metal"); box("Suit Locker Base", WX - DEEP, WX - 1, Y0, Y1, Z0, Z0 + 8, "Metal"); box("Suit Locker Rail", WX - 34, WX - 30, Y0, Y1, Z1 - 22, Z1 - 18, "Trim")
jp = acts["M2 Jumpsuit"]; jp.modify(); jp.set_actor_location(unreal.Vector(WX - 32.0, (Y0 + Y1) / 2, LAB_Z + 105.0), False, False)
prop = jp.get_editor_property("prop")
prop.set_static_mesh(eal.load_asset("/Engine/BasicShapes/Cube")); prop.set_material(0, eal.load_asset("/Game/Materials/Placeholder/MI_PH_White"))
prop.set_editor_property("relative_location", unreal.Vector(0, 0, -5)); prop.set_editor_property("relative_scale3d", unreal.Vector(0.14, 0.62, 1.55))       # the suit on its hanger (stand-in)
jp.set_editor_property("hide_prop_when_used", True); jp.set_editor_property("only_during_missions", ["M2"])
ji = jp.get_components_by_class(unreal.DPInteractableComponent)[0]; ji.set_editor_property("interact_radius", 200.0)
print("jumpsuit locker against the wall at x %.0f; suit at (%.0f, %.0f, %.0f)" % (WX, WX - 32, (Y0 + Y1) / 2, LAB_Z + 105))

# ---------------- mission data ----------------
P = "/Game/Missions/Act1/DA_M2_ThePortal"
bk = "/Game/_Backups/M2Portal/DA_M2_ThePortal"
if not eal.does_asset_exist(bk): print("M2 backup:", bool(eal.duplicate_asset(P, bk)), eal.save_asset(bk, only_if_is_dirty=False))
da = eal.load_asset(P); objs = list(da.get_editor_property("objectives"))
for o in objs:
    tag = str(o.get_editor_property("target_tag"))
    if tag == "M2_Jumpsuit": o.set_editor_property("text", unreal.Text("Take the jumpsuit from the locker"))
    if tag == "M2_Switch":
        o.set_editor_property("text", unreal.Text("Go inside the portal and turn it on")); o.set_editor_property("dialogue_on_start", "None")
    if tag == "M2_Transform":
        o.set_editor_property("cutscene", S.seq); o.set_editor_property("dialogue_on_start", "M2_Inside"); o.set_editor_property("dialogue_delay", T_IN - 1.2)
    if tag == "M2_After":
        o.set_editor_property("type", unreal.DPObjectiveType.CUTSCENE); o.set_editor_property("cutscene", A.seq)
        o.set_editor_property("dialogue_on_start", "M2_After"); o.set_editor_property("teleport_player_to", "M2_AfterTransform")
da.set_editor_property("objectives", objs)
print("M2 saved:", eal.save_asset(P, only_if_is_dirty=False))
for n, o in enumerate(eal.load_asset(P).get_editor_property("objectives")):
    g = o.get_editor_property
    print("M2", n, "|", g("text"), "|", str(g("type")).split(".")[-1].split(":")[0], "|", g("target_tag"), "| start:", g("dialogue_on_start"), "| delay:", g("dialogue_delay"), "| cs:", g("cutscene").get_asset_name() if hasattr(g("cutscene"), "get_asset_name") else "", "| call:", g("call_on_player_on_complete"))
print("map saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))
