"""Places walking routes for townspeople along both sides of every road in the open world.
Roads are the landscape splines; each run of road between junctions becomes two DPCitizenPath actors (one per side).
Stand-in people: the engine's tutorial mannequin. Run again to rebuild (it removes the routes it made before).
Tune OFFSET_IN (how far inside the road edge people walk) and SPACING (road length per person)."""
import math, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
WP = unreal.WorldPartitionBlueprintLibrary
MAP = "/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap"
OFFSET_IN, SPACING, STEP, FOLDER = 120.0, 4000.0, 700.0, "Citizens/Routes"
if les.is_in_play_in_editor():
    raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if w.get_name() != "OpenWorldMap":
    les.load_level(MAP)
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
descs = WP.get_actor_descs()
WP.load_actors([d.guid for d in descs if d.native_class and d.native_class.get_name() in ("LandscapeSplineActor", "DPCitizenPath")])
old = [a for a in eas.get_all_level_actors() if isinstance(a, unreal.DPCitizenPath)]
for a in old:
    eas.destroy_actor(a)
print("removed old routes:", len(old))

# ---- read the roads and join segments into runs between junctions ----
segs = []
for line in unreal.DPWorldTools.get_landscape_spline_segments():
    a, b, hw, pts = line.split("|")
    segs.append((a, b, float(hw), [tuple(float(v) for v in p.split(",")) for p in pts.split(";")]))
deg = {}
for a, b, _, _ in segs:
    deg[a] = deg.get(a, 0) + 1; deg[b] = deg.get(b, 0) + 1
used, runs = set(), []
def extend(node, first):
    pts, hw, cur, i = [], 0.0, node, first
    while True:
        used.add(i)
        a, b, h, p = segs[i]
        p = p if a == cur else p[::-1]
        pts += p if not pts else p[1:]
        hw = max(hw, h)
        cur = b if a == cur else a
        nxt = [j for j, s in enumerate(segs) if j not in used and cur in (s[0], s[1])]
        if deg[cur] != 2 or not nxt:
            return pts, hw
        i = nxt[0]
for n in [n for n in deg if deg[n] != 2]:
    for i, s in enumerate(segs):
        if i not in used and n in (s[0], s[1]):
            runs.append(extend(n, i))
for i, s in enumerate(segs):          # closed rings with no junction
    if i not in used:
        runs.append(extend(s[0], i))
print("road segments:", len(segs), " runs:", len(runs))

def resample(pts, step):
    out, carry = [pts[0]], 0.0
    for p, q in zip(pts, pts[1:]):
        d = math.dist(p[:2], q[:2])
        if d < 1: continue
        t = step - carry
        while t < d:
            f = t / d
            out.append(tuple(p[k] + (q[k] - p[k]) * f for k in range(3)))
            t += step
        carry = (carry + d) % step
    if math.dist(out[-1][:2], pts[-1][:2]) > step * 0.4: out.append(pts[-1])
    else: out[-1] = pts[-1]
    return out

def offset(pts, off):
    out = []
    for i, p in enumerate(pts):
        a, b = pts[max(i - 1, 0)], pts[min(i + 1, len(pts) - 1)]
        dx, dy = b[0] - a[0], b[1] - a[1]
        n = math.hypot(dx, dy) or 1.0
        out.append((p[0] - dy / n * off, p[1] + dx / n * off, p[2] + 30.0))
    return out

mesh = unreal.load_object(None, "/Engine/Tutorial/SubEditors/TutorialAssets/Character/TutorialTPP.TutorialTPP")
walk = unreal.load_object(None, "/Engine/Tutorial/SubEditors/TutorialAssets/Character/Tutorial_Walk_Fwd.Tutorial_Walk_Fwd")
idle = unreal.load_object(None, "/Engine/Tutorial/SubEditors/TutorialAssets/Character/Tutorial_Idle.Tutorial_Idle")
print("stand-in:", mesh, walk, idle)
made, people = 0, 0
for r, (center, hw) in enumerate(runs):
    center = resample(center, STEP)
    length = sum(math.dist(p[:2], q[:2]) for p, q in zip(center, center[1:]))
    if length < 800: continue
    for side, sgn in (("A", 1.0), ("B", -1.0)):
        pts = offset(center, sgn * (hw - OFFSET_IN))[1:-1] if len(center) > 4 else offset(center, sgn * (hw - OFFSET_IN))   # stay out of the junctions
        if len(pts) < 2: continue
        a = eas.spawn_actor_from_class(unreal.DPCitizenPath, unreal.Vector(*pts[0]), unreal.Rotator(0, 0, 0))
        a.set_actor_label("Citizen Route %02d%s" % (r + 1, side)); a.set_folder_path(FOLDER)
        sp = a.get_editor_property("spline")
        sp.clear_spline_points(False)
        for p in pts:
            sp.add_spline_point(unreal.Vector(*p), unreal.SplineCoordinateSpace.WORLD, False)
        sp.update_spline()
        n = max(1, int(round(length / SPACING / 2.0 + (0.5 if side == "A" else 0.0))))
        a.set_editor_property("citizen_count", n)
        a.set_editor_property("meshes", [mesh]); a.set_editor_property("walk_animation", walk); a.set_editor_property("idle_animation", idle)
        a.set_editor_property("mesh_yaw", -90.0); a.set_editor_property("mesh_scale", 1.0)
        made += 1; people += n
print("routes placed:", made, " townspeople:", people)
dirty = [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()] + [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()]
print("dirty packages:", len(dirty), [d for d in dirty if "ExternalActors" not in d][:10])
