"""Builds /Game/Cinematics/Act1/LS_M1_Intro: two exterior shots of Casper High, then Danny, Sam and Tucker
walking up the main hall to Danny's locker while M1_Friends plays (started 9 s in by the mission)."""
import math, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert w.get_name() == "Casper_High", w.get_name()
FZ, FPS = -174.45, 30
PATH, FOLDER, NAME = "/Game/Cinematics/Act1/LS_M1_Intro", "/Game/Cinematics/Act1", "LS_M1_Intro"
T_EXT1, T_EXT2, T_WALK0, T_WALK1, T_END = 0.0, 5.0, 9.0, 33.0, 41.0
Y0, Y1 = -3700.0, -1100.0             # trio walks from the lobby to Danny's locker
LANES = {"Sam": 525.0, "Danny": 600.0, "Tucker": 675.0}   # Danny in the middle

def trio_y(t):
    if t <= T_WALK0: return Y0
    if t >= T_WALK1: return Y1
    return Y0 + (Y1 - Y0) * (t - T_WALK0) / (T_WALK1 - T_WALK0)

def look(frm, to):
    d = [to[i] - frm[i] for i in range(3)]
    yaw = math.degrees(math.atan2(d[1], d[0]))
    pitch = math.degrees(math.atan2(d[2], math.hypot(d[0], d[1])))
    return yaw, pitch

if eal.does_asset_exist(PATH):
    eal.delete_asset(PATH)
seq = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, unreal.LevelSequence, unreal.LevelSequenceFactoryNew())
seq.set_display_rate(unreal.FrameRate(FPS, 1))
seq.set_playback_start_seconds(0.0)
seq.set_playback_end_seconds(T_END)

def F(t): return unreal.FrameNumber(int(round(t * FPS)))

def transform_track(binding, keys, scale=None):
    """keys: [(t, x, y, z, yaw, pitch)] in world cm / degrees."""
    tr = binding.add_track(unreal.MovieScene3DTransformTrack)
    sec = tr.add_section()
    sec.set_range_seconds(0.0, T_END)
    ch = sec.get_all_channels()
    for t, x, y, z, yaw, pitch in keys:
        for i, v in enumerate((x, y, z, 0.0, pitch, yaw)):
            ch[i].add_key(F(t), v, 0.0, unreal.MovieSceneTimeUnit.DISPLAY_RATE, unreal.MovieSceneKeyInterpolation.LINEAR)
    if scale is not None:
        for i in (6, 7, 8):
            ch[i].set_default(scale)
    return sec

def ensure_spawn_track(binding):
    if not any(isinstance(t, unreal.MovieSceneSpawnTrack) for t in binding.get_tracks()):
        st = binding.add_track(unreal.MovieSceneSpawnTrack)
        s = st.add_section(); s.set_range_seconds(0.0, T_END)
        s.get_all_channels()[0].set_default(True)

def anim(binding, path, t0, t1):
    tr = next((t for t in binding.get_tracks() if isinstance(t, unreal.MovieSceneSkeletalAnimationTrack)), None) or binding.add_track(unreal.MovieSceneSkeletalAnimationTrack)
    sec = tr.add_section()
    sec.set_range_seconds(t0, t1)
    p = sec.get_editor_property("params")
    p.set_editor_property("animation", eal.load_asset(path))
    sec.set_editor_property("params", p)

def binding_id(b):
    for fn in (lambda: seq.get_portable_binding_id(seq, b), lambda: seq.get_binding_id(b),
               lambda: unreal.MovieSceneSequenceExtensions.get_portable_binding_id(seq, seq, b)):
        try:
            return fn()
        except Exception as e:
            last = e
    raise last

cams = []
def camera(label, keys, focal):
    b = seq.add_spawnable_from_class(unreal.CineCameraActor)
    b.set_display_name(label)
    tmpl = b.get_object_template()
    cc = None
    for get in (lambda: tmpl.get_cine_camera_component(), lambda: tmpl.get_component_by_class(unreal.CineCameraComponent),
                lambda: tmpl.get_editor_property("camera_component")):
        try:
            cc = get()
        except Exception:
            cc = None
        if cc:
            break
    if not cc:
        print("no camera component on template", tmpl)
        ensure_spawn_track(b); transform_track(b, keys); cams.append(b); return b
    cc.set_editor_property("current_focal_length", focal)
    try:
        fs = unreal.CameraFocusSettings()
        fs.set_editor_property("focus_method", unreal.CameraFocusMethod.DISABLE)
        cc.set_editor_property("focus_settings", fs)
    except Exception as e:
        print("focus setting skipped:", e)
    ensure_spawn_track(b)
    transform_track(b, keys)
    cams.append(b)
    return b

# ---- shot 1: wide establishing shot from across the street, slow push in ----
tgt = (600.0, -4000.0, FZ + 480.0)
a, b_ = (600.0, -10600.0, FZ + 420.0), (600.0, -9400.0, FZ + 380.0)
c1 = camera("Cam 1 Establishing", [(T_EXT1, *a, *look(a, tgt)), (T_EXT2, *b_, *look(b_, tgt))], 24.0)
# ---- shot 2: low angle up at the sign and portico, sliding left ----
tgt2 = (600.0, -4000.0, FZ + 650.0)
a, b_ = (2900.0, -5450.0, FZ + 110.0), (2200.0, -5350.0, FZ + 110.0)
c2 = camera("Cam 2 Front Doors", [(T_EXT2, *a, *look(a, tgt2)), (T_WALK0, *b_, *look(b_, tgt2))], 20.0)
# ---- shot 3: in front of the trio, backing up the hall ----
T_MID = 21.0
k = []
for t in (T_WALK0, T_MID):
    pos = (600.0, trio_y(t) + 520.0, FZ + 165.0)
    k.append((t, *pos, *look(pos, (600.0, trio_y(t), FZ + 140.0))))
c3 = camera("Cam 3 Hall Front", k, 30.0)
# ---- shot 4: behind and to the left, following ----
k = []
for t in (T_MID, T_WALK1):
    pos = (330.0, trio_y(t) - 420.0, FZ + 175.0)
    k.append((t, *pos, *look(pos, (600.0, trio_y(t) + 150.0, FZ + 140.0))))
c4 = camera("Cam 4 Hall Follow", k, 30.0)
# ---- shot 5: standing at Danny's locker ----
pos = (420.0, -560.0, FZ + 150.0)
c5 = camera("Cam 5 Locker", [(T_WALK1, *pos, *look(pos, (600.0, -1110.0, FZ + 135.0))), (T_END, *pos, *look(pos, (600.0, -1110.0, FZ + 135.0)))], 32.0)

cut = seq.add_track(unreal.MovieSceneCameraCutTrack)
for cam, t0, t1 in ((c1, T_EXT1, T_EXT2), (c2, T_EXT2, T_WALK0), (c3, T_WALK0, T_MID), (c4, T_MID, T_WALK1), (c5, T_WALK1, T_END)):
    s = cut.add_section(); s.set_range_seconds(t0, t1)
    s.set_camera_binding_id(binding_id(cam))

# ---- Danny: a spawned copy of his mesh (the player is hidden during the cutscene) ----
tmp = eas.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
tmp.skeletal_mesh_component.set_skeletal_mesh_asset(eal.load_asset("/Game/Characters/danny/DannyFenton/DannyFenton1"))
tmp.set_actor_scale3d(unreal.Vector(0.7212, 0.7212, 0.7212))
danny = seq.add_spawnable_from_instance(tmp)
eas.destroy_actor(tmp)
danny.set_display_name("Danny")
ensure_spawn_track(danny)
MESH_YAW = -90.0   # the character meshes face +Y, so actor yaw = facing - 90
x, z = LANES["Danny"], FZ + 7.0
transform_track(danny, [(0.0, x, Y0, z, 90 + MESH_YAW, 0), (T_WALK0, x, Y0, z, 90 + MESH_YAW, 0), (T_WALK1, x, Y1, z, 90 + MESH_YAW, 0),
                        (T_END, x, Y1, z, 90 + MESH_YAW, 0)], scale=0.7212)
anim(danny, "/Game/Characters/danny/DannyFenton/Animations/Walking", T_WALK0, T_WALK1)
anim(danny, "/Game/Characters/danny/DannyFenton/Animations/Breathing_Idle", T_WALK1, T_END)

# ---- Sam and Tucker: the M1 story characters themselves (they end where the level has them) ----
actors = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
for name, label, walk, idle, end_yaw in (("Sam", "M1 Sam", "/Game/Characters/Sam/Basic/Animations/Walking", "/Game/Characters/Sam/Basic/Animations/Neutral_Idle", 60.0),
                                         ("Tucker", "M1 Tucker", "/Game/Characters/Tucker/TuckerFoley/Animations/Walking_While_Texting", "/Game/Characters/Tucker/TuckerFoley/Animations/Texting_While_Standing", 120.0)):
    b = seq.add_possessable(actors[label])
    x, z = LANES[name], FZ + 92.0
    transform_track(b, [(0.0, x, Y0, z, 90, 0), (T_WALK0, x, Y0, z, 90, 0), (T_WALK1, x, Y1, z, 90, 0),
                        (T_WALK1 + 1.0, x, Y1, z, end_yaw, 0), (T_END, x, Y1, z, end_yaw, 0)])
    anim(b, walk, T_WALK0, T_WALK1)
    anim(b, idle, T_WALK1, T_END)

eal.save_asset(PATH, only_if_is_dirty=False)
print("sequence saved:", PATH, " bindings:", [b.get_display_name() for b in seq.get_bindings()])
print("camera cuts:", len(cut.get_sections()))
