"""Builds /Game/Cinematics/Act1/LS_M1_Paulina: the trio walks up the main hall, Danny stops and stares at Paulina
at her locker, she looks straight past him, Sam walks on. Dialogue scene M1_Crush plays over it (0.5 s in).
Line lengths (1.5 s + 0.055 s per letter, 2.5 s minimum) set the cut times below.
The real Sam and Tucker (followers) are hidden for the cutscene and copies are spawned, so the follow AI cannot fight the animation."""
import math, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert w.get_name() == "Casper_High", w.get_name()
FZ, FPS = -174.45, 30
PATH, FOLDER, NAME = "/Game/Cinematics/Act1/LS_M1_Paulina", "/Game/Cinematics/Act1", "LS_M1_Paulina"
# line starts: Tucker 0.5, Danny 5.6, Paulina 8.1, Sam 11.7, Danny 14.4, Sam 17.5, end 21.2
T_STOP, T_HEY, T_PAULINA, T_SAM, T_DANNY2, T_SAM2, T_END = 4.6, 5.6, 8.1, 11.7, 14.4, 17.5, 21.5
Y_START, Y_STOP = -880.0, -470.0
PAULINA = (850.0, -300.0)
MESH_YAW = -90.0   # raw character meshes face +Y, so actor yaw = facing - 90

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
    """keys: [(t, x, y, z, yaw, pitch)]"""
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
    for fn in (lambda: seq.get_portable_binding_id(seq, b), lambda: seq.get_binding_id(b),
               lambda: unreal.MovieSceneSequenceExtensions.get_portable_binding_id(seq, seq, b)):
        try:
            return fn()
        except Exception as e:
            last = e
    raise last

def camera(label, keys, focal):
    b = seq.add_spawnable_from_class(unreal.CineCameraActor); b.set_display_name(label)
    tmpl = b.get_object_template(); cc = None
    for get in (lambda: tmpl.get_cine_camera_component(), lambda: tmpl.get_component_by_class(unreal.CineCameraComponent),
                lambda: tmpl.get_editor_property("camera_component")):
        try: cc = get()
        except Exception: cc = None
        if cc: break
    if cc:
        cc.set_editor_property("current_focal_length", focal)
        try:
            fs = unreal.CameraFocusSettings(); fs.set_editor_property("focus_method", unreal.CameraFocusMethod.DISABLE)
            cc.set_editor_property("focus_settings", fs)
        except Exception as e:
            print("focus setting skipped:", e)
    else:
        print("no camera component on template", tmpl)
    ensure_spawn_track(b); transform_track(b, keys)
    return b

def char_copy(label, mesh_path, scale):
    tmp = eas.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    tmp.skeletal_mesh_component.set_skeletal_mesh_asset(eal.load_asset(mesh_path))
    tmp.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    b = seq.add_spawnable_from_instance(tmp); eas.destroy_actor(tmp)
    b.set_display_name(label); ensure_spawn_track(b)
    return b

def walk_y(t):   # the trio's walk up the hall
    return Y_START + (Y_STOP - Y_START) * min(max(t / T_STOP, 0.0), 1.0)

# ---- cameras ----
k = []
for t in (0.0, T_STOP, T_HEY):
    pos = (380.0, walk_y(t) - 380.0, FZ + 175.0)
    k.append((t, *pos, *look(pos, (700.0, walk_y(t) + 250.0, FZ + 130.0))))
c1 = camera("Cam 1 Follow", k, 30.0)
pos, tgt = (790.0, -200.0, FZ + 152.0), (600.0, Y_STOP, FZ + 148.0)
p2 = (770.0, -230.0, FZ + 152.0)          # slow push in on Danny
c2 = camera("Cam 2 Danny Stares", [(T_HEY, *pos, *look(pos, tgt)), (T_PAULINA, *p2, *look(p2, tgt))], 50.0)
pos, tgt = (560.0, -420.0, FZ + 150.0), (PAULINA[0], PAULINA[1], FZ + 140.0)
c3 = camera("Cam 3 Paulina", [(T_PAULINA, *pos, *look(pos, tgt)), (T_SAM, *pos, *look(pos, tgt))], 50.0)
pos, tgt = (420.0, -20.0, FZ + 165.0), (600.0, -450.0, FZ + 115.0)
c4 = camera("Cam 4 Wide", [(T_SAM, *pos, *look(pos, tgt)), (T_END, *pos, *look(pos, tgt))], 32.0)
cut = seq.add_track(unreal.MovieSceneCameraCutTrack)
for cam, t0, t1 in ((c1, 0.0, T_HEY), (c2, T_HEY, T_PAULINA), (c3, T_PAULINA, T_SAM), (c4, T_SAM, T_END)):
    s = cut.add_section(); s.set_range_seconds(t0, t1); s.set_camera_binding_id(binding_id(cam))

# ---- Danny: stops and turns to face Paulina, then turns back up the hall ----
face = math.degrees(math.atan2(PAULINA[1] - Y_STOP, PAULINA[0] - 600.0))
danny = char_copy("Danny", "/Game/Characters/danny/DannyFenton/DannyFenton1", 0.7212)
z = FZ + 7.0
transform_track(danny, [(0.0, 600, Y_START, z, 90 + MESH_YAW, 0), (T_STOP, 600, Y_STOP, z, 90 + MESH_YAW, 0), (T_STOP + 0.8, 600, Y_STOP, z, face + MESH_YAW, 0),
                        (T_DANNY2, 600, Y_STOP, z, face + MESH_YAW, 0), (T_DANNY2 + 0.8, 600, Y_STOP, z, 80 + MESH_YAW, 0), (T_END, 600, Y_STOP, z, 80 + MESH_YAW, 0)], scale=0.7212)
anim(danny, "/Game/Characters/danny/DannyFenton/Animations/Walking", 0.0, T_STOP)
anim(danny, "/Game/Characters/danny/DannyFenton/Animations/Breathing_Idle", T_STOP, T_END)

# ---- Sam: stops beside Danny, then walks on, stops and looks back ----
sam = char_copy("Sam", "/Game/Characters/Sam/Basic/SamManson", 0.012)
z, Y_ON = FZ + 8.0, -200.0
transform_track(sam, [(0.0, 525, Y_START, z, 90 + MESH_YAW, 0), (T_STOP, 525, Y_STOP, z, 90 + MESH_YAW, 0), (T_SAM, 525, Y_STOP, z, 90 + MESH_YAW, 0),
                      (T_DANNY2, 525, Y_ON, z, 90 + MESH_YAW, 0), (T_SAM2 - 0.8, 525, Y_ON, z, 90 + MESH_YAW, 0), (T_SAM2, 525, Y_ON, z, -75 + MESH_YAW, 0),
                      (T_END, 525, Y_ON, z, -75 + MESH_YAW, 0)], scale=0.012)
anim(sam, "/Game/Characters/Sam/Basic/Animations/Walking", 0.0, T_STOP)
anim(sam, "/Game/Characters/Sam/Basic/Animations/Neutral_Idle", T_STOP, T_SAM)
anim(sam, "/Game/Characters/Sam/Basic/Animations/Walking", T_SAM, T_DANNY2)
anim(sam, "/Game/Characters/Sam/Basic/Animations/Neutral_Idle", T_DANNY2, T_END)

# ---- Tucker: stops a step behind, texting ----
tucker = char_copy("Tucker", "/Game/Characters/Tucker/TuckerFoley/TuckerFoley1", 0.012)
z, T_TSTOP, Y_T = FZ + 9.0, 3.6, -560.0
transform_track(tucker, [(0.0, 675, Y_START, z, 90 + MESH_YAW, 0), (T_TSTOP, 675, Y_T, z, 90 + MESH_YAW, 0), (T_TSTOP + 0.8, 675, Y_T, z, 70 + MESH_YAW, 0),
                         (T_END, 675, Y_T, z, 70 + MESH_YAW, 0)], scale=0.012)
anim(tucker, "/Game/Characters/Tucker/TuckerFoley/Animations/Walking_While_Texting", 0.0, T_TSTOP)
anim(tucker, "/Game/Characters/Tucker/TuckerFoley/Animations/Texting_While_Standing", T_TSTOP, T_END)

# ---- hide the real Sam and Tucker while the copies act ----
actors = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
for label in ("M1 Sam", "M1 Tucker"):
    b = seq.add_possessable(actors[label])
    s = b.add_track(unreal.MovieSceneVisibilityTrack).add_section(); s.set_range_seconds(0.0, T_END)
    s.get_all_channels()[0].set_default(False)

eal.save_asset(PATH, only_if_is_dirty=False)
print("sequence saved:", PATH, " bindings:", [b.get_display_name() for b in seq.get_bindings()])
print("camera cuts:", len(cut.get_sections()), " length:", T_END)
