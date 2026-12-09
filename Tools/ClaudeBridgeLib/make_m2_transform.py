"""Builds /Game/Cinematics/Act1/LS_M2_Transform (blockout): Danny at the switch inside the portal, the portal seen
from the lab while it switches on and its doors open (the M2 Relay Doors actor opens them 4.5 s in), a push in on the
portal mouth, then Danny outside it in his ghost form with Sam and Tucker."""
import math, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert w.get_name() == "FentonWorks", w.get_name()
LAB_Z, IN_Z, FPS = -317.0, -270.0, 30
PATH, FOLDER, NAME = "/Game/Cinematics/Act1/LS_M2_Transform", "/Game/Cinematics/Act1", "LS_M2_Transform"
T0, T1, T2, T3, T_END = 0.0, 4.0, 9.0, 12.0, 16.0

def look(frm, to):
    d = [to[i] - frm[i] for i in range(3)]
    return math.degrees(math.atan2(d[1], d[0])), math.degrees(math.atan2(d[2], math.hypot(d[0], d[1])))

seq = eal.load_asset(PATH) if eal.does_asset_exist(PATH) else None
if seq:      # reuse the asset: deleting a sequence that is still loaded fails
    for b in list(seq.get_bindings()):
        b.remove()
    for t in list(seq.get_tracks()):
        seq.remove_track(t)
else:
    seq = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, unreal.LevelSequence, unreal.LevelSequenceFactoryNew())
seq.set_display_rate(unreal.FrameRate(FPS, 1)); seq.set_playback_start_seconds(0.0); seq.set_playback_end_seconds(T_END)
def F(t): return unreal.FrameNumber(int(round(t * FPS)))

def transform_track(binding, keys, scale=None):
    tr = binding.add_track(unreal.MovieScene3DTransformTrack); sec = tr.add_section(); sec.set_range_seconds(0.0, T_END)
    ch = sec.get_all_channels()
    for t, x, y, z, yaw, pitch in keys:
        for i, v in enumerate((x, y, z, 0.0, pitch, yaw)):
            ch[i].add_key(F(t), v, 0.0, unreal.MovieSceneTimeUnit.DISPLAY_RATE, unreal.MovieSceneKeyInterpolation.LINEAR)
    if scale is not None:
        for i in (6, 7, 8): ch[i].set_default(scale)

def ensure_spawn_track(binding):
    if not any(isinstance(t, unreal.MovieSceneSpawnTrack) for t in binding.get_tracks()):
        s = binding.add_track(unreal.MovieSceneSpawnTrack).add_section(); s.set_range_seconds(0.0, T_END); s.get_all_channels()[0].set_default(True)

def anim(binding, path, t0, t1):
    tr = next((t for t in binding.get_tracks() if isinstance(t, unreal.MovieSceneSkeletalAnimationTrack)), None) or binding.add_track(unreal.MovieSceneSkeletalAnimationTrack)
    sec = tr.add_section(); sec.set_range_seconds(t0, t1)
    p = sec.get_editor_property("params"); p.set_editor_property("animation", eal.load_asset(path)); sec.set_editor_property("params", p)

def binding_id(b):
    for fn in (lambda: seq.get_portable_binding_id(seq, b), lambda: seq.get_binding_id(b)):
        try: return fn()
        except Exception as e: last = e
    raise last

def camera(label, keys, focal):
    b = seq.add_spawnable_from_class(unreal.CineCameraActor); b.set_display_name(label)
    try:
        cc = b.get_object_template().get_cine_camera_component()
        cc.set_editor_property("current_focal_length", focal)
        fs = unreal.CameraFocusSettings(); fs.set_editor_property("focus_method", unreal.CameraFocusMethod.DISABLE); cc.set_editor_property("focus_settings", fs)
    except Exception as e:
        print("camera settings skipped:", e)
    ensure_spawn_track(b); transform_track(b, keys); return b

def person(label, mesh, scale, keys, idle):
    tmp = eas.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    tmp.skeletal_mesh_component.set_skeletal_mesh_asset(eal.load_asset(mesh)); tmp.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    b = seq.add_spawnable_from_instance(tmp); eas.destroy_actor(tmp)
    b.set_display_name(label); ensure_spawn_track(b); transform_track(b, keys, scale=scale); anim(b, idle, 0.0, T_END); return b

MY = -90.0   # character meshes face +Y
PHANTOM_SCALE = 0.7212   # same mesh component as Fenton on the player, so the same scale
SWITCH = (10658.0, -1973.0, -133.0); MOUTH = (10640.0, -1852.0, -150.0)
# shot 1: inside the portal, Danny reaching for the switch
p = (10880.0, -1790.0, -150.0); q = (10840.0, -1800.0, -150.0)
c1 = camera("Cam 1 Inside", [(T0, *p, *look(p, (10690.0, -1940.0, -160.0))), (T1, *q, *look(q, (10690.0, -1940.0, -160.0)))], 22.0)
# shot 2: the portal from the lab as it switches on
p = (9950.0, -1650.0, -170.0); q = (10120.0, -1720.0, -180.0)
c2 = camera("Cam 2 Lab Wide", [(T1, *p, *look(p, MOUTH)), (T2, *q, *look(q, MOUTH))], 24.0)
# shot 3: low push in on the portal mouth
p = (10330.0, -1852.0, -270.0); q = (10480.0, -1852.0, -250.0)
c3 = camera("Cam 3 Push In", [(T2, *p, *look(p, (10720.0, -1852.0, -150.0))), (T3, *q, *look(q, (10720.0, -1852.0, -150.0)))], 28.0)
# shot 4: Danny outside the portal, friends beside him
p = (10130.0, -1930.0, -200.0)
c4 = camera("Cam 4 After", [(T3, *p, *look(p, (10420.0, -1852.0, -190.0))), (T_END, *p, *look(p, (10420.0, -1852.0, -190.0)))], 35.0)
cut = seq.add_track(unreal.MovieSceneCameraCutTrack)
for cam, a, b in ((c1, T0, T1), (c2, T1, T2), (c3, T2, T3), (c4, T3, T_END)):
    s = cut.add_section(); s.set_range_seconds(a, b); s.set_camera_binding_id(binding_id(cam))

inside = (10720.0, -1900.0, IN_Z + 7.0); face_sw = math.degrees(math.atan2(SWITCH[1] - inside[1], SWITCH[0] - inside[0])) + MY
out = (10420.0, -1852.0, LAB_Z + 7.0)
# Danny goes in as Fenton and comes out as Phantom: two copies, each parked far below the floor while the other is on screen
AWAY = (10420.0, -1852.0, -6000.0)
person("Danny (Fenton)", "/Game/Characters/danny/DannyFenton/DannyFenton1", 0.7212,
       [(T0, *inside, face_sw, 0), (T3 - 1.0 / FPS, *inside, face_sw, 0), (T3, *AWAY, 180 + MY, 0), (T_END, *AWAY, 180 + MY, 0)],
       "/Game/Characters/danny/DannyFenton/Animations/Breathing_Idle")
person("Danny (Phantom)", "/Game/Characters/danny/DannyPhantom/DannyPhantom", PHANTOM_SCALE,
       [(T0, *AWAY, 180 + MY, 0), (T3 - 1.0 / FPS, *AWAY, 180 + MY, 0), (T3, *out, 180 + MY, 0), (T_END, *out, 180 + MY, 0)],
       "/Game/Characters/danny/DannyPhantom/Animations/Idle")
for label, mesh, idle, y, dz in (("Sam", "/Game/Characters/Sam/Basic/SamManson", "/Game/Characters/Sam/Basic/Animations/Neutral_Idle", -1730.0, 7.7),
                                 ("Tucker", "/Game/Characters/Tucker/TuckerFoley/TuckerFoley1", "/Game/Characters/Tucker/TuckerFoley/Animations/Idle", -1990.0, 9.3)):
    pos = (10300.0, y, LAB_Z + dz); f = math.degrees(math.atan2(MOUTH[1] - y, MOUTH[0] - 10300.0)) + MY
    person(label, mesh, 0.012, [(T0, *pos, f, 0), (T_END, *pos, f, 0)], idle)
eal.save_asset(PATH, only_if_is_dirty=False)
print("sequence saved:", PATH, [str(b.get_display_name()) for b in seq.get_bindings()], "cuts", len(cut.get_sections()))
