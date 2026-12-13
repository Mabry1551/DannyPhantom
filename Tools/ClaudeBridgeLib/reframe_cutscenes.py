"""Reframes the script-made cutscenes (/Game/Cinematics, names starting LS_M) so heads are not cut off and shots are
not too close. For each camera key it finds the character(s) the camera was aimed at, works out their real head height
(mesh bounds x scale, not a guessed constant), re-aims at the middle of "waist to just above the head" and widens the
lens until that band (and, for two-shots, everyone's width) fits. If even a wide lens cannot fit, the camera is pulled
never moved, only re-aimed (the lens goes as wide as 12 mm). Cameras aimed at props, not people, are left alone.
Safe to run again (it only ever widens and re-aims)."""
import math, unreal
eal = unreal.EditorAssetLibrary
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
U = unreal.MovieSceneTimeUnit.DISPLAY_RATE
MIN_FOCAL, WIDEST_PULL = 16.0, 14.0

def chans(binding):
    tr = next((t for t in binding.get_tracks() if isinstance(t, unreal.MovieScene3DTransformTrack)), None)
    if not tr or not tr.get_sections(): return None
    return tr.get_sections()[0].get_all_channels()

def keyed(ch):
    return [(k.get_time(U).frame_number.value + k.get_time(U).sub_frame, k) for k in ch.get_keys()]

def value_at(ch, frame, default=0.0):
    ks = keyed(ch)
    if not ks: return ch.get_default() if ch.has_default() else default
    ks.sort(key=lambda x: x[0])
    if frame <= ks[0][0]: return ks[0][1].get_value()
    for (f0, k0), (f1, k1) in zip(ks, ks[1:]):
        if f0 <= frame <= f1:
            a = 0.0 if f1 == f0 else (frame - f0) / (f1 - f0)
            return k0.get_value() + (k1.get_value() - k0.get_value()) * a
    return ks[-1][1].get_value()

def height_of(tmpl, ch):
    comp = tmpl.skeletal_mesh_component; sk = comp.get_skeletal_mesh_asset() if comp else None
    if not sk: return None
    b = sk.get_bounds(); top = b.origin.z + b.box_extent.z
    sc = tmpl.get_actor_scale3d().z
    if ch and len(ch) > 8 and ch[8].has_default() and not ch[8].get_keys(): sc = ch[8].get_default()
    return max(top * sc, 30.0)

def blocked_to(a, b):
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(*a), unreal.Vector(*b), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)
    return h.to_tuple()[4] if h else None

report = []
for path in sorted(eal.list_assets("/Game/Cinematics", recursive=True)):
    name = path.split("/")[-1].split(".")[0]
    if not name.startswith("LS_M"): continue
    seq = eal.load_asset(path.split(".")[0])
    if not isinstance(seq, unreal.LevelSequence): continue
    people, cams = [], []
    # first: a person's transform track must carry the person's real size; a track made without one forces size 1,
    # which made Danny about 40% too tall (heads out of frame) and some characters giants
    scale_fixed = 0
    for b in seq.get_bindings():
        try: tmpl = b.get_object_template()
        except Exception: tmpl = None
        if not isinstance(tmpl, unreal.SkeletalMeshActor): continue
        ch = chans(b); want_s = tmpl.skeletal_mesh_component.get_editor_property("relative_scale3d")
        if not ch or len(ch) < 9: continue
        for i, v in ((6, want_s.x), (7, want_s.y), (8, want_s.z)):
            if not ch[i].get_keys() and (not ch[i].has_default() or abs(ch[i].get_default() - v) > 1e-4): ch[i].set_default(v); scale_fixed += 1
    if scale_fixed: print(name, "person sizes fixed in", scale_fixed // 3, "tracks")
    for b in seq.get_bindings():
        try: tmpl = b.get_object_template()
        except Exception: tmpl = None
        if not tmpl: continue
        ch = chans(b)
        if isinstance(tmpl, unreal.CineCameraActor) and ch: cams.append((b, tmpl, ch))
        elif isinstance(tmpl, unreal.SkeletalMeshActor) and ch:
            h = height_of(tmpl, ch)
            if h: people.append((str(b.get_display_name()), h, ch))
    changed = 0
    for b, tmpl, ch in cams:
        cc = None
        for get in (lambda: tmpl.get_cine_camera_component(), lambda: tmpl.get_component_by_class(unreal.CineCameraComponent), lambda: tmpl.get_editor_property("camera_component")):
            try: cc = get()
            except Exception: cc = None
            if cc: break
        if not cc: continue
        fb = cc.get_editor_property("filmback"); SW, SH = fb.get_editor_property("sensor_width"), fb.get_editor_property("sensor_height")
        focal0 = cc.get_editor_property("current_focal_length"); new_focal = focal0
        frames = sorted(set(f for f, _ in keyed(ch[0])))
        edits = []
        for f in frames:
            P = [value_at(ch[i], f) for i in range(3)]; pitch, yaw = value_at(ch[4], f), value_at(ch[5], f)
            F = (math.cos(math.radians(pitch)) * math.cos(math.radians(yaw)), math.cos(math.radians(pitch)) * math.sin(math.radians(yaw)), math.sin(math.radians(pitch)))
            half_h = math.atan(SW / (2 * focal0))
            seen = []
            for nm, H, pc in people:
                L = [value_at(pc[i], f) for i in range(3)]
                if L[2] < -10000: continue                         # waiting off screen
                best_ang, d = None, None
                for frac in (0.3, 0.5, 0.7, 0.85, 1.0):             # anywhere from the hips to the top of the head
                    pt = (L[0], L[1], L[2] + frac * H); v = [pt[i] - P[i] for i in range(3)]; dd = math.sqrt(sum(x * x for x in v))
                    if dd < 1: continue
                    a_ = math.acos(max(-1.0, min(1.0, sum(v[i] * F[i] for i in range(3)) / dd)))
                    if best_ang is None or a_ < best_ang: best_ang, d = a_, dd
                if best_ang is None or d > 8000: continue
                seen.append((best_ang, d, nm, H, L))
            if not seen: continue
            seen.sort()
            ang0, d0, nm0, H0, L0 = seen[0]
            if ang0 > min(math.radians(14), 0.85 * half_h + math.radians(4)): continue      # aimed at a prop or a view, not a person
            group = [s for s in seen if s[0] <= half_h * 1.05 and s[1] <= d0 * 1.6]
            tops = [s[4][2] + s[3] for s in group]
            band_top = max(tops) + 0.14 * H0
            band_bot = (min(tops) - 0.62 * H0) if len(group) == 1 else (min(tops) - 0.72 * H0)
            cx = sum(s[4][0] for s in group) / len(group); cy = sum(s[4][1] for s in group) / len(group); tz = (band_top + band_bot) / 2
            T = (cx, cy, tz); d = math.dist(P, T)
            V = band_top - band_bot
            right = (-math.sin(math.radians(yaw)), math.cos(math.radians(yaw)))
            offs = [(s[4][0] - cx) * right[0] + (s[4][1] - cy) * right[1] for s in group]
            W = (max(offs) - min(offs)) + 0.55 * H0
            want = min(d * SH / (V * 1.12), d * SW / (W * 1.2))
            # very close cameras just get a very wide lens (12 mm sees about 1.7 m of height at 1.5 m); no moving cameras, so none end up inside a wall
            new_focal = min(new_focal, max(12.0, want))
            dx, dy, dz = T[0] - P[0], T[1] - P[1], T[2] - P[2]
            edits.append((f, P, math.degrees(math.atan2(dy, dx)), math.degrees(math.atan2(dz, math.hypot(dx, dy))), nm0))
        if not edits: continue
        for f, P, nyaw, npitch, nm in edits:
            for i, v in ((0, P[0]), (1, P[1]), (2, P[2]), (4, npitch), (5, nyaw)):
                for kf, k in keyed(ch[i]):
                    if abs(kf - f) < 0.01: k.set_value(v)
        if new_focal < focal0 - 0.01: cc.set_editor_property("current_focal_length", new_focal)
        changed += 1
        report.append("  %s / %s: on %s, lens %.0f -> %.0f mm" % (name, b.get_display_name(), edits[0][4], focal0, new_focal))
    if changed or scale_fixed: print(name, "cameras reframed:", changed, "saved:", eal.save_asset(path.split(".")[0], only_if_is_dirty=False))
    else: print(name, "no camera aimed at a person (left alone)")
print("\n".join(report))
