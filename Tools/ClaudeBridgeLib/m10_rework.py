"""Open Season (M10) rework, 12 Dec. Run on OpenWorldMap, then FentonWorks, then NastyBurger (the mission data and the
dialogue are set on every run).
 - OpenWorldMap: picks a quiet flat spot by a road, away from houses, and builds a stand-in salvage yard there (fence and
   gate, stacks of wrecked cars and crates, a crane Skulker perches on, a site cabin, work lamps that go dark). Every
   evening and fight piece moves there (flood lamps, generator, van and Jack with the cage, set-up talk points, the
   arrival spot, Skulker and his leash). A few people near the yard flee when Skulker shows up. The Collector, The Hunt
   Is On and Trophy cutscenes are rebuilt there.
 - Mission: no capture (he escapes at 20%), no "send him through the portal", new ending lines, night from the
   "That evening" card on.
 - FentonWorks: Jack in the kitchen during M9 to M12, and the car-keys talk moved to him.
 - NastyBurger: Dash and Paulina by the booth during M10.
All dialogue original. Safe to run again."""
import math, json, random, sys, importlib, unreal
sys.path.insert(0, unreal.Paths.project_saved_dir() + "ClaudeBridge/lib") if not any("ClaudeBridge/lib" in p for p in sys.path) else None
import cine; importlib.reload(cine)
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(); name = w.get_name()
T = unreal.DPObjectiveType; A1 = "/Game/Missions/Act1/"; CS = "/Game/Cinematics/Act1/"; MAT = "/Game/Materials/Placeholder/MI_PH_"
try: unreal.DPSkulkerBoss.static_class(); assert "ESCAPING" in dir(unreal.DPSkulkerPhase)
except Exception: raise RuntimeError("needs build b830 or later (Skulker escape): nothing changed")

# ------------------------------------------------------------------ dialogue (all original)
D = {
 "M10_GotAway": [("Danny", "He's running? Those jets are way faster than I am."), ("Danny", "Fine. Go. Just stay gone.")],
 "M10_Escaped": [("Jack", "Did you see that, Danny? One blast from the Fenton Net Cannon and it ran for the hills!"), ("Danny", "I saw, Dad. It never stood a chance."),
                 ("Jack", "Wait until your mother hears. Fentons one, ghosts zero!"), ("Voice", "Twenty years, Jack, and it is your son who turns out to be interesting.")],
 "M10_MorningB": [("Danny", "Saturday's over and I'm still in one piece. That hunter is out there somewhere, though.")],
}
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue"); before = dt.export_to_csv_string().splitlines()
def row(key, who, line): return '%s,"%s","None","%s","0.000000","None"' % (key, who, line)
have = {l.split(",")[0] for l in before}
add = [row("%s_%d" % (k, i + 1), who, line) for k, lines in D.items() for i, (who, line) in enumerate(lines) if "%s_%d" % (k, i + 1) not in have]
if add:
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add)); after = dt.export_to_csv_string().splitlines()
    if after[:len(before)] != before or len(after) != len(before) + len(add):
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
    print("dialogue rows added:", len(add), eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))
def secs(line): return max(2.5, min(9.0, 1.5 + 0.055 * len(line)))
def marks(key):
    t = 0.0; out = []
    for _, l in D[key]: out.append(t); t += secs(l)
    return out + [t]
LINES_HUNT = [("Skulker", "You chose the ground. Good prey always thinks it has."), ("Skulker", "And you brought family. Family makes excellent bait."), ("Danny", "Leave him out of this. You wanted me, so come and get me.")]
LINES_COLL = [("Small Ghost", "Please! I'm nobody. I'm not even scary!"), ("Skulker", "No. You are practice."), ("Skulker", "A ghost with a heartbeat. Nobody in the Zone has one of those on their wall.")]
def marks_of(lines):
    t = 0.0; out = []
    for _, l in lines: out.append(t); t += secs(l)
    return out + [t]

# ------------------------------------------------------------------ the mission (every run)
P10 = A1 + "DA_M10_TheHunter"; m10 = eal.load_asset(P10); objs = list(m10.get_editor_property("objectives"))
tag = lambda o: str(o.get_editor_property("target_tag"))
objs = [o for o in objs if tag(o) not in ("M10_SkulkerCapture", "M10_Portal")]
for o in objs:
    t = tag(o)
    if t == "M10_Skulker": o.set_editor_property("dialogue_on_complete", "M10_GotAway"); o.set_editor_property("text", unreal.Text("Fight off Skulker"))
    if t == "M10_Trophy": o.set_editor_property("dialogue_on_start", "M10_Escaped")
    if t == "M10_MorningWait": o.set_editor_property("dialogue_on_start", "M10_MorningB")
    if t == "M10_HuntIsOn":
        fl = [str(x) for x in o.get_editor_property("set_story_flags")]
        if "M10_SkulkerSeen" not in fl: o.set_editor_property("set_story_flags", fl + ["M10_SkulkerSeen"])
    if "evening" in str(o.get_editor_property("time_card")).lower(): o.set_editor_property("night", True)     # night begins as the card fades
m10.set_editor_property("objectives", objs)
print("M10 steps now:", len(objs), [(i, str(o.get_editor_property("text"))[:24] or tag(o)) for i, o in enumerate(objs)][13:], "| saved:", eal.save_asset(P10, only_if_is_dirty=False))

acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
def floor_z(x, y, z_from=4000.0, z_to=-4000.0, ignore=()):
    h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, z_from), unreal.Vector(x, y, z_to), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, list(ignore), unreal.DrawDebugTrace.NONE, True)
    t = h.to_tuple() if h else None
    return (t[4].z, t[9]) if t else (None, None)

# ================================================================== OPEN WORLD
if name == "OpenWorldMap":
    WP = unreal.WorldPartitionBlueprintLibrary
    descs = list(WP.get_actor_descs())
    WP.load_actors([d.guid for d in descs if d.native_class and d.native_class.get_name() in ("LandscapeStreamingProxy", "Landscape")])
    net = json.load(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + "Tools/Roads/road_network.json"))
    segs = [(s["a"][0], s["a"][1], s["b"][0], s["b"][1]) for s in net["segments"]]; RW = net["W"]
    def seg_near(x, y):
        best = (1e18, None)
        for ax, ay, bx, by in segs:
            dx, dy = bx - ax, by - ay; L = dx * dx + dy * dy; t = 0.0 if L == 0 else max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / L))
            px, py = ax + dx * t, ay + dy * t; d = math.hypot(x - px, y - py)
            if d < best[0]: best = (d, (px, py))
        return best
    YARD_LABELS = ("Yard ", "Fence ", "Gate Leaf", "Wrecked Car", "Crate", "Crane ", "Site Cabin", "Work Lamp", "Parked Pickup")
    blockers, houses = [], []
    for d in descs:
        cn = d.native_class.get_name() if d.native_class else ""; lb = str(d.label); b = d.bounds
        if cn.startswith("Landscape") or "HLOD" in cn or "Zone" in cn or lb.startswith(("Zone", "Town Tree")) or "Volume" in cn: continue
        if (b.max.x - b.min.x) > 30000 or (b.max.y - b.min.y) > 30000: continue
        if lb.startswith(("M10 ",) + YARD_LABELS): continue     # my own M10 pieces and an earlier yard: rebuilt anyway
        box = (b.min.x, b.min.y, b.max.x, b.max.y); blockers.append(box)
        if lb.startswith("BP_GenericHouse") or "House" in lb: houses.append(box)
    HA, HB = 2750.0, 3500.0       # yard half sizes: towards the road, along the road
    def rect_of(cx, cy, ax_x):     # axis-aligned: ax_x True when the road side is along +-X
        return (cx - HA, cy - HB, cx + HA, cy + HB) if ax_x else (cx - HB, cy - HA, cx + HB, cy + HA)
    def box_gap(r, b):
        dx = max(b[0] - r[2], r[0] - b[2], 0.0); dy = max(b[1] - r[3], r[1] - b[3], 0.0); return math.hypot(dx, dy)
    best = None
    for cx in range(-76000, -9000, 1000):
        for cy in range(-64000, 3000, 1000):
            dist, rp = seg_near(cx, cy)
            if rp is None or dist > 9000: continue
            vx, vy = rp[0] - cx, rp[1] - cy; ax_x = abs(vx) >= abs(vy)
            depth = HA if ax_x else HA
            gap = dist - depth - RW
            if gap < 300 or gap > 2500: continue
            r = rect_of(cx, cy, ax_x); rr = (r[0] - 300, r[1] - 300, r[2] + 300, r[3] + 300)
            if any(not (b[2] < rr[0] or b[0] > rr[2] or b[3] < rr[1] or b[1] > rr[3]) for b in blockers): continue
            hd = min([box_gap(r, h) for h in houses] or [99999.0])
            if hd < 2000: continue
            best_score = min(hd, 20000.0)       # the quietest spot wins (a fixed rule, so a re-run picks the same place)
            if best and best_score + 1 < best[0]: continue
            zs = []
            for i in range(6):
                for j in range(5):
                    z, hit = floor_z(r[0] + (r[2] - r[0]) * i / 5.0, r[1] + (r[3] - r[1]) * j / 4.0)
                    if z is None or not hit or "Landscape" not in hit.get_class().get_name(): zs = None; break
                    zs.append(z)
                if zs is None: break
            if not zs or max(zs) - min(zs) > 220: continue
            score = best_score - (max(zs) - min(zs)) * 2
            if not best or score > best[0]: best = (score, cx, cy, ax_x, rp, gap, max(zs) - min(zs), hd, sum(zs) / len(zs))
    if not best: raise RuntimeError("no flat, quiet spot beside a road was found: nothing changed")
    _, CX, CY, AXX, RP, GAP, RISE, HD, GZ = best
    A = ((1.0 if RP[0] > CX else -1.0), 0.0) if AXX else (0.0, (1.0 if RP[1] > CY else -1.0))       # towards the road (the gate side)
    B = (-A[1], A[0]); YAW = math.degrees(math.atan2(A[1], A[0]))
    print("salvage yard centre (%d, %d), gate faces %s, road %.0f m from the fence, ground rise %.1f m, nearest house %.0f m" % (CX, CY, "east" if A[0] > 0 else "west" if A[0] < 0 else "north" if A[1] > 0 else "south", GAP / 100, RISE / 100, HD / 100))
    def L(a, b): return (CX + A[0] * a + B[0] * b, CY + A[1] * a + B[1] * b)
    def gz(x, y):
        # the ground itself: anything already standing there (a crate, the crane, a car below) is looked through
        top = 6000.0
        for _ in range(10):
            z, hit = floor_z(x, y, top, -4000.0)
            if z is None: return GZ
            if hit and "Landscape" in hit.get_class().get_name(): return z
            top = z - 5.0
        return GZ
    # load what stands in the yard (only my town trees should) and the M10 pieces
    yr = rect_of(CX, CY, AXX)
    WP.load_actors([d.guid for d in descs if str(d.label).startswith(("M10 ", "Park Lamp", "Town Tree"))])
    acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
    gone = 0
    for a in list(eas.get_all_level_actors()):
        l = a.get_actor_location()
        if a.get_actor_label().startswith("Town Tree") and yr[0] - 500 < l.x < yr[2] + 500 and yr[1] - 500 < l.y < yr[3] + 500: eas.destroy_actor(a); gone += 1
    SET = "Missions/M10/SalvageYard/Set"; FIGHT = "Missions/M10/SalvageYard/Fight"
    WP.load_actors([d.guid for d in descs if str(d.label).startswith(YARD_LABELS + ("M10 Yard Exit",))])       # an earlier yard, wherever it stood
    for a in list(eas.get_all_level_actors()):
        if str(a.get_folder_path()).startswith(SET): eas.destroy_actor(a)
    n = [0]
    def piece(label, a, b, z0, sa, sb, h, mat, shape="Cube", yaw_extra=0.0, collide=True, ground=None, tags=()):
        x, y = L(a, b); g = gz(x, y) if ground is None else ground
        act = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, g + z0 + h / 2.0), unreal.Rotator(0, 0, YAW + yaw_extra))
        c = act.static_mesh_component; c.set_static_mesh(eal.load_asset("/Engine/BasicShapes/" + shape)); c.set_material(0, eal.load_asset(MAT + mat))
        if not collide: c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        act.set_actor_scale3d(unreal.Vector(sa / 100.0, sb / 100.0, h / 100.0)); act.set_actor_label(label); act.set_folder_path(SET)
        if tags: act.tags = list(tags)
        n[0] += 1; return act
    rnd = random.Random(10)
    piece("Yard Ground", 0, 0, -3, 2 * HA, 2 * HB, 6, "Bark", collide=False, ground=GZ)
    # fence with a gate on the road side
    def fence_line(a0, b0, a1, b1, gate=None):
        Ln = math.hypot(a1 - a0, b1 - b0); k = max(1, int(Ln / 300))
        for i in range(k + 1):
            a = a0 + (a1 - a0) * i / k; b = b0 + (b1 - b0) * i / k
            if gate and abs(b - gate[0]) < gate[1] / 2: continue
            piece("Fence Post", a, b, 0, 12, 12, 280, "Metal", "Cylinder")
        segs_ = [(a0, b0, a1, b1)] if not gate else [(a0, b0, a0, gate[0] - gate[1] / 2), (a0, gate[0] + gate[1] / 2, a1, b1)]
        for s0a, s0b, s1a, s1b in segs_:
            ln = math.hypot(s1a - s0a, s1b - s0b)
            if ln < 10: continue
            along_b = abs(s1b - s0b) > abs(s1a - s0a)
            for z in (90, 250):
                piece("Fence Rail", (s0a + s1a) / 2, (s0b + s1b) / 2, z, 8 if along_b else ln, ln if along_b else 8, 8, "Metal")
            piece("Fence Mesh", (s0a + s1a) / 2, (s0b + s1b) / 2, 10, 3 if along_b else ln, ln if along_b else 3, 230, "Trim", collide=False)
    fence_line(HA, -HB, HA, HB, gate=(0.0, 900.0)); fence_line(-HA, -HB, -HA, HB); fence_line(-HA, -HB, HA, -HB); fence_line(-HA, HB, HA, HB)
    piece("Gate Leaf", HA + 220, -620, 0, 450, 10, 240, "Metal", yaw_extra=60); piece("Gate Leaf", HA + 220, 620, 0, 450, 10, 240, "Metal", yaw_extra=-60)
    piece("Yard Sign", HA + 40, -800, 250, 10, 300, 90, "Yellow")
    if GAP > 200: piece("Yard Drive", HA + GAP / 2 + 20, 0, -2, GAP + 60, 800, 5, "Asphalt", collide=False)
    # wrecked cars in stacks (cover) and crates
    cols = ("Brick", "Bark", "Metal", "Curtain", "Yellow", "Green")
    for i, (a, b, layers, yx) in enumerate(((-1300, -2500, 3, 4), (-600, -2600, 2, -6), (700, -2550, 2, 9), (-1500, 2500, 3, -3), (-400, 2650, 2, 7), (900, 2500, 2, -8),
                                            (-1900, -900, 2, 85), (300, -1200, 1, 20), (-200, 1300, 1, -35), (1700, 1700, 2, 90))):
        for k in range(layers):
            piece("Wrecked Car", a + rnd.uniform(-30, 30), b + rnd.uniform(-30, 30), k * 132, 440, 190, 130, cols[(i + k) % len(cols)], yaw_extra=yx + rnd.uniform(-8, 8))
    for a, b, s in ((1900, -1600, 120), (1950, -1450, 100), (1800, -1500, 90), (-2300, 1900, 130), (-2150, 2050, 100), (1200, 400, 110), (1300, 520, 80)):
        piece("Crate", a, b, 0, s, s, s, "Desk", yaw_extra=rnd.uniform(-20, 20))
    # the crane at the back: Skulker's perch
    piece("Crane Base", -2300, 0, 0, 600, 600, 160, "Concrete")
    piece("Crane Mast", -2300, 0, 160, 140, 140, 1600, "Yellow")
    piece("Crane Cab", -2300, 0, 1760, 320, 260, 220, "Yellow"); piece("Crane Cab Window", -2140, 0, 1840, 6, 200, 90, "Glass", collide=False)
    piece("Crane Jib", -2300, 900, 1990, 120, 2600, 110, "Yellow"); piece("Crane Counterweight", -2300, -700, 1900, 260, 260, 180, "Concrete")
    piece("Crane Hook Cable", -2300, 2000, 1160, 6, 6, 830, "Metal", collide=False); piece("Crane Magnet", -2300, 2000, 1060, 160, 160, 100, "Metal", "Cylinder")
    PERCH = L(-2300, 0); PERCH_Z = gz(*PERCH) + 2100.0 + 10.0      # on top of the jib, above the cab
    # the site cabin by the gate, and work lamps
    piece("Site Cabin", 1900, -2800, 0, 320, 620, 290, "WallInterior"); piece("Site Cabin Roof", 1900, -2800, 290, 360, 660, 20, "Metal")
    piece("Site Cabin Door", 2066, -2650, 0, 6, 100, 210, "Door", collide=False); piece("Site Cabin Window", 2066, -2900, 120, 6, 160, 90, "Glass", collide=False)
    for i, (a, b) in enumerate(((2300, 3100), (-2300, 3100), (-2300, -3100), (2300, -3100), (0, 0))):
        if (a, b) == (0, 0): continue
        piece("Work Lamp Pole", a, b, 0, 16, 16, 700, "Metal", "Cylinder"); piece("Work Lamp Head", a, b, 690, 60, 60, 40, "White", tags=("DP_NightLamp",))
    # ---------------- move the evening and fight pieces here
    moved = []
    def put(label, a, b, z=0.0, yaw=None):
        act = acts.get(label)
        if not act: print("  missing:", label); return None
        x, y = L(a, b); act.modify(); act.set_actor_location(unreal.Vector(x, y, gz(x, y) + z), False, False)
        if yaw is not None: act.set_actor_rotation(unreal.Rotator(0, 0, yaw), False)
        act.set_folder_path(FIGHT); moved.append(label); return act
    face_centre = lambda a, b: math.degrees(math.atan2(CY - L(a, b)[1], CX - L(a, b)[0]))
    for i, (a, b) in enumerate(((1300, -1700), (1300, 1700), (-1100, -1700), (-1100, 1700)), 1): put("M10 Flood Lamp %d" % i, a, b, 0.0, face_centre(a, b))
    put("M10 Generator", 1500, -2000, 0.0)
    van = put("M10 Stakeout Van (Jack)", 1700, 900, 0.0, YAW + 180.0)
    if van:
        cx_, cy_ = L(-1600, 1200); van.set_editor_property("cage_location_is_local", False); van.set_editor_property("cage_location", unreal.Vector(cx_, cy_, gz(cx_, cy_) + 92.0))
    sk = put("M10 Skulker", -2300, 0, 0.0, YAW)
    if sk: sk.set_actor_location(unreal.Vector(PERCH[0], PERCH[1], PERCH_Z + 120.0), False, False); sk.set_editor_property("leash_radius", 5200.0)
    gen = acts.get("M10 Generator"); vanl = van.get_actor_location() if van else None
    if gen: put("M10 Generator Start", 1500, -1850, 100.0)
    if van: put("M10 Cannon Test", 1450, 600, 100.0)
    arr = put("M10 Park Arrive", 2200, -600, 100.0, YAW + 180.0)
    # park lamps no longer belong to this episode's night
    for a in eas.get_all_level_actors():
        if a.get_actor_label().startswith("Park Lamp") and "DP_NightLamp" in [str(t) for t in a.tags]: a.modify(); a.tags = [t for t in a.tags if str(t) != "DP_NightLamp"]
    # ---------------- people near the yard who run when he shows up
    WALK = unreal.load_object(None, "/Engine/Tutorial/SubEditors/TutorialAssets/Character/Tutorial_Walk_Fwd.Tutorial_Walk_Fwd")
    IDLE = unreal.load_object(None, "/Engine/Tutorial/SubEditors/TutorialAssets/Character/Tutorial_Idle.Tutorial_Idle")
    CIT = [c for c in (eal.load_blueprint_class("/Game/Characters/NPCs/Citizens/BP_Citizen_%d" % i) for i in range(1, 6)) if c]
    ex = L(HA + GAP + RW + 400, 9000); exit_pt = eas.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(ex[0], ex[1], gz(*ex) + 100), unreal.Rotator(0, 0, 0))
    exit_pt.set_actor_label("M10 Yard Exit"); exit_pt.tags = ["M10_YardExit"]; exit_pt.set_folder_path(SET)
    def crowd(label, pa, pb, count, walking):
        a0 = L(*pa); b0 = L(*pb)
        p = eas.spawn_actor_from_class(unreal.DPCitizenPath, unreal.Vector(a0[0], a0[1], gz(*a0) + 20), unreal.Rotator(0, 0, 0)); p.set_actor_label(label); p.set_folder_path(SET)
        sp = p.get_editor_property("spline"); sp.clear_spline_points(False)
        for q in (a0, b0): sp.add_spline_point(unreal.Vector(q[0], q[1], gz(*q) + 20), unreal.SplineCoordinateSpace.WORLD, False)
        sp.update_spline()
        for k, v in (("citizen_count", count), ("citizen_classes", CIT), ("walk_animation", WALK), ("idle_animation", IDLE), ("keep_right", 60.0 if walking else 0.0), ("stand_still", not walking),
                     ("show_only_during_missions", ["M10"]), ("flee_on_story_flag", "M10_SkulkerSeen"), ("flee_to_tag", "M10_YardExit"), ("stay_during_cutscenes", True), ("active_distance", 9000.0)):
            p.set_editor_property(k, v)
    crowd("Yard Night Watchman", (2150, -2650), (2160, -2600), 1, False)
    crowd("Yard Passers-by", (HA + min(GAP, 600) * 0.5, -3200), (HA + min(GAP, 600) * 0.5, 3200), 2, True)
    piece("Parked Pickup (stand-in)", HA - 800, -HB - 700, 0, 460, 200, 150, "Green"); crowd("Yard Pair by the Pickup", (HA - 800, -HB - 1100), (HA - 700, -HB - 1100), 2, False)
    # ---------------- cutscenes at the yard
    ghost_cdo = unreal.get_default_object(eal.load_blueprint_class("/Game/AI/Evil/GenericGhost/BP_GenericGhost")); GHOST = ghost_cdo.mesh.get_skeletal_mesh_asset().get_path_name().split(".")[0]; GS = ghost_cdo.mesh.relative_scale3d.x
    jack_bp = next((str(a.package_name) for a in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path("/Game/Characters", recursive=True) if str(a.asset_name) == "BP_Jack"), None)
    jc = unreal.get_default_object(eal.load_blueprint_class(jack_bp)) if jack_bp else None
    JACK = jc.mesh.get_skeletal_mesh_asset().get_path_name().split(".")[0] if jc and jc.mesh.get_skeletal_mesh_asset() else None; JS = jc.mesh.relative_scale3d.x if jc else 1.0
    janims = [p.split(".")[0] for p in eal.list_assets("/Game/Characters/Jack/Animations", recursive=True)] if eal.does_directory_exist("/Game/Characters/Jack/Animations") else []
    def pick(words): return next((p for wd in words for p in janims if wd in p.lower() and "montage" not in p.lower()), None)
    J_IDLE, J_WALK = pick(("idle", "stand")), pick(("walk", "run"))
    FEN, PHA = "/Game/Characters/danny/DannyFenton/DannyFenton1", "/Game/Characters/danny/DannyPhantom/DannyPhantom"
    FA, PA = "/Game/Characters/danny/DannyFenton/Animations/", "/Game/Characters/danny/DannyPhantom/Animations/"
    def tall(path, sc):
        sk_ = eal.load_asset(path); b = sk_.get_bounds(); return (b.origin.z + b.box_extent.z) * sc
    DH = tall(FEN, 0.7212); GH = tall(GHOST, GS * 1.5)
    MY = cine.MESH_YAW
    def face(frm, to): return cine.look((*frm, 0), (*to, 0))[0] + MY
    def stand(S, b, pos, yaw, t0=0.0, t1=None): S.transform(b, [(t0, *pos, yaw, 0), (t1 or S.T, *pos, yaw, 0)])
    def try_anim(S, b, path, t0, t1):
        if path and eal.does_asset_exist(path):
            try: S.anim(b, path, t0, t1)
            except Exception as e_: print("   anim skipped:", path.split("/")[-1], str(e_)[:60])
    def at(a, b, z=0.0): x, y = L(a, b); return (x, y, gz(x, y) + z)
    def cam(a, b, up, back_from=None): x, y = L(a, b); return (x, y, gz(x, y) + up)
    # 1. The Collector: a small ghost runs through the yard and is netted from the crane
    m = marks_of(LINES_COLL); S = cine.Scene("LS_M10_Collector", m[-1] + 1.2, CS[:-1])
    small = S.person("Small Ghost", GHOST, GS * 0.55); skb = S.person("Skulker (stand-in)", GHOST, GS * 1.5); netp = S.prop("Net", "Sphere", MAT + "White")
    g0, g1 = at(1500, -400, 90.0), at(-700, 300, 90.0); sp0 = (PERCH[0], PERCH[1], PERCH_Z); sp1 = at(-1300, 200, 0.0)
    S.transform(small, [(0.0, *g0, face(g0[:2], g1[:2]), 0), (m[1], *g1, face(g0[:2], g1[:2]), 0), (S.T, *g1, face(g0[:2], g1[:2]), 0)])
    S.transform(skb, [(0.0, *sp0, face(sp0[:2], g1[:2]), 0), (m[1], *sp0, face(sp0[:2], g1[:2]), 0), (m[2], *sp1, face(sp1[:2], g1[:2]), 0), (S.T, *sp1, face(sp1[:2], g1[:2]), 0)])
    S.transform(netp, [(0.0, *cine.AWAY, 0, 0), (m[1] - 0.5, sp0[0], sp0[1], sp0[2] + 150.0, 0, 0), (m[1], g1[0], g1[1], g1[2] + 20.0, 0, 0), (S.T, g1[0], g1[1], g1[2] + 20.0, 0, 0)], scale=(1.6, 1.6, 1.3))
    S.cuts([S.shot("Cam 1 the yard", cam(2600, -2200, 650), (g1[0], g1[1], g1[2] + 60), 0.0, m[1], 24.0, pos2=cam(2400, -2000, 600), min_view=900),
            S.shot("Cam 2 Skulker on the crane", cam(-800, -900, 300), (sp0[0], sp0[1], sp0[2] + GH * 0.6), m[1], m[2], 28.0, min_view=GH * 1.6),
            S.shot("Cam 3 Skulker", cam(-300, -400, GH * 0.75), (sp1[0], sp1[1], sp1[2] + GH * 0.7), m[2], S.T, 35.0, min_view=GH * 1.1)])
    S.fade([(0.0, 1), (0.8, 0), (S.T - 0.8, 0), (S.T, 1)]); S.save()
    # 2. The Hunt Is On: the yard lamps die, he is on the crane, Dad asleep by the van, Danny answers
    m = marks_of(LINES_HUNT); S = cine.Scene("LS_M10_HuntIsOn", m[-1] + 1.0, CS[:-1])
    skb = S.person("Skulker (stand-in)", GHOST, GS * 1.5); d = S.person("Danny (Phantom)", PHA, 0.7212)
    sp = (PERCH[0], PERCH[1], PERCH_Z); dp = at(-200, 0, 130.0); vl = van.get_actor_location() if van else unreal.Vector(*at(1700, 900))
    stand(S, skb, sp, face(sp[:2], dp[:2])); stand(S, d, dp, face(dp[:2], sp[:2])); try_anim(S, d, PA + "FlyIdle", 0.0, S.T)
    S.cuts([S.shot("Cam 1 the yard goes dark", cam(HA + 1800, -HB - 1200, 1300), (CX, CY, GZ + 200), 0.0, 3.0, 20.0, pos2=cam(HA + 1600, -HB - 1000, 1200), min_view=2500),
            S.shot("Cam 2 Skulker on the crane", cam(-1000, -700, 400), (sp[0], sp[1], sp[2] + GH * 0.6), 3.0, m[1], 28.0, min_view=GH * 1.6),
            S.shot("Cam 3 Dad asleep", (vl.x + A[0] * 500 + B[0] * 500, vl.y + A[1] * 500 + B[1] * 500, vl.z + 180), (vl.x, vl.y, vl.z + 110), m[1], m[2], 28.0, min_view=320),
            S.shot("Cam 4 Danny answers", cam(250, -350, DH * 0.85 + 130), (dp[0], dp[1], dp[2] + DH * 0.55), m[2], S.T, 35.0, min_view=DH * 1.0)])
    S.fade([(0.0, 1), (0.6, 0), (S.T - 0.5, 0), (S.T, 1)]); S.save()
    # 3. Trophy: Dad thinks his net cannon scared it off; last shot: a broken piece of the hunter's armour, glowing, and a voice
    m = marks("M10_Escaped"); S = cine.Scene("LS_M10_Trophy", m[-1] + 1.5, CS[:-1])
    fd = S.person("Danny", FEN, 0.7212); scr = S.prop("Dropped armour piece (stand-in)", "Cube", MAT + "Green")
    dpos = at(-200, -300); j0 = (vl.x, vl.y, vl.z); j1 = at(100, -200); spos = at(-900, -700, 8.0)
    stand(S, fd, dpos, face(dpos[:2], j1[:2])); try_anim(S, fd, FA + "Breathing_Idle", 0.0, S.T)
    S.transform(scr, [(0.0, *spos, 20.0, 0), (S.T, *spos, 20.0, 0)], scale=(0.22, 0.32, 0.05))
    if JACK:
        jk = S.person("Jack", JACK, JS); S.transform(jk, [(0.0, *j0, face(j0[:2], j1[:2]), 0), (2.2, *j1, face(j0[:2], j1[:2]), 0), (2.5, *j1, face(j1[:2], dpos[:2]), 0), (S.T, *j1, face(j1[:2], dpos[:2]), 0)])
        try_anim(S, jk, J_WALK, 0.0, 2.2); try_anim(S, jk, J_IDLE, 2.2, S.T)
    mid = ((dpos[0] + j1[0]) / 2, (dpos[1] + j1[1]) / 2, (dpos[2] + j1[2]) / 2)
    S.cuts([S.shot("Cam 1 Jack runs in", cam(900, -1400, 220), (j1[0], j1[1], j1[2] + DH * 0.6), 0.0, m[1], 28.0, min_view=DH * 1.4),
            S.shot("Cam 2 Danny", cam(300, -900, DH * 0.8), (dpos[0], dpos[1], dpos[2] + DH * 0.65), m[1], m[2], 35.0, min_view=DH * 0.95),
            S.shot("Cam 3 father and son", cam(700, -1300, DH * 0.85), (mid[0], mid[1], mid[2] + DH * 0.6), m[2], m[3], 28.0, min_view=DH * 1.3),
            S.shot("Cam 4 the armour piece", (spos[0] + 120.0, spos[1] + 140.0, spos[2] + 70.0), spos, m[3], S.T, 50.0, pos2=(spos[0] + 80.0, spos[1] + 100.0, spos[2] + 50.0), min_view=40)])
    S.fade([(0.0, 1), (0.5, 0), (S.T - 1.2, 0), (S.T, 1)]); S.save()
    print("yard: %d set pieces, trees cleared %d, moved %s" % (n[0], gone, moved), "| perch z %.0f, Danny height %.0f, Skulker height %.0f" % (PERCH_Z, DH, GH))
    print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))

# ================================================================== FENTON WORKS: Jack in the kitchen
elif name == "FentonWorks":
    jacks = [a for a in eas.get_all_level_actors() if "jack" in a.get_actor_label().lower() or a.get_class().get_name().startswith("BP_Jack")]
    for a in jacks:
        om = None
        try: om = [str(x) for x in a.get_editor_property("only_during_missions")]
        except Exception: pass
        print("  Jack actor:", a.get_actor_label(), a.get_class().get_name(), "only during:", om, "hidden:", a.is_hidden_ed() if hasattr(a, "is_hidden_ed") else "?", "at", a.get_actor_location())
    src = next((a for a in jacks if isinstance(a, unreal.DPStoryNPC) and a.get_actor_label() != "M10 Jack"), None)
    kz, _ = floor_z(8712.0, -112.0, 200.0, -200.0); kz = kz if kz is not None else -27.0
    j = acts.get("M10 Jack")
    if not j and src: j = eas.duplicate_actor(src, w, unreal.Vector(0, 0, 0))
    if not j:
        cls = eal.load_blueprint_class(next(str(a.package_name) for a in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path("/Game/Characters", recursive=True) if str(a.asset_name) == "BP_Jack"))
        cdo = unreal.get_default_object(cls); j = eas.spawn_actor_from_class(unreal.DPStoryNPC, unreal.Vector(8712.0, -22.0, kz + 92.0), unreal.Rotator(0, 0, 180))
        mm = j.get_editor_property("mesh"); mm.set_skeletal_mesh_asset(cdo.mesh.get_skeletal_mesh_asset())
        for k in ("relative_location", "relative_rotation", "relative_scale3d"): mm.set_editor_property(k, cdo.mesh.get_editor_property(k))
        janims = [p.split(".")[0] for p in eal.list_assets("/Game/Characters/Jack/Animations", recursive=True)] if eal.does_directory_exist("/Game/Characters/Jack/Animations") else []
        idle = next((p for p in janims if "idle" in p.lower() and "montage" not in p.lower()), None)
        if idle: j.set_editor_property("idle_animation", eal.load_asset(idle))
    j.modify(); j.set_actor_label("M10 Jack"); j.set_folder_path("Missions/M10"); acts["M10 Jack"] = j
    j.set_actor_location(unreal.Vector(8712.0, -22.0, kz + 92.0), False, False); j.set_actor_rotation(unreal.Rotator(0, 0, 180), False)
    j.set_editor_property("only_during_missions", ["M9", "M10", "M11", "M12"])
    it = j.get_editor_property("interactable"); it.set_editor_property("interact_tag", "NoTalk"); it.set_editor_property("only_during_objective", True)
    jl = j.get_actor_location()
    dad = acts.get("M10 Dad Talk")
    if dad: dad.modify(); dad.set_actor_location(unreal.Vector(jl.x - 110.0, jl.y, jl.z + 8.0), False, False)
    car = next((a for a in eas.get_all_level_actors() if isinstance(a, unreal.DPInteractPoint) and "car" in str(a.get_components_by_class(unreal.DPInteractableComponent)[0].get_editor_property("prompt_text")).lower()), None)
    if car:
        car.modify(); car.set_actor_location(unreal.Vector(jl.x - 110.0, jl.y - 90.0, jl.z + 8.0), False, False)
        om = [str(x) for x in car.get_editor_property("only_during_missions")]
        print("  car talk moved beside Jack:", car.get_actor_label(), "| only during:", om)
    print("Fenton Works: Jack in the kitchen at (%.0f, %.0f, %.0f) during M9 to M12, Dad talk moved: %s" % (jl.x, jl.y, jl.z, bool(dad)), "| save_map:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))

# ================================================================== NASTY BURGER: Dash and Paulina by the booth
elif name == "NastyBurger":
    FZ = -174.0
    def npc(label, mesh, anim, scale, loc, look_at):
        a = acts.get(label) or eas.spawn_actor_from_class(unreal.DPStoryNPC, unreal.Vector(*loc), unreal.Rotator(0, 0, 0))
        a.modify(); a.set_actor_label(label); a.set_folder_path("Missions/M10"); a.set_actor_location(unreal.Vector(*loc), False, False)
        a.set_actor_rotation(unreal.Rotator(0, 0, math.degrees(math.atan2(look_at[1] - loc[1], look_at[0] - loc[0]))), False)
        m = a.get_editor_property("mesh"); m.set_skeletal_mesh_asset(eal.load_asset(mesh)); m.set_editor_property("override_materials", [])
        m.set_editor_property("relative_scale3d", unreal.Vector(scale, scale, scale)); m.set_editor_property("relative_rotation", unreal.Rotator(0, 0, -90)); m.set_editor_property("relative_location", unreal.Vector(0, 0, -90))
        if eal.does_asset_exist(anim): a.set_editor_property("idle_animation", eal.load_asset(anim))
        a.set_editor_property("only_during_missions", ["M10"])
        i = a.get_editor_property("interactable"); i.set_editor_property("interact_tag", "NoTalk"); i.set_editor_property("only_during_objective", True)
        return a
    booth = (300.0, 40.0)
    npc("M10 Dash", "/Game/Characters/Dash/SK_Dash", "/Game/Characters/Dash/Animations/Dash_Idle", 1.1, (720.0, -250.0, FZ + 92.0), booth)
    npc("M10 Paulina", "/Game/Characters/Paulina/SK_Paulina", "/Game/Characters/Paulina/Animations/Paulina_Idle", 1.0, (800.0, -110.0, FZ + 92.0), booth)
    print("Nasty Burger: Dash and Paulina placed by the booth during M10 | save_map:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/NastyBurger/NastyBurger"))
