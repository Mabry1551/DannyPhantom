"""Scatters the five stand-in tree kinds over the town: off the roads, clear of buildings and mission pieces, not in
the park (it has its own). Open world. Safe to run again (it replaces only its own trees, folder Trees/Town)."""
import math, random, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
WP = unreal.WorldPartitionBlueprintLibrary
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(); assert w.get_name() == "OpenWorldMap", w.get_name()
F = "Trees/Town"; COUNT = 380; SPACING = 1000.0
descs = list(WP.get_actor_descs())
WP.load_actors([d.guid for d in descs if d.native_class and d.native_class.get_name() in ("LandscapeStreamingProxy", "Landscape", "LandscapeSplineActor")] + [d.guid for d in descs if str(d.label).startswith("Town Tree")])
for a in list(eas.get_all_level_actors()):
    if str(a.get_folder_path()) == F: eas.destroy_actor(a)
# keep-out boxes: everything that is not ground, roads or this script's trees
boxes = []
for d in descs:
    cn = d.native_class.get_name() if d.native_class else ""
    if cn.startswith("Landscape") or "HLOD" in cn or str(d.label).startswith("Town Tree"): continue
    b = d.bounds
    if (b.max.x - b.min.x) > 30000 or (b.max.y - b.min.y) > 30000: continue      # sky, fog, whole-map volumes
    boxes.append((b.min.x - 450, b.min.y - 450, b.max.x + 450, b.max.y + 450))
boxes.append((-39500 - 3600, -46600, -39500 + 3600, -39900))                      # the park
roads = []
for line in unreal.DPWorldTools.get_landscape_spline_segments():
    a, b, hw, pts = line.split("|"); p = [tuple(float(v) for v in q.split(",")) for q in pts.split(";")]
    for i in range(len(p) - 1): roads.append((p[i][0], p[i][1], p[i + 1][0], p[i + 1][1], float(hw) + 550.0))
def near_road(x, y):
    for ax, ay, bx, by, r in roads:
        if min(ax, bx) - r > x or max(ax, bx) + r < x or min(ay, by) - r > y or max(ay, by) + r < y: continue
        dx, dy = bx - ax, by - ay; L = dx * dx + dy * dy
        t = 0.0 if L == 0 else max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / L))
        if math.hypot(x - ax - dx * t, y - ay - dy * t) < r: return True
    return False
def ground(x, y):
    h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, 20000), unreal.Vector(x, y, -20000), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)
    t = h.to_tuple() if h else None
    if not t or not t[9] or "Landscape" not in t[9].get_class().get_name(): return None
    return t[4].z if t[7].z > 0.93 else None                     # not on steep ground
KINDS = [("Round", 0.33), ("Bushy", 0.24), ("Pine", 0.22), ("Tall", 0.21)]
mesh = {k: eal.load_asset("/Game/Environment/Trees/SM_Tree_" + k) for k, _ in KINDS}
foot = {k: mesh[k].get_bounds().box_extent.z - mesh[k].get_bounds().origin.z for k in mesh}
rnd = random.Random(58); placed = []; tries = 0; made = {k: 0 for k in mesh}
while len(placed) < COUNT and tries < 40000:
    tries += 1
    x, y = rnd.uniform(-77000, -8200), rnd.uniform(-65400, 3500)
    if any(b[0] < x < b[2] and b[1] < y < b[3] for b in boxes) or near_road(x, y): continue
    if any(abs(x - px) < SPACING and abs(y - py) < SPACING and math.hypot(x - px, y - py) < SPACING for px, py in placed): continue
    z = ground(x, y)
    if z is None: continue
    r = rnd.random(); k = KINDS[-1][0]
    for name, share in KINDS:
        if r < share: k = name; break
        r -= share
    # small groves: the neighbours of a pine are mostly pines
    s = rnd.uniform(0.8, 1.35)
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, z + foot[k] * s - 6.0), unreal.Rotator(0, 0, rnd.uniform(0, 360)))
    a.static_mesh_component.set_static_mesh(mesh[k]); a.set_actor_scale3d(unreal.Vector(s, s, s * rnd.uniform(0.92, 1.12)))
    a.set_actor_label("Town Tree " + k); a.set_folder_path(F); placed.append((x, y)); made[k] += 1
print("trees placed:", len(placed), made, "tries:", tries)
print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
