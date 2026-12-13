"""The town's roads, rebuilt as a regular grid that keeps the general shape of the old layout and passes every house.
Makes, in the open world: road surfaces (DPRoad), junctions with lights or stop signs (DPJunction), driving lanes with
their connections (DPTrafficLane: the reusable road data), parked cars, the townspeople's pavement routes, both bus
stops at the new kerb with their arrival points, and Sam and Tucker's walk to the bus.
Only this script's own things are replaced (folder Roads, the old Traffic folder, old Citizen Routes, trees of mine that
stand in a road). Houses, buildings and the landscape are not touched. Edit STREETS and run again to change the layout.
Set DRY = True (builtins.DP_ROADS_DRY) to only check the ground and what is in the way."""
import math, json, builtins, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
DRY = bool(getattr(builtins, "DP_ROADS_DRY", False))
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if w.get_name() != "OpenWorldMap":
    assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
    les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap"); w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
P, W = 600.0, 300.0            # centre line to kerb (a lane and a parking strip), pavement width
OUT = P + W
LANE = 280.0                   # lane centre, right of the centre line
STOP = OUT + 280.0             # where a lane ends / begins, measured from the middle of the junction
# name: (axis, const, a, b, oneway)   'x' = runs along X at y=const; a one-way street is driven from a to b
STREETS = {
 "Main St":         ("x", -31000, -65400, -16600, False),
 "Maple St":        ("x", -35650, -53000, -24200, False),
 "North St":        ("x", -54000, -53000, -24200, False),
 "Casper Rd":       ("x", -58900, -40000, -18200, False),
 "Elm St":          ("x", -22300, -45900, -27600, False),
 "South St":        ("x", -12600, -45900, -38000, False),
 "Oak St":          ("x", -22725, -74400, -53000, False),
 "Pine St":         ("x", -18560, -68200, -53000, False),
 "Column Ave East": ("y", -61750, -31000, -56200, False),
 "Column Ave West": ("y", -65400, -31000, -54600, False),
 "West Ave":        ("y", -53000, -54000, -18560, False),
 "Fenton Ave":      ("y", -45900, -31000, -9600, False),
 "Hill Ave":        ("y", -38000, -22300, -12600, False),
 "Park Ave":        ("y", -32200, -58900, -35650, False),
 "East Ave":        ("y", -24200, -58900, -31000, False),
}
# The town sits in a flat basin with hills all round: every street above stays on the flat. Junctions with traffic lights:
LIGHTS = {(-53000, -31000), (-45900, -31000), (-24200, -31000), (-53000, -35650), (-24200, -35650), (-32200, -54000), (-24200, -54000), (-45900, -22300), (-24200, -58900)}
BUS_STOPS = {"WP_ToCasperHigh": -44300.0, "WP_ToBeach": -46000.0}      # both on the east pavement of East Ave, at these y
BUS_X = -24200.0
def pt(s, t): return (t, s[1]) if s[0] == "x" else (s[1], t)
def build():
    nodes = {}
    def node(p):
        p = (round(p[0]), round(p[1])); nodes.setdefault(p, []); return p
    cuts = {n: {s[2], s[3]} for n, s in STREETS.items()}; names = list(STREETS)
    for i, a in enumerate(names):
        for b in names[i + 1:]:
            sa, sb = STREETS[a], STREETS[b]
            if sa[0] == sb[0]: continue
            hx, hy = (sa, sb) if sa[0] == "x" else (sb, sa); x, y = hy[1], hx[1]
            if min(hx[2], hx[3]) - 1 <= x <= max(hx[2], hx[3]) + 1 and min(hy[2], hy[3]) - 1 <= y <= max(hy[2], hy[3]) + 1:
                cuts[a].add(x if sa[0] == "x" else y); cuts[b].add(x if sb[0] == "x" else y)
    segs = []
    for n, s in STREETS.items():
        ts = sorted(cuts[n], reverse=s[2] > s[3])
        for t0, t1 in zip(ts, ts[1:]):
            a, b = node(pt(s, t0)), node(pt(s, t1)); k = len(segs)
            segs.append({"street": n, "a": a, "b": b, "oneway": s[4]}); nodes[a].append(k); nodes[b].append(k)
    return segs, nodes
segs, nodes = build()
def dist_to_net(x, y):
    best = 1e9
    for ax, c, a, b, ow in STREETS.values():
        lo, hi = min(a, b), max(a, b)
        dx, dy = (max(lo - x, 0, x - hi), abs(y - c)) if ax == "x" else (abs(x - c), max(lo - y, 0, y - hi))
        best = min(best, math.hypot(dx, dy))
    return best

WP = unreal.WorldPartitionBlueprintLibrary
descs = list(WP.get_actor_descs())
WP.load_actors([d.guid for d in descs if (d.native_class and d.native_class.get_name() in ("LandscapeStreamingProxy", "Landscape", "DPCitizenPath", "DPBusStop", "DPLevelDoor", "DPScriptedWalk", "PlayerStart", "DPTrafficLane", "DPTrafficCar", "DPRoad", "DPJunction"))
                or str(d.label).startswith("Town Tree") or dist_to_net((d.bounds.min.x + d.bounds.max.x) / 2, (d.bounds.min.y + d.bounds.max.y) / 2) < 6000 and (d.bounds.max.x - d.bounds.min.x) < 30000])
MINE = ("Town Tree", "Citizen Route", "Traffic Lane", "Parked Car", "Road - ", "Junction - ", "Lane - ", "M5 Walk", "WL ")
last_z = [0.0]
def ground(x, y):
    h = unreal.SystemLibrary.line_trace_multi(w, unreal.Vector(x, y, 20000), unreal.Vector(x, y, -20000), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
    for hit in h or []:
        t = hit.to_tuple()
        if t[9] and "Landscape" in t[9].get_class().get_name(): last_z[0] = t[4].z; return t[4].z
    return last_z[0]
# ---------------------------------------------------------------- what is the ground like, and is anything in the way
zs = []; blocked = {}
for k, s in enumerate(segs):
    (ax, ay), (bx, by) = s["a"], s["b"]; L = math.dist(s["a"], s["b"]); n = max(1, int(L / 800))
    for i in range(n + 1):
        x, y = ax + (bx - ax) * i / n, ay + (by - ay) * i / n; z = ground(x, y); zs.append(z)
        for a in unreal.SystemLibrary.box_overlap_actors(w, unreal.Vector(x, y, z + 220), unreal.Vector(OUT, OUT, 150), [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY2], None, []) or []:
            l = a.get_actor_label()
            if "Landscape" in a.get_class().get_name() or l.startswith(MINE): continue
            blocked.setdefault(s["street"], set()).add(l)
print("ground along the new roads: lowest %.0f, highest %.0f, samples %d" % (min(zs), max(zs), len(zs)))
print("in the way:", {k: sorted(v)[:8] for k, v in blocked.items()} or "nothing")
if DRY: raise SystemExit

# ---------------------------------------------------------------- clear my own earlier work
acts_all = list(eas.get_all_level_actors())
old_routes = sorted((a for a in acts_all if isinstance(a, unreal.DPCitizenPath) and a.get_actor_label().startswith("Citizen Route")), key=lambda a: a.get_actor_label())
tmpl = old_routes[0] if old_routes else None
old_people = sum(a.get_editor_property("citizen_count") for a in old_routes)
tz = 20.0
if tmpl:
    p0 = tmpl.get_editor_property("spline").get_location_at_spline_point(0, unreal.SplineCoordinateSpace.WORLD); tz = p0.z - ground(p0.x, p0.y)
gone = {"trees": 0, "old": 0}
for a in acts_all:
    l = a.get_actor_label(); f = str(a.get_folder_path()); loc = a.get_actor_location()
    if f.startswith("Roads") or f.startswith("Traffic"): eas.destroy_actor(a); gone["old"] += 1
    elif l.startswith("Town Tree") and (dist_to_net(loc.x, loc.y) < OUT + 350 or (abs(loc.x - (BUS_X + 1100)) < 700 and -47200 < loc.y < -43300)): eas.destroy_actor(a); gone["trees"] += 1
print("cleared: %d old road/traffic pieces, %d of my trees that stood in a road" % (gone["old"], gone["trees"]))

# ---------------------------------------------------------------- lamp material for the traffic lights
MP = "/Game/Materials/Roads/M_RoadLamp"
if not eal.does_asset_exist(MP):
    mel = unreal.MaterialEditingLibrary
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_RoadLamp", "/Game/Materials/Roads", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    col = mel.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -500, 0); col.set_editor_property("parameter_name", "Colour"); col.set_editor_property("default_value", unreal.LinearColor(0.05, 0.05, 0.05, 1))
    amt = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -500, 250); amt.set_editor_property("parameter_name", "Strength"); amt.set_editor_property("default_value", 1.0)
    mul = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -250, 100)
    mel.connect_material_expressions(col, "", mul, "A"); mel.connect_material_expressions(amt, "", mul, "B"); mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m); print("lamp material made:", eal.save_asset(MP, only_if_is_dirty=False))

def spline_set(sp, pts3):
    sp.clear_spline_points(False)
    for p in pts3: sp.add_spline_point(unreal.Vector(*p), unreal.SplineCoordinateSpace.WORLD, False)
    for i in range(len(pts3)): sp.set_spline_point_type(i, unreal.SplinePointType.LINEAR, False)
    sp.update_spline()
def line(a, b, lift, step=400.0):
    L = math.dist(a, b); n = max(1, int(round(L / step)))
    return [(a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n, ground(a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n) + lift) for i in range(n + 1)]
def unit(a, b):
    L = math.dist(a, b); return ((b[0] - a[0]) / L, (b[1] - a[1]) / L)
def right(d): return (-d[1], d[0])
def always_loaded(a):
    try: a.set_editor_property("is_spatially_loaded", False)
    except Exception: pass

# ---------------------------------------------------------------- junctions
J = {}
for i, (p, ks) in enumerate(nodes.items()):
    j = eas.spawn_actor_from_class(unreal.DPJunction, unreal.Vector(p[0], p[1], ground(*p)), unreal.Rotator(0, 0, 0))
    kind = "dead end" if len(ks) == 1 else "bend" if len(ks) == 2 else "T" if len(ks) == 3 else "crossroads"
    control = unreal.DPJunctionControl.LIGHTS if p in LIGHTS else unreal.DPJunctionControl.STOP_SIGNS if len(ks) >= 3 else unreal.DPJunctionControl.FREE
    names = sorted({segs[k]["street"] for k in ks})
    j.set_actor_label("Junction - %s (%s)" % (" / ".join(names), kind)); j.set_folder_path("Roads/Junctions"); always_loaded(j)
    j.set_editor_property("control", control); j.set_editor_property("carriage_half", P); j.set_editor_property("pavement_width", W)
    arms = []
    for k in ks:
        s = segs[k]; other = s["b"] if s["a"] == p else s["a"]; d = unit(p, other); arms.append(unreal.Vector(d[0], d[1], 0))
    j.set_editor_property("arm_directions", arms); J[p] = j
# ---------------------------------------------------------------- road surfaces and lanes
lanes_from = {p: [] for p in nodes}      # node -> [(segment index, lane actor)] that start there
lanes_to = {p: [] for p in nodes}
n_roads = 0; n_lanes = 0; seg_count = {}
for k, s in enumerate(segs):
    a, b = s["a"], s["b"]; d = unit(a, b); seg_count[s["street"]] = seg_count.get(s["street"], 0) + 1; tag = "%s %d" % (s["street"], seg_count[s["street"]])
    ra, rb = (a[0] + d[0] * OUT, a[1] + d[1] * OUT), (b[0] - d[0] * OUT, b[1] - d[1] * OUT)
    r = eas.spawn_actor_from_class(unreal.DPRoad, unreal.Vector(ra[0], ra[1], ground(*ra)), unreal.Rotator(0, 0, 0)); r.set_actor_label("Road - " + tag); r.set_folder_path("Roads/Streets")
    r.set_editor_property("carriage_half", P); r.set_editor_property("pavement_width", W); r.set_editor_property("centre_line", not s["oneway"])
    spline_set(r.get_editor_property("spline"), line(ra, rb, 0.0)); r.rebuild(); n_roads += 1
    for way, (p0, p1) in (("F", (a, b)),) + ((("R", (b, a)),) if not s["oneway"] else ()):
        dd = unit(p0, p1); rr = right(dd); off = 0.0 if s["oneway"] else LANE
        la = (p0[0] + dd[0] * STOP + rr[0] * off, p0[1] + dd[1] * STOP + rr[1] * off); lb = (p1[0] - dd[0] * STOP + rr[0] * off, p1[1] - dd[1] * STOP + rr[1] * off)
        ln = eas.spawn_actor_from_class(unreal.DPTrafficLane, unreal.Vector(la[0], la[1], ground(*la)), unreal.Rotator(0, 0, 0)); ln.set_actor_label("Lane - %s %s" % (tag, way)); ln.set_folder_path("Roads/Lanes"); always_loaded(ln)
        spline_set(ln.get_editor_property("spline"), line(la, lb, 4.0))
        ln.set_editor_property("speed_limit", 850.0 if s["street"].startswith("Main") else 750.0); ln.set_editor_property("street", s["street"]); ln.set_editor_property("one_way", s["oneway"]); ln.set_editor_property("end_junction", J[p1])
        lanes_from[p0].append((k, ln)); lanes_to[p1].append((k, ln)); n_lanes += 1
for p in nodes:
    for k, ln in lanes_to[p]:
        ways = [o for ko, o in lanes_from[p] if ko != k] or [o for ko, o in lanes_from[p] if ko == k]      # a dead end turns round
        ln.set_editor_property("next", ways)
    J[p].set_editor_property("incoming", [ln for k, ln in lanes_to[p]]); J[p].rebuild()
kinds = {}
for p, ks in nodes.items():
    c = "lights" if p in LIGHTS else "stop signs" if len(ks) >= 3 else ("bend" if len(ks) == 2 else "dead end"); kinds[c] = kinds.get(c, 0) + 1
print("streets: %d (%d stretches, %.1f km), lanes: %d, junctions: %d %s" % (len(STREETS), n_roads, sum(math.dist(s["a"], s["b"]) for s in segs) / 100000.0, n_lanes, len(nodes), kinds))

# ---------------------------------------------------------------- bus stops at the new kerb, and where Danny arrives
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
stops = {}
for a in eas.get_all_level_actors():
    if isinstance(a, unreal.DPBusStop):
        tag = next((t for t in BUS_STOPS if t in [str(x) for x in a.tags]), None)
        if not tag: continue
        y = BUS_STOPS[tag]; x = BUS_X + (P - 160.0) + 420.0        # the bus stands in the parking strip; the sign is 4.2 m to its right, on the pavement
        a.modify(); a.set_actor_location(unreal.Vector(x, y, ground(x, y) + 18.0 - 23.0), False, False); a.set_actor_rotation(unreal.Rotator(0, 0, -90.0), False)
        a.set_editor_property("bus_stop_offset", unreal.Vector(0, -420, -4 + 9)); stops[tag] = (x, y)
        try: a.get_editor_property("bus_root").set_editor_property("relative_location", unreal.Vector(0, -420, 5))
        except Exception as e: print("bus root not moved:", e)
for a in eas.get_all_level_actors():
    if isinstance(a, unreal.PlayerStart):
        tag = str(a.get_editor_property("player_start_tag")); want = {"Spawn_3": "WP_ToCasperHigh", "Spawn_Beach": "WP_ToBeach"}.get(tag)
        if want and want in stops and a.get_actor_location().x > -60000:
            x, y = stops[want][0] + 170.0, stops[want][1] + 260.0
            a.modify(); a.set_actor_location(unreal.Vector(x, y, ground(x, y) + 100.0), False, False); a.set_actor_rotation(unreal.Rotator(0, 0, 180.0), False)
print("bus stops now at:", {k: (int(v[0]), int(v[1])) for k, v in stops.items()})

# ---------------------------------------------------------------- parked cars along the kerbs
n_parked = 0
for k, s in enumerate(segs):
    if s["oneway"] or s["street"] in ("Main St", "East Ave"): continue
    a, b = s["a"], s["b"]; L = math.dist(a, b); d = unit(a, b)
    for j_, fr in enumerate((0.32, 0.68)):
        if L < 9000 and j_: continue
        side = 1.0 if (k + j_) % 2 == 0 else -1.0; dd = (d[0] * side, d[1] * side); rr = right(dd)
        x, y = a[0] + (b[0] - a[0]) * fr + rr[0] * (P - 115.0), a[1] + (b[1] - a[1]) * fr + rr[1] * (P - 115.0)
        c = eas.spawn_actor_from_class(unreal.DPTrafficCar, unreal.Vector(x, y, ground(x, y) + 4.0), unreal.Rotator(0, 0, math.degrees(math.atan2(dd[1], dd[0]))))
        c.set_editor_property("parked", True); c.set_editor_property("paint", n_parked % 6); n_parked += 1; c.set_actor_label("Parked Car %d" % n_parked); c.set_folder_path("Roads/Parked")
print("parked cars:", n_parked)

# ---------------------------------------------------------------- townspeople's pavement routes, one each side of every street
n_routes = 0; total_len = sum(abs(s[3] - s[2]) for s in STREETS.values()) * 2.0; people = max(old_people, 60); placed = 0
if tmpl:
    for i, (name, s) in enumerate(STREETS.items(), 1):
        a, b = pt(s, s[2]), pt(s, s[3]); d = unit(a, b); L = math.dist(a, b)
        for side, letter in ((1.0, "A"), (-1.0, "B")):
            rr = right(d); off = (P + W * 0.5) * side
            pa, pb = (a[0] + rr[0] * off, a[1] + rr[1] * off), (b[0] + rr[0] * off, b[1] + rr[1] * off)
            r = eas.duplicate_actor(tmpl, w, unreal.Vector(0, 0, 0)); r.set_actor_label("Citizen Route %02d%s" % (i, letter)); r.set_folder_path("Roads/Pavements")
            r.set_actor_location(unreal.Vector(pa[0], pa[1], ground(*pa) + tz), False, False)
            spline_set(r.get_editor_property("spline"), line(pa, pb, tz + 18.0, 600.0))        # the pavement stands 18 cm above the ground
            cnt = max(1, int(round(people * L / total_len))); r.set_editor_property("citizen_count", cnt); placed += cnt; n_routes += 1
    for a in old_routes: eas.destroy_actor(a)
print("pavement routes: %d, townspeople on them: %d (were %d on %d routes)" % (n_routes, placed, old_people, len(old_routes)))

# ---------------------------------------------------------------- Sam and Tucker's walk from Fenton Works to the school bus
walk = acts.get("M5 Walk To The Bus")
door = next((a for a in eas.get_all_level_actors() if isinstance(a, unreal.DPLevelDoor) and "WP_ToFentonWorks" in [str(t) for t in a.tags]), None)
if walk and door and "WP_ToCasperHigh" in stops:
    D = door.get_actor_location(); pv = P + W * 0.5; sx, sy = stops["WP_ToCasperHigh"]
    corners = [(D.x, D.y), (-45900 - pv, D.y), (-45900 - pv, -31000 + pv), (BUS_X + pv, -31000 + pv), (BUS_X + pv, sy + 170.0)]
    pts3 = []
    for c0, c1 in zip(corners, corners[1:]): pts3 += line(c0, c1, 23.0, 500.0)[(1 if pts3 else 0):]
    walk.modify(); spline_set(walk.get_editor_property("route"), pts3)
    print("Sam and Tucker's walk: %.0f m along the Fenton Ave and Main St pavements, over two crossings, to the school bus stop" % (walk.get_editor_property("route").get_spline_length() / 100.0))
moved = []
for a in eas.get_all_level_actors():
    l = a.get_actor_label(); loc = a.get_actor_location()
    if l == "M10 Snare 5" and abs(loc.x - (-45900)) < P: a.modify(); a.set_actor_location(unreal.Vector(-45900 + P + W * 0.5, loc.y, loc.z), False, False); moved.append(l)
    elif l.startswith("M10 Van") and "(at the house)" in l and loc.x < -46600: a.modify(); a.set_actor_location(unreal.Vector(loc.x + 470.0, loc.y, loc.z), False, False); moved.append(l)
print("mission pieces nudged to fit the new kerb:", moved)
json.dump({"P": P, "W": W, "lane": LANE, "streets": STREETS, "segments": [{"street": s["street"], "a": s["a"], "b": s["b"], "oneway": s["oneway"]} for s in segs], "junctions": [{"at": p, "control": ("lights" if p in LIGHTS else "stop" if len(ks) >= 3 else "free")} for p, ks in nodes.items()]}, open(unreal.Paths.project_dir() + "Tools/Roads/road_network.json", "w"), indent=1)
print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
