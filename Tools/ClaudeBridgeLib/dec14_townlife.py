"""Town life (open world): townspeople with a home, often a car, and a daily routine. DPTownLife (C++) runs them.
 - three drivers: one drives to the park, walks about, drives to the Nasty Burger, goes in for a burger and drives
   home (the example routine); one only goes for burgers; one only goes to the park
 - twelve teachers: drive to Casper High in the morning and all leave at about five (DP.Clock 16.9 to see it)
 - four neighbours: come out, walk along the pavement to a neighbour's house, visit, walk back and go in
Car spots are on the kerb in front of each house (that side of the street), clear of parked cars and of anything
standing on the kerb. Writes one 'Town Life' actor (always loaded, folder Dec14/TownLife); safe to run again, it
replaces only that actor. Nothing else in the map is moved. Puts the editor back on the map it was on."""
import json, math, random, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = ues.get_editor_world(); start_map = w.get_outermost().get_name()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
if w.get_name() != "OpenWorldMap":
    les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap"); w = ues.get_editor_world()
WORLD = unreal.SplineCoordinateSpace.WORLD
TT = unreal.TraceTypeQuery.TRACE_TYPE_QUERY1
rnd = random.Random(1214)
KERB = 205.0          # lane centre to a parked car's centre (as the road builder parks them)
PAVE = 470.0          # lane centre to the middle of the pavement
SPACING = 850.0       # between parked cars
WP = unreal.WorldPartitionBlueprintLibrary
WP.load_actors([d.guid for d in WP.get_actor_descs() if not (d.native_class and d.native_class.get_name().startswith(("Landscape", "WorldPartitionHLOD")))])
acts = list(eas.get_all_level_actors())
def lab(a): return a.get_actor_label()
def d2(ax, ay, bx, by): return math.hypot(ax - bx, ay - by)
def unit(x, y):
    L = math.hypot(x, y) or 1.0; return (x / L, y / L)
def ground(x, y, z, up=300.0, down=800.0, ignore=()):
    h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, z + up), unreal.Vector(x, y, z - down), TT, True, list(ignore), unreal.DrawDebugTrace.NONE, True)
    t = h.to_tuple() if h else None
    return t[4].z if t and t[0] else z

# ------------------------------------------------------------------ the roads
lanes = []
for a in acts:
    if isinstance(a, unreal.DPTrafficLane):
        sp = a.get_editor_property("spline")
        lanes.append({"a": a, "label": lab(a), "sp": sp, "len": sp.get_spline_length(), "street": str(a.get_editor_property("street")), "tunnel": bool(a.get_editor_property("ends_in_tunnel"))})
# lanes a car can both drive to and drive away from (not the ones that only lead out of, or into, a tunnel)
by_label = {L["label"]: L for L in lanes}
fwd = {L["label"]: [n.get_actor_label() for n in L["a"].get_editor_property("next") if n and not by_label[n.get_actor_label()]["tunnel"]] for L in lanes if not L["tunnel"]}
back = {k: [] for k in fwd}
for k, ns in fwd.items():
    for n in ns: back[n].append(k)
def spread(seed, g):
    seen = {seed}; todo = [seed]
    while todo:
        for n in g[todo.pop()]:
            if n not in seen: seen.add(n); todo.append(n)
    return seen
usable = max((spread(k, fwd) & spread(k, back) for k in fwd), key=len)
print("lanes: %d, usable by residents (reachable both ways): %d; not usable: %s" % (len(lanes), len(usable), sorted(set(by_label) - usable)))
def at(lane, along):
    """(x, y, z, dir, right) on the lane."""
    sp = lane["sp"]; p = sp.get_location_at_distance_along_spline(along, WORLD); d = sp.get_direction_at_distance_along_spline(along, WORLD)
    dx, dy = unit(d.x, d.y); return p.x, p.y, p.z, (dx, dy), (-dy, dx)
def along_of(lane, x, y, z):
    sp = lane["sp"]; k = sp.find_input_key_closest_to_world_location(unreal.Vector(x, y, z)); return sp.get_distance_along_spline_at_spline_input_key(k)
parked = [a.get_actor_location() for a in acts if isinstance(a, unreal.DPTrafficCar)]
bus = [a.get_actor_location() for a in acts if isinstance(a, unreal.DPBusStop)]
zones = [a for a in acts if a.get_class().get_name().startswith("BP_TeleportZone") or isinstance(a, unreal.DPLevelDoor)]
taken = []            # car spots handed out so far
blockers = {}         # what stood on the kerb where a spot was wanted (for the report)
IGNORE_CLASSES = ("Landscape", "DPRoad", "DPTrafficLane", "DPJunction", "DPCitizenPath", "WorldDataLayers", "WorldPartition", "LandscapeSpline", "DPAmbienceArea", "DPObjectiveTrigger", "DPGhostSpawnArea", "DPZone", "BP_TeleportZone", "PlayerStart", "TargetPoint", "DPCollisionBoxes", "Note", "TriggerBox", "TriggerVolume", "BlockingVolume", "PostProcess", "DPSafetyNet")
def kerb_clear(x, y, z, yaw):
    """free of parked cars, bus stops and things standing on the kerb (a lamp, a tree, a bin)."""
    if any(d2(x, y, p.x, p.y) < SPACING for p in parked) or any(d2(x, y, t[0], t[1]) < SPACING for t in taken): return False
    if any(d2(x, y, b.x, b.y) < 2200 for b in bus): return False
    along_x = abs(math.cos(math.radians(yaw))) > 0.7
    ext = unreal.Vector(270, 110, 85) if along_x else unreal.Vector(110, 270, 85)
    for o in unreal.SystemLibrary.box_overlap_actors(w, unreal.Vector(x, y, z + 110), ext, [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY2], None, []) or []:
        c = o.get_class().get_name()
        if not c.startswith(IGNORE_CLASSES):
            k = o.get_actor_label().rstrip("0123456789 "); blockers[k] = blockers.get(k, 0) + 1; return False
    return True
def spot_on(lane, along):
    x, y, z, d, r = at(lane, along); sx, sy = x + r[0] * KERB, y + r[1] * KERB
    return {"lane": lane, "along": along, "x": sx, "y": sy, "z": z, "yaw": math.degrees(math.atan2(d[1], d[0])), "door": (sx + r[0] * 150.0, sy + r[1] * 150.0), "pave": (x + r[0] * PAVE, y + r[1] * PAVE)}
def find_kerb(x, y, z, facing=None, lo=1000.0, hi_margin=900.0, reach=3200.0, streets_out=("Main St", "East Ave"), tries=(0, 1, -1, 2, -2, 3, -3)):
    """the kerb in front of (x, y): a lane whose right side is toward the point (and whose way runs across 'facing')."""
    cands = []
    for L in lanes:
        if L["label"] not in usable or L["street"] in streets_out or L["len"] < lo + hi_margin + 200: continue
        al = along_of(L, x, y, z); lx, ly, lz, dd, rr = at(L, al)
        perp = (x - lx) * rr[0] + (y - ly) * rr[1]
        off = (x - lx) * dd[0] + (y - ly) * dd[1]          # past either end of the lane
        if perp < 250 or perp > reach or abs(off) > 400: continue
        if facing and (-facing[0] * rr[0] - facing[1] * rr[1]) < 0.85: continue
        cands.append((perp, L, al))
    for _, L, al in sorted(cands, key=lambda c: c[0]):
        for k in tries:
            a2 = min(max(al + k * SPACING, lo), L["len"] - hi_margin)
            if abs(a2 - (al + k * SPACING)) > 1: continue
            s = spot_on(L, a2)
            if kerb_clear(s["x"], s["y"], s["z"], s["yaw"]): return s
    return None
def take(s): taken.append((s["x"], s["y"])); return s
def T(s): return unreal.Transform(location=unreal.Vector(s["x"], s["y"], s["z"]), rotation=unreal.Rotator(0, 0, s["yaw"]), scale=unreal.Vector(1, 1, 1))

# ------------------------------------------------------------------ houses and their doors
near_story = [z.get_actor_location() for z in zones]
fw = (-47953.0, -27582.0)
homes = []
for a in acts:
    if not lab(a).startswith("BP_GenericHouse"): continue
    o, e = a.get_actor_bounds(False); yaw = a.get_actor_rotation().yaw
    f = unit(-math.sin(math.radians(yaw)), math.cos(math.radians(yaw)))          # the models face their +Y
    if abs(f[0]) > abs(f[1]): f = (1.0 if f[0] > 0 else -1.0, 0.0); half = e.x
    else: f = (0.0, 1.0 if f[1] > 0 else -1.0); half = e.y
    if any(d2(o.x, o.y, p.x, p.y) < 2500 for p in near_story) or d2(o.x, o.y, *fw) < 4000: continue      # story houses and Fenton Works
    dx, dy = o.x + f[0] * (half + 70.0), o.y + f[1] * (half + 70.0)
    dz = ground(dx, dy, o.z - e.z + 50.0, 250.0, 500.0, [a])
    homes.append({"a": a, "label": lab(a), "door": (dx, dy, dz), "yaw": math.degrees(math.atan2(f[1], f[0])), "f": f})
print("houses that could be homes:", len(homes))

# ------------------------------------------------------------------ places
def zone_with(tag): return next((z for z in zones if tag in [str(t) for t in z.tags]), None)
nb = zone_with("WP_ToNastyBurger"); assert nb, "no Nasty Burger door"
nbl = nb.get_actor_location(); nbo, nbe = nb.get_actor_bounds(False)
# the Nasty Burger building's Blueprint has no model in it: a plain stand-in building round the door, until the real one is back
for a in acts:
    if str(a.get_folder_path()).startswith("Dec14/NastyBurgerStandIn"): eas.destroy_actor(a)
real = next((a for a in acts if lab(a) == "NastyBurger"), None)
has_model = bool(real and any(c.static_mesh for c in real.get_components_by_class(unreal.StaticMeshComponent)))
FRONT = nbl.y - 54.0          # the front wall: the door trigger pokes out of it
if not has_model:
    gz = ground(nbl.x, nbl.y + 300.0, 100.0, 2000.0, 3000.0)
    def piece(label, x0, x1, y0, y1, z0, z1, mat):
        a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector((x0 + x1) / 2, (y0 + y1) / 2, gz + (z0 + z1) / 2), unreal.Rotator(0, 0, 0))
        c = a.static_mesh_component; c.set_static_mesh(eal.load_asset("/Engine/BasicShapes/Cube")); c.set_material(0, eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + mat))
        a.set_actor_scale3d(unreal.Vector(abs(x1 - x0) / 100.0, abs(y1 - y0) / 100.0, abs(z1 - z0) / 100.0)); a.set_actor_label("Nasty Burger Stand-in " + label); a.set_folder_path("Dec14/NastyBurgerStandIn"); return a
    X = nbl.x
    piece("Building", X - 800, X + 800, FRONT - 1400, FRONT, 0, 480, "Brick")
    piece("Roof", X - 840, X + 840, FRONT - 1440, FRONT + 40, 480, 510, "Trim")
    piece("Door", X - 110, X + 110, FRONT, FRONT + 8, 0, 260, "Door")
    piece("Window Left", X - 640, X - 240, FRONT, FRONT + 6, 110, 300, "Glass")
    piece("Window Right", X + 240, X + 640, FRONT, FRONT + 6, 110, 300, "Glass")
    piece("Awning", X - 300, X + 300, FRONT, FRONT + 220, 285, 300, "Curtain")
    piece("Sign", X - 430, X + 430, FRONT, FRONT + 24, 340, 450, "Yellow")
    t = eas.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(X, FRONT + 27, gz + 395), unreal.Rotator(0, 0, 90))
    tr = t.text_render; tr.set_text("NASTY BURGER"); tr.set_world_size(95.0); tr.set_text_render_color(unreal.Color(20, 20, 20, 255))
    tr.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER); tr.set_vertical_alignment(unreal.VerticalTextAligment.EVRTA_TEXT_CENTER)
    t.set_actor_label("Nasty Burger Stand-in Sign Text"); t.set_folder_path("Dec14/NastyBurgerStandIn")
    print("Nasty Burger: stand-in building placed (the Blueprint has no model)")
arr = next((a for a in acts if isinstance(a, unreal.PlayerStart) and str(a.get_editor_property("player_start_tag")) == "Spawn_2" and d2(a.get_actor_location().x, a.get_actor_location().y, nbl.x, nbl.y) < 1500), None)
out = unit(arr.get_actor_location().x - nbl.x, arr.get_actor_location().y - nbl.y) if arr else (0.0, 1.0)
out = (1.0 if out[0] > 0 else -1.0, 0.0) if abs(out[0]) > abs(out[1]) else (0.0, 1.0 if out[1] > 0 else -1.0)
reach_out = abs(out[0]) * nbe.x + abs(out[1]) * nbe.y
nb_door = (nbo.x + out[0] * (reach_out + 110.0), nbo.y + out[1] * (reach_out + 110.0))
if not has_model: out = (0.0, 1.0); nb_door = (nbl.x, FRONT + 75.0)
nb_door = (nb_door[0], nb_door[1], ground(nb_door[0], nb_door[1] + out[1] * 400.0, 100.0, 2000.0, 3000.0) if not has_model else ground(nb_door[0], nb_door[1], nbl.z - nbe.z + 50.0, 200.0, 500.0))
nb_front = (nb_door[0] + out[0] * 350.0, nb_door[1] + out[1] * 350.0, nb_door[2])
nb_yaw = math.degrees(math.atan2(out[1], out[0]))
burger_spots = []
for k in range(2):
    s = find_kerb(nb_front[0], nb_front[1], nb_front[2], None, 900.0, 900.0, 5000.0, ("Main St",), (0, 1, -1, 2, -2, 3, -3, 4, -4))
    if s: burger_spots.append(take(s))
print("Nasty Burger door", [round(v) for v in nb_door], "faces", nb_yaw, "; car spots:", [(s["lane"]["label"], round(s["along"])) for s in burger_spots])
PARK = (-37400.0, -42900.0); PARK_R = 1200.0          # the east side of the park: fountain, picnic tables, paths
pz = ground(PARK[0], PARK[1], 100.0, 2000.0, 3000.0)
park_spots = []
for k in range(2):
    s = find_kerb(PARK[0], PARK[1], pz, None, 900.0, 900.0, 7000.0, ("Main St",), (0, 1, -1, 2, -2, 3, -3, 4, -4))
    if s: park_spots.append(take(s))
print("park centre", [round(PARK[0]), round(PARK[1]), round(pz)], "; car spots:", [(s["lane"]["label"], round(s["along"])) for s in park_spots])
school = next(a for a in acts if lab(a).startswith("BP_CasperHigh"))
so, se = school.get_actor_bounds(False)
dead = [L for L in lanes if L["street"] == "Casper Rd" and not L["tunnel"]]
# the road's end nearest the school, then straight at the entrance porch (seen from above on the side facing the road)
ends = []
for L in dead:
    x, y, z, d, r = at(L, L["len"]); ends.append((d2(x, y, so.x, so.y), x, y, z))
_, ex, ey, ez = min(ends)
ENTRANCE = (-14875.0, -58662.0)
g = unit(ENTRANCE[0] - ex, ENTRANCE[1] - ey)
h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(ex, ey, ez + 120), unreal.Vector(ENTRANCE[0] + g[0] * 800, ENTRANCE[1] + g[1] * 800, ez + 120), TT, True, [], unreal.DrawDebugTrace.NONE, True)
t = h.to_tuple() if h else None
hit_school = bool(t and t[0] and t[9] == school)
wall = (t[4].x, t[4].y) if hit_school else (-15189.0, -58659.0)      # (where the trace finds it once the model's collision is ready)
print("school wall found by trace:", hit_school, "hit:", (lab(t[9]) if t and t[0] and t[9] else None), [round(v) for v in wall])
sch_door = (wall[0] - g[0] * 100.0, wall[1] - g[1] * 100.0); sch_door = (sch_door[0], sch_door[1], ground(sch_door[0], sch_door[1], ez, 200.0, 400.0, [school]))
sch_yaw = math.degrees(math.atan2(-g[1], -g[0]))
cands = []
for L in lanes:
    if L["street"] != "Casper Rd" or L["label"] not in usable: continue
    a2 = 500.0
    while a2 <= L["len"] - 400.0:
        s = spot_on(L, a2)
        if d2(s["x"], s["y"], sch_door[0], sch_door[1]) < 12500: cands.append((d2(s["x"], s["y"], sch_door[0], sch_door[1]), s))
        a2 += 150.0
cands.sort(key=lambda c: c[0])
school_spots = []
for _, s in cands:
    if len(school_spots) >= 12: break
    if kerb_clear(s["x"], s["y"], s["z"], s["yaw"]): school_spots.append(take(s))
print("Casper High door", [round(v) for v in sch_door], "faces", round(sch_yaw), "; teacher car spots:", len(school_spots), sorted({s["lane"]["label"] for s in school_spots}))

# ------------------------------------------------------------------ homes with a kerb in front
for hm in homes:
    hm["kerb"] = find_kerb(hm["door"][0], hm["door"][1], hm["door"][2], hm["f"])
    if hm["kerb"]: take(hm["kerb"])
ok = [hm for hm in homes if hm["kerb"]]
print("homes with a car spot in front:", len(ok), "of", len(homes))
print("things on the kerb where a spot was tried:", sorted(blockers.items(), key=lambda kv: -kv[1])[:10])
for hm in ok: hm["pave"] = hm["kerb"]["pave"]

# ------------------------------------------------------------------ who lives where
looks = [eal.load_blueprint_class(p.split(".")[0]) for p in sorted(eal.list_assets("/Game/Characters/NPCs/Citizens", recursive=True, include_folder=False)) if p.split("/")[-1].split(".")[0].startswith("BP_Citizen")]
looks = [c for c in looks if c]
print("looks:", [c.get_name() for c in looks])
path = next((a for a in acts if isinstance(a, unreal.DPCitizenPath) and a.get_editor_property("walk_animation")), None)
walk_anim = path.get_editor_property("walk_animation") if path else None; idle_anim = path.get_editor_property("idle_animation") if path else None
print("walk / idle:", walk_anim.get_name() if walk_anim else None, "/", idle_anim.get_name() if idle_anim else None)
def V(p): return unreal.Vector(p[0], p[1], p[2] if len(p) > 2 else 0.0)
def step(act, note, loc=None, yaw=0.0, park=None, seconds=30.0, until=-1.0, radius=800.0, food=False, start=-1.0):
    s = unreal.DPRoutineStep()
    s.set_editor_property("act", act); s.set_editor_property("note", note)
    if loc is not None: s.set_editor_property("location", V(loc))
    s.set_editor_property("yaw", float(yaw))
    if park is not None: s.set_editor_property("park_spot", T(park))
    s.set_editor_property("seconds", float(seconds)); s.set_editor_property("until_hour", float(until)); s.set_editor_property("radius", float(radius))
    s.set_editor_property("buys_food", bool(food)); s.set_editor_property("start_hour", float(start))
    return s
A = unreal.DPRoutineAct
def pz3(p): return (p[0], p[1], ground(p[0], p[1], pz if len(p) < 3 else p[2], 300.0, 800.0))
residents = []; plan = []
def resident(name, hm, steps, car=True, speed=140.0):
    r = unreal.DPResident()
    r.set_editor_property("name", name); r.set_editor_property("look", rnd.choice(looks) if looks else None)
    r.set_editor_property("has_car", bool(car)); r.set_editor_property("car_paint", rnd.randint(0, 5))
    if car: r.set_editor_property("car_home", T(hm["kerb"]))
    r.set_editor_property("home_door", V(hm["door"])); r.set_editor_property("home_yaw", float(hm["yaw"]))
    r.set_editor_property("steps", steps); r.set_editor_property("walk_speed", float(speed))
    residents.append(r); plan.append("%s: %s (%s)" % (name, hm["label"], hm["kerb"]["lane"]["label"] if hm.get("kerb") else "-"))
rnd.shuffle(ok)
park_xyz = (PARK[0], PARK[1], pz)
def by_drive(target, lo, hi):
    """a home whose kerb is between lo and hi (straight line) from target, nearest the middle."""
    c = [hm for hm in ok if not hm.get("used") and lo <= d2(hm["kerb"]["x"], hm["kerb"]["y"], target[0], target[1]) <= hi]
    c.sort(key=lambda hm: abs(d2(hm["kerb"]["x"], hm["kerb"]["y"], target[0], target[1]) - (lo + hi) / 2))
    if not c: return None
    c[0]["used"] = True; return c[0]
mid = ((burger_spots[0]["x"] + park_spots[0]["x"]) / 2, (burger_spots[0]["y"] + park_spots[0]["y"]) / 2) if burger_spots and park_spots else PARK
if len(park_spots) >= 1 and len(burger_spots) >= 1:
    hm = by_drive(mid, 15000, 40000)
    if hm:
        resident("Driver 1 - park, then a burger", hm, [
            step(A.GO_INSIDE, "at home", hm["door"], hm["yaw"], seconds=45),
            step(A.DRIVE_TO, "drives to the park", park=park_spots[0]),
            step(A.WALK_TO, "into the park", park_xyz),
            step(A.WANDER, "a walk round the park", park_xyz, seconds=75, radius=PARK_R),
            step(A.DRIVE_TO, "drives to the Nasty Burger", park=burger_spots[0]),
            step(A.WALK_TO, "to the door", nb_front),
            step(A.GO_INSIDE, "buys a burger", nb_door, nb_yaw, seconds=20, food=True),
            step(A.DRIVE_TO, "drives home", park=hm["kerb"])])
if len(burger_spots) >= 2:
    hm = by_drive((burger_spots[1]["x"], burger_spots[1]["y"]), 12000, 30000)
    if hm:
        resident("Driver 2 - burgers", hm, [
            step(A.GO_INSIDE, "at home", hm["door"], hm["yaw"], seconds=80),
            step(A.DRIVE_TO, "drives to the Nasty Burger", park=burger_spots[1]),
            step(A.WALK_TO, "to the door", nb_front),
            step(A.GO_INSIDE, "buys a burger", nb_door, nb_yaw, seconds=35, food=True),
            step(A.DRIVE_TO, "drives home", park=hm["kerb"])])
if len(park_spots) >= 2:
    hm = by_drive((park_spots[1]["x"], park_spots[1]["y"]), 12000, 30000)
    if hm:
        resident("Driver 3 - the park", hm, [
            step(A.GO_INSIDE, "at home", hm["door"], hm["yaw"], seconds=60),
            step(A.DRIVE_TO, "drives to the park", park=park_spots[1]),
            step(A.WALK_TO, "into the park", park_xyz),
            step(A.WANDER, "a walk round the park", park_xyz, seconds=120, radius=PARK_R),
            step(A.DRIVE_TO, "drives home", park=hm["kerb"])])
# teachers live all over town: one street after another, a random house on each
pool = {}
for hm in ok:
    if not hm.get("used") and d2(hm["kerb"]["x"], hm["kerb"]["y"], sch_door[0], sch_door[1]) >= 14000: pool.setdefault(hm["kerb"]["lane"]["street"], []).append(hm)
streets = sorted(pool); rnd.shuffle(streets); order = []
while any(pool.values()):
    for st in streets:
        if pool[st]: order.append(pool[st].pop(rnd.randrange(len(pool[st]))))
for i, sp in enumerate(school_spots):
    if i >= len(order): break
    hm = order[i]; hm["used"] = True
    resident("Teacher %d" % (i + 1), hm, [
        step(A.GO_INSIDE, "at home (leaves about 7)", hm["door"], hm["yaw"], until=7.0 + rnd.uniform(0.0, 0.4), start=18.0),
        step(A.DRIVE_TO, "drives to Casper High", park=sp),
        step(A.GO_INSIDE, "teaching (leaves about 5)", sch_door, sch_yaw, until=17.0 + rnd.uniform(0.0, 0.15), start=8.0),
        step(A.DRIVE_TO, "drives home", park=hm["kerb"])])
# neighbours: a house with another on the same kerb 15-35 m along
n_walk = 0
for hm in ok:
    if n_walk >= 4: break
    if hm.get("used"): continue
    nbh = [o for o in homes if o is not hm and o.get("kerb") and o["kerb"]["lane"] is hm["kerb"]["lane"] and 1500 < d2(o["door"][0], o["door"][1], hm["door"][0], hm["door"][1]) < 3500]
    if not nbh: continue
    o = nbh[0]; hm["used"] = True; n_walk += 1
    resident("Neighbour %d - visits next door" % n_walk, hm, [
        step(A.GO_INSIDE, "at home", hm["door"], hm["yaw"], seconds=rnd.uniform(40, 80)),
        step(A.WALK_TO, "out to the pavement", pz3(hm["pave"] + (hm["door"][2],))),
        step(A.WALK_TO, "along to the neighbour's", pz3(o["pave"] + (o["door"][2],))),
        step(A.GO_INSIDE, "visiting", o["door"], o["yaw"], seconds=rnd.uniform(30, 50)),
        step(A.WALK_TO, "back to the pavement", pz3(o["pave"] + (o["door"][2],))),
        step(A.WALK_TO, "back along home", pz3(hm["pave"] + (hm["door"][2],)))], car=False, speed=125.0)
# ------------------------------------------------------------------ the one actor
for a in acts:
    if isinstance(a, unreal.DPTownLife): eas.destroy_actor(a)
tl = eas.spawn_actor_from_class(unreal.DPTownLife, unreal.Vector(-47000, -29000, 300), unreal.Rotator(0, 0, 0))
tl.set_actor_label("Town Life"); tl.set_folder_path("Dec14/TownLife")
tl.set_editor_property("is_spatially_loaded", False)
tl.set_editor_property("residents", residents)
if walk_anim: tl.set_editor_property("walk_animation", walk_anim)
if idle_anim: tl.set_editor_property("idle_animation", idle_anim)
print("townspeople: %d, cars: %d" % (len(residents), sum(1 for r in residents if r.get_editor_property("has_car"))))
for p in plan: print("  " + p)
json.dump({"burger": {"door": nb_door, "front": nb_front, "yaw": nb_yaw, "spots": [(s["x"], s["y"], s["yaw"]) for s in burger_spots]},
           "park": {"centre": park_xyz, "spots": [(s["x"], s["y"], s["yaw"]) for s in park_spots]},
           "school": {"door": sch_door, "yaw": sch_yaw, "spots": [(s["x"], s["y"], s["yaw"], s["lane"]["label"]) for s in school_spots]},
           "plan": plan,
           "lanes": [[L["label"]] + [round(v) for v in at(L, 0.0)[:2]] + [round(v) for v in at(L, L["len"])[:2]] for L in lanes],
           "homes": [[hm["label"], round(hm["door"][0]), round(hm["door"][1]), round(hm["kerb"]["x"]), round(hm["kerb"]["y"]), bool(hm.get("used"))] for hm in ok],
           "parked": [[round(p.x), round(p.y)] for p in parked]}, open(unreal.Paths.project_saved_dir() + "ClaudeBridge/tmp/townlife_plan.json", "w"), indent=1)
print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
if start_map != w.get_outermost().get_name() and not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages():
    les.load_level(start_map); print("editor back on", start_map)
