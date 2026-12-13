"""Shared helpers for building cutscenes (Level Sequences) from scripts. Used by make_m2_goodbye.py and make_m3_wake.py.
Character meshes face +Y, so a raw mesh actor's yaw = facing - 90 (MESH_YAW)."""
import math, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
FPS = 30
MESH_YAW = -90.0
AWAY = (0.0, 0.0, -20000.0)      # where things wait while they are off screen
SENSOR_H, SENSOR_W = 13.365, 23.76   # the cine camera's default film back, mm

def look(frm, to):
    d = [to[i] - frm[i] for i in range(3)]
    return math.degrees(math.atan2(d[1], d[0])), math.degrees(math.atan2(d[2], math.hypot(d[0], d[1])))

def world():
    return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()

def blocked(a, b):
    """Name of whatever is between two points, or None if the line is clear."""
    h = unreal.SystemLibrary.line_trace_single(world(), unreal.Vector(*a), unreal.Vector(*b), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)
    if not h: return None
    t = h.to_tuple()
    return "%s at (%.0f, %.0f, %.0f)" % (t[9].get_actor_label() if t[9] else "?", t[4].x, t[4].y, t[4].z)

class Scene:
    def __init__(self, name, length, folder="/Game/Cinematics/Act1"):
        self.path, self.T = folder + "/" + name, length
        seq = eal.load_asset(self.path) if eal.does_asset_exist(self.path) else None
        if seq:      # reuse the asset: deleting a sequence that is still loaded fails
            for b in list(seq.get_bindings()): b.remove()
            for t in list(seq.get_tracks()): seq.remove_track(t)
        else:
            seq = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.LevelSequence, unreal.LevelSequenceFactoryNew())
        seq.set_display_rate(unreal.FrameRate(FPS, 1)); seq.set_playback_start_seconds(0.0); seq.set_playback_end_seconds(length)
        self.seq = seq
        self.scales = {}       # person scale by binding name: a transform track must carry it, or the track's default scale of 1 wins

    def F(self, t): return unreal.FrameNumber(int(round(t * FPS)))

    def transform(self, binding, keys, scale=None):
        """keys: [(t, x, y, z, yaw, pitch)]"""
        sec = binding.add_track(unreal.MovieScene3DTransformTrack).add_section(); sec.set_range_seconds(0.0, self.T)
        ch = sec.get_all_channels()
        for t, x, y, z, yaw, pitch in keys:
            for i, v in enumerate((x, y, z, 0.0, pitch, yaw)):
                ch[i].add_key(self.F(t), v, 0.0, unreal.MovieSceneTimeUnit.DISPLAY_RATE, unreal.MovieSceneKeyInterpolation.LINEAR)
        if scale is None: scale = self.scales.get(str(binding.get_display_name()))
        if scale is not None:
            sc = scale if isinstance(scale, (tuple, list)) else (scale, scale, scale)
            for i in (6, 7, 8): ch[i].set_default(sc[i - 6])

    def spawn_track(self, binding):
        if not any(isinstance(t, unreal.MovieSceneSpawnTrack) for t in binding.get_tracks()):
            s = binding.add_track(unreal.MovieSceneSpawnTrack).add_section(); s.set_range_seconds(0.0, self.T); s.get_all_channels()[0].set_default(True)

    def anim(self, binding, path, t0, t1, start_at=None, reverse=False):
        """start_at: seconds into the animation to begin from (the trimmed clip then loops)."""
        tr = next((t for t in binding.get_tracks() if isinstance(t, unreal.MovieSceneSkeletalAnimationTrack)), None) or binding.add_track(unreal.MovieSceneSkeletalAnimationTrack)
        sec = tr.add_section(); sec.set_range_seconds(t0, t1)
        p = sec.get_editor_property("params"); p.set_editor_property("animation", eal.load_asset(path))
        if start_at:
            try:
                res = self.seq.get_tick_resolution()
                p.set_editor_property("start_frame_offset", unreal.FrameNumber(int(start_at * res.numerator / res.denominator)))
            except Exception as e:
                print("start offset skipped:", e)
        if reverse: p.set_editor_property("reverse", True)
        sec.set_editor_property("params", p)
        return sec

    def binding_id(self, b):
        last = None
        for fn in (lambda: self.seq.get_portable_binding_id(self.seq, b), lambda: self.seq.get_binding_id(b),
                   lambda: unreal.MovieSceneSequenceExtensions.get_portable_binding_id(self.seq, self.seq, b)):
            try: return fn()
            except Exception as e: last = e
        raise last

    def camera(self, label, keys, focal):
        b = self.seq.add_spawnable_from_class(unreal.CineCameraActor); b.set_display_name(label)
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
        self.spawn_track(b); self.transform(b, keys)
        return b

    def shot(self, label, pos, target, t0, t1, focal, pos2=None, min_view=170.0):
        """A camera looking at a target, optionally drifting to pos2. Reports anything in the way.
        The lens is widened if needed so at least min_view cm of height is in frame at the target (about waist to above
        the head for a person); the default film back is 13.365 mm tall, so a long lens up close only sees a face."""
        d = min(math.dist(pos, target), math.dist(pos2 or pos, target))
        focal = max(12.0, min(focal, d * SENSOR_H / max(min_view, 1.0)))
        hit = blocked(pos, target)
        if hit: print("  CHECK %s: view from %s to %s passes through %s" % (label, tuple(round(v) for v in pos), tuple(round(v) for v in target), hit))
        p2 = pos2 or pos
        return self.camera(label, [(t0, *pos, *look(pos, target)), (t1, *p2, *look(p2, target))], focal), t0, t1

    def cuts(self, shots):
        cut = self.seq.add_track(unreal.MovieSceneCameraCutTrack)
        for cam, t0, t1 in shots:
            s = cut.add_section(); s.set_range_seconds(t0, t1); s.set_camera_binding_id(self.binding_id(cam))
        return len(shots)

    def person(self, label, mesh_path, scale):
        tmp = eas.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
        tmp.skeletal_mesh_component.set_skeletal_mesh_asset(eal.load_asset(mesh_path)); tmp.set_actor_scale3d(unreal.Vector(scale, scale, scale))
        b = self.seq.add_spawnable_from_instance(tmp); eas.destroy_actor(tmp)
        b.set_display_name(label); self.spawn_track(b); self.scales[label] = scale
        return b

    def prop(self, label, shape, material_path):
        tmp = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
        c = tmp.static_mesh_component
        c.set_static_mesh(eal.load_asset("/Engine/BasicShapes/" + shape)); c.set_material(0, eal.load_asset(material_path))
        c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION); c.set_mobility(unreal.ComponentMobility.MOVABLE)
        b = self.seq.add_spawnable_from_instance(tmp); eas.destroy_actor(tmp)
        b.set_display_name(label); self.spawn_track(b)
        return b

    def fade(self, keys):
        """keys: [(t, amount)] where 1 is black and 0 is clear."""
        sec = self.seq.add_track(unreal.MovieSceneFadeTrack).add_section(); sec.set_range_seconds(0.0, self.T)
        ch = sec.get_all_channels()[0]
        for t, v in keys:
            ch.add_key(self.F(t), float(v), 0.0, unreal.MovieSceneTimeUnit.DISPLAY_RATE, unreal.MovieSceneKeyInterpolation.LINEAR)

    def save(self):
        ok = eal.save_asset(self.path, only_if_is_dirty=False)
        print("sequence saved:", ok, self.path, "length", self.T, "bindings:", [str(b.get_display_name()) for b in self.seq.get_bindings()])
