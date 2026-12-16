"""Dec 14: road tunnels at the dead ends of town. Cars drive on into the dark and are gone; cars on the way back come
out of the dark. An invisible solid block stops the player going in past the mouth (it stays solid while phasing).
The dead end by Casper High keeps its turn-round. On Main St the tunnel is the road to Vlad's mansion: the existing
teleport wall stays reachable inside it and the block starts just past it.
build_bp() makes /Game/Props/RoadTunnel/BP_RoadTunnel; place(dry) puts one at each dead end (folder Dec14/Tunnels)."""
import unreal, math, importlib, sys
import prop_bp; importlib.reload(prop_bp)
eal = unreal.EditorAssetLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
WP = unreal.WorldPartitionBlueprintLibrary
BP = "/Game/Props/RoadTunnel/BP_RoadTunnel"
W, H, L, T, HW = 1000.0, 750.0, 2800.0, 150.0, 1200.0       # inside half width, inside height, length, wall, headwall half width
TOP = H + 550.0
CURTAIN = 500.0        # past this the tunnel is solid black
MOUTH = 500.0          # mouth is this far past the dead-end junction's centre
LANE_IN = 1200.0       # lanes run this far into the dark
KEEP = "Junction - Casper Rd (dead end)@-18200"            # by Casper High: cars still turn round here
F = "Dec14/Tunnels"

DARK = "/Game/Props/RoadTunnel/M_TunnelDark"

def dark_material():
    """Pure black that the town's fog does not tint (the fog turned plain black surfaces purple)."""
    mel = unreal.MaterialEditingLibrary
    if eal.does_asset_exist(DARK): m = eal.load_asset(DARK)
    else: m = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_TunnelDark", "/Game/Props/RoadTunnel", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    for k in ("use_translucency_vertex_fog", "compute_fog_per_pixel", "apply_cloud_fogging"):
        try: m.set_editor_property(k, False)
        except Exception as e: print("dark material:", k, e)
    mel.delete_all_material_expressions(m)
    one = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 100); one.set_editor_property("r", 1.0)
    black = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -300, 0); black.set_editor_property("constant", unreal.LinearColor(0, 0, 0, 1))
    mel.connect_material_property(black, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(one, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(m); eal.save_asset(DARK, only_if_is_dirty=False)
    return m

def build_bp():
    C = "/Game/Materials/Placeholder/MI_PH_Concrete"; G = "/Game/Materials/Placeholder/MI_PH_Grass"
    TR = "/Game/Materials/Placeholder/MI_PH_Trim"; A = "/Game/Materials/Placeholder/MI_PH_Asphalt"
    dark_material(); K = DARK
    b = prop_bp.box
    parts = [
        b("Headwall_L", -120, 0, -HW, -W, 0, TOP, C), b("Headwall_R", -120, 0, W, HW, 0, TOP, C), b("Headwall_Top", -120, 0, -W, W, H, TOP, C),
        b("Coping", -170, 0, -HW - 50, HW + 50, TOP, TOP + 60, TR),
        b("Jamb_L", -150, -120, -W - 70, -W, 0, H + 70, TR), b("Jamb_R", -150, -120, W, W + 70, 0, H + 70, TR), b("Header", -150, -120, -W - 70, W + 70, H, H + 70, TR),
        b("Wall_L", 0, L + 300, -W - T, -W, 0, TOP, C), b("Wall_R", 0, L + 300, W, W + T, 0, TOP, C),
        b("Roof", 0, L, -W, W, H, H + T, C), b("Fill", 0, L + 300, -W, W, H + T, TOP, C), b("EndCap", L, L + 300, -W, W, 0, H + T, C),
        b("Grass_Top", 0, L + 300, -W - T, W + T, TOP, TOP + 40, G),
        b("Road_Mouth", -170, 250, -W, W, -3, 2, A, collision=False),
        b("Dark_L", 60, L, -W, -W + 5, 0, H, K, collision=False), b("Dark_R", 60, L, W - 5, W, 0, H, K, collision=False),
        b("Dark_Ceiling", 60, L, -W, W, H - 5, H, K, collision=False), b("Dark_Floor", 250, L, -W, W, 0, 16, K, collision=False),
        b("Dark_End", L - 5, L, -W, W, 0, H, K, collision=False),
        b("Dark_Curtain", CURTAIN, CURTAIN + 5, -W, W, 0, H, K, collision=False),     # hides whatever is further in (rising ground, cars)
    ]
    return prop_bp.make_bp(BP, parts)

def _world():
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if w.get_name() != "OpenWorldMap":
        assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
        les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap"); w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    return w

def place(dry=True):
    if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
    w = _world()
    descs = WP.get_actor_descs()
    WP.load_actors([d.guid for d in descs if (d.native_class and d.native_class.get_name() in ("DPTrafficLane", "DPJunction")) or str(d.label) in ("BP_TeleportZone4", "PlayerStart4")])
    ends = [((dd.bounds.min.x + dd.bounds.max.x) / 2, (dd.bounds.min.y + dd.bounds.max.y) / 2) for dd in descs if "(dead end)" in str(dd.label)]
    def cen(dd): return ((dd.bounds.min.x + dd.bounds.max.x) / 2, (dd.bounds.min.y + dd.bounds.max.y) / 2)
    WP.load_actors([dd.guid for dd in descs if (str(dd.label).startswith("Town Tree") or str(dd.label) == "Money - near VladsMansion") and any(math.hypot(cen(dd)[0] - x, cen(dd)[1] - y) < 5000 for x, y in ends)])
    solid = [(dd.bounds, str(dd.label)) for dd in descs if str(dd.label).startswith(("BP_GenericHouse", "Town Tree", "BP_SamsHouse", "Parked Car")) or "House" in str(dd.label)]
    acts = eas.get_all_level_actors()
    mine = {a.get_actor_label(): a for a in acts if str(a.get_folder_path()).startswith(F)}
    ignore = list(mine.values())
    def ground(x, y):
        hit = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, 4000), unreal.Vector(x, y, -4000), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, ignore, unreal.DrawDebugTrace.NONE, True)
        if hit is None: return (None, "-")
        t = hit.to_tuple(); who = next((x for x in t if isinstance(x, unreal.Actor)), None)
        return (t[4].z, who.get_actor_label() if who else "-") if t[0] else (None, "-")
    tz = next((a for a in acts if a.get_actor_label() == "BP_TeleportZone4"), None)
    boxes = []; report = []
    for j in [a for a in acts if a.get_class().get_name() == "DPJunction"]:
        arms = j.get_editor_property("arm_directions")
        if len(arms) != 1: continue
        J = j.get_actor_location(); key = "%s@%d" % (j.get_actor_label(), J.x)
        if key == KEEP: report.append("kept turn-round: %s" % key); continue
        d = unreal.Vector(-arms[0].x, -arms[0].y, 0); s = unreal.Vector(-d.y, d.x, 0)        # into the tunnel; sideways
        def at(fwd, side=0.0, z=0.0): return unreal.Vector(J.x + d.x * (MOUTH + fwd) + s.x * side, J.y + d.y * (MOUTH + fwd) + s.y * side, z)
        gz, under = ground(J.x, J.y)
        gz = gz if gz is not None else J.z
        yaw = math.degrees(math.atan2(d.y, d.x)); street = str(j.get_actor_label()).replace("Junction - ", "").replace(" (dead end)", "")
        # terrain across the footprint (to spot a tunnel left floating or buried)
        samples = []
        for fx in (0, L / 2, L + 300):
            for sy in (-HW, 0, HW):
                p = at(fx, sy); z, who = ground(p.x, p.y); samples.append(None if z is None else int(z - gz))
        # what else stands in the footprint
        hits = []
        lo = at(-170, -HW - 50); hi = at(L + 300, HW + 50)
        x0, x1 = sorted((lo.x, hi.x)); y0, y1 = sorted((lo.y, hi.y))
        for dd in descs:
            nc = dd.native_class.get_name() if dd.native_class else "?"
            if nc in ("Landscape", "LandscapeStreamingProxy", "LandscapeSplineActor", "DPTrafficLane", "DPJunction", "DPRoad", "WorldPartitionHLOD", "DPZoneArea") or str(dd.label).startswith("Tunnel"): continue
            b = dd.bounds
            if (b.max.x - b.min.x) > 30000 or (b.max.y - b.min.y) > 30000: continue
            if b.max.x > x0 and b.min.x < x1 and b.max.y > y0 and b.min.y < y1: hits.append(str(dd.label))
        report.append("%s: yaw %d ground %d (on %s) terrain rel %s | in the way: %s" % (street, yaw, gz, under, samples, hits))
        lanes_in = [l for l in j.get_editor_property("incoming") if l]
        lanes_out = []
        for l in [a for a in acts if a.get_class().get_name() == "DPTrafficLane"]:
            sp = l.get_editor_property("spline"); p0 = sp.get_location_at_spline_point(0, unreal.SplineCoordinateSpace.WORLD)
            if l not in lanes_in and math.hypot(p0.x - J.x, p0.y - J.y) < 1400 and str(l.get_editor_property("street")) == str(lanes_in[0].get_editor_property("street")): lanes_out.append(l)
        report.append("    lanes in %s out %s" % ([l.get_actor_label() for l in lanes_in], [l.get_actor_label() for l in lanes_out]))
        block_from = 250.0
        if street == "Main St" and tz:
            tp = tz.get_actor_location(); block_from = (tp.x - J.x) * d.x + (tp.y - J.y) * d.y - MOUTH + 400.0
            report.append("    mansion teleport wall is %d cm inside; block starts at %d" % (block_from - 400, block_from))
            ps = next((a for a in acts if a.get_actor_label() == "PlayerStart4"), None)
            if ps:
                fx, sy = ((ps.get_actor_location().x - J.x) * d.x + (ps.get_actor_location().y - J.y) * d.y - MOUTH, 0)
                if fx > -200:
                    np_ = at(-650, -350); z, _ = ground(np_.x, np_.y)
                    report.append("    move the arrival spot from the mansion (PlayerStart4) out of the dark to the tunnel mouth, facing town")
                    if not dry: ps.set_actor_location(unreal.Vector(np_.x, np_.y, (z if z is not None else gz) + 100), False, False); ps.set_actor_rotation(unreal.Rotator(0, 0, yaw + 180), False)
        # trees standing where the tunnel goes are moved just clear of it (nothing is deleted)
        def local(p): dx, dy = p.x - J.x, p.y - J.y; return (dx * d.x + dy * d.y - MOUTH, dx * s.x + dy * s.y)
        for a in [a for a in eas.get_all_level_actors() if a.get_actor_label().startswith("Town Tree") or a.get_actor_label() == "Money - near VladsMansion"]:
            fx, sy = local(a.get_actor_location())
            if a.get_actor_label().startswith("Money"):
                if street == "Main St" and -200 < fx < L + 400 and abs(sy) < HW + 100:
                    np_ = at(-400, 500); z, _ = ground(np_.x, np_.y)
                    report.append("    move %s to the front of the tunnel" % a.get_actor_label())
                    if not dry: a.set_actor_location(unreal.Vector(np_.x, np_.y, (z or gz) + 120), False, False)
                continue
            if not (-250 < fx < L + 400 and abs(sy) < HW + 150): continue
            sg = 1 if sy >= 0 else -1; spot = None
            cands = [(fx, sg * (HW + 500)), (fx, -sg * (HW + 500)), (-900, sg * (HW + 300)), (-900, -sg * (HW + 300)), (fx, sg * (HW + 900)), (fx, -sg * (HW + 900)),
                     (L + 800, sy), (L + 800, 0), (L + 800, sg * 900), (L + 800, -sg * 900), (L + 1400, sy), (fx, sg * (HW + 1500)), (fx, -sg * (HW + 1500)),
                     (L + 2000, 0), (L + 2000, 1200), (L + 2000, -1200), (-1800, sg * (HW + 300)), (-1800, -sg * (HW + 300)), (L + 2600, 0), (L + 2600, 1200), (L + 2600, -1200),
                     (L + 3200, 0), (L + 3200, 1200), (L + 3200, -1200), (L + 3800, 0), (L + 3800, 1200), (L + 3800, -1200)]
            for cf, cs in cands:
                c = at(cf, cs)
                if any(bb.min.x - 350 < c.x < bb.max.x + 350 and bb.min.y - 350 < c.y < bb.max.y + 350 and math.hypot((bb.min.x + bb.max.x) / 2 - a.get_actor_location().x, (bb.min.y + bb.max.y) / 2 - a.get_actor_location().y) > 50 for bb, lab_ in solid): continue
                spot = c; break
            if spot is None: report.append("    no clear spot for %s at %d,%d" % (a.get_actor_label(), fx, sy)); continue
            z0, _ = ground(a.get_actor_location().x, a.get_actor_location().y); z1, _ = ground(spot.x, spot.y)
            nz = a.get_actor_location().z + ((z1 - z0) if (z0 is not None and z1 is not None) else 0)
            report.append("    move %s from (%d,%d) to (%d,%d) [tunnel-local]" % (a.get_actor_label(), fx, sy, local(spot)[0], local(spot)[1]))
            solid.append((unreal.Box(unreal.Vector(spot.x - 300, spot.y - 300, 0), unreal.Vector(spot.x + 300, spot.y + 300, 1)), "moved"))
            if not dry: a.set_actor_location(unreal.Vector(spot.x, spot.y, nz), False, False)
        if dry: continue
        # the tunnel
        lab = "Tunnel - %s" % street
        t = mine.get(lab) or eas.spawn_actor_from_class(eal.load_blueprint_class(BP), at(0, 0, gz), unreal.Rotator(0, 0, yaw))
        t.set_actor_label(lab); t.set_folder_path(F); t.set_actor_location(at(0, 0, gz), False, False); t.set_actor_rotation(unreal.Rotator(0, 0, yaw), False)
        # lanes: in-lane ends deep in the dark, out-lane starts there
        for l in lanes_in:
            sp = l.get_editor_property("spline"); n = sp.get_number_of_spline_points(); e = sp.get_location_at_spline_point(n - 1, unreal.SplineCoordinateSpace.WORLD)
            side = (e.x - J.x) * s.x + (e.y - J.y) * s.y
            if not l.get_editor_property("ends_in_tunnel"):
                sp.add_spline_point(at(LANE_IN, side, e.z), unreal.SplineCoordinateSpace.WORLD, True)
                sp.set_spline_point_type(n, unreal.SplinePointType.LINEAR, True); sp.set_spline_point_type(n - 1, unreal.SplinePointType.LINEAR, True)
            l.set_editor_property("ends_in_tunnel", True)
            if street == "Main St":       # cars there are gone before the mansion arrival spot
                last = sp.get_number_of_spline_points() - 1
                sp.set_location_at_spline_point(last, at(min(LANE_IN, block_from - 1100), side, e.z), unreal.SplineCoordinateSpace.WORLD, True)
        for l in lanes_out:
            sp = l.get_editor_property("spline"); p0 = sp.get_location_at_spline_point(0, unreal.SplineCoordinateSpace.WORLD)
            side = (p0.x - J.x) * s.x + (p0.y - J.y) * s.y
            if (p0.x - J.x) * d.x + (p0.y - J.y) * d.y < MOUTH:        # not done yet
                sp.add_spline_point_at_index(at(min(LANE_IN, block_from - 1100) if street == "Main St" else LANE_IN, side, p0.z), 0, unreal.SplineCoordinateSpace.WORLD, True)
                sp.set_spline_point_type(0, unreal.SplinePointType.LINEAR, True); sp.set_spline_point_type(1, unreal.SplinePointType.LINEAR, True)
        # the solid block for the player
        c = [at(block_from, -HW - 50, gz - 100), at(L + 300, HW + 50, gz + TOP + 400)]
        boxes.append(unreal.Box(unreal.Vector(min(c[0].x, c[1].x), min(c[0].y, c[1].y), c[0].z), unreal.Vector(max(c[0].x, c[1].x), max(c[0].y, c[1].y), c[1].z)))
    if not dry:
        cb = mine.get("Tunnel Walls (invisible)") or eas.spawn_actor_from_class(unreal.DPCollisionBoxes, unreal.Vector(-40000, -40000, 0), unreal.Rotator(0, 0, 0))
        cb.set_actor_label("Tunnel Walls (invisible)"); cb.set_folder_path(F); cb.set_editor_property("boxes", boxes)
        report.append("saved: %s" % unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
    return report
