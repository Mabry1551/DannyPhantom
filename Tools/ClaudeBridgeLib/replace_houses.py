"""Swaps the three stand-in house Blueprints (BP_GenericHouse1/2/3, grey cubes) for the real house models, then
turns and seats every placed house: front door toward the nearest road, base on the ground where the cube's base was.
Each model is scaled to fit its cube's lot (FIT trims it a little so neighbours do not touch).
The models' front is their +Y side, the same as the Fenton Works model. Safe to run again."""
import math, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
WP = unreal.WorldPartitionBlueprintLibrary
G = unreal.DPBlueprintGraphTools
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if w.get_name() != "OpenWorldMap":
    assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
    les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap")
FIT = 0.95
# Blueprint -> (model, lot width along the street, lot depth)
PLAN = {"BP_GenericHouse1": ("BlueCornerTownhouse", 960.0, 1542.0),
        "BP_GenericHouse2": ("BlueManor", 1540.0, 1540.0),
        "BP_GenericHouse3": ("WeatherVaneHouse", 1400.0, 1437.0)}
WP.load_actors([d.guid for d in WP.get_actor_descs() if str(d.label).startswith("BP_GenericHouse")])
houses = [a for a in eas.get_all_level_actors() if a.get_actor_label().startswith("BP_GenericHouse")]
print("houses loaded:", len(houses))

# roads (middle lines) from the landscape splines, as lists of points
def read_roads():
    out = []
    for line in unreal.DPWorldTools.get_landscape_spline_segments() or []:
        out.append([tuple(float(v) for v in p.split(",")[:2]) for p in line.split("|")[3].split(";")])
    return out
roads = read_roads()
if not roads:
    WP.load_actors([d.guid for d in WP.get_actor_descs() if d.native_class and d.native_class.get_name() == "LandscapeSplineActor"])
    roads = read_roads()
print("road pieces:", len(roads))
def nearest_on_road(x, y):
    best = None
    for pts in roads:
        for (ax, ay), (bx, by) in zip(pts, pts[1:]):
            dx, dy = bx - ax, by - ay
            L = dx * dx + dy * dy
            t = 0.0 if L == 0 else max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / L))
            px, py = ax + dx * t, ay + dy * t
            d = (px - x) ** 2 + (py - y) ** 2
            if best is None or d < best[0]: best = (d, px, py)
    return best[1], best[2]

# the fit of each model to its lot
scale = {}
for bp_name, (model, lot_w, lot_d) in PLAN.items():
    mesh = eal.load_asset("/Game/Objects/Houses/New/%s/SM_%s" % (model, model))
    b = mesh.get_bounding_box()
    sc = min(lot_w / (b.max.x - b.min.x), lot_d / (b.max.y - b.min.y)) * FIT
    scale[bp_name + "_C"] = (sc, -b.min.z * sc)

# 1. where each house sits now (before the Blueprints change). A house this script already seated is left at its height.
seat = {}
for a in houses:
    o, e = a.get_actor_bounds(False)
    key = a.get_class().get_name()
    comp = a.get_components_by_class(unreal.StaticMeshComponent)[0]
    sc, lift = scale.get(key, (0.0, 0.0))
    already = sc > 0 and abs(comp.get_world_scale().x - sc) < 0.01 * sc and abs(comp.get_world_scale().y - sc) < 0.01 * sc
    al = a.get_actor_location()
    seat[a.get_actor_label()] = (al.x, al.y, (al.z - lift) if already else (o.z - e.z), already)

# 2. the Blueprints: cube -> model
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
for bp_name, (model, lot_w, lot_d) in PLAN.items():
    path = "/Game/Objects/Houses/GenericHouses/" + bp_name
    bk = "/Game/_Backups/Houses/" + bp_name
    if not eal.does_asset_exist(bk):
        print("backup", bp_name, bool(eal.duplicate_asset(path, bk)), eal.save_asset(bk, only_if_is_dirty=False))
    mesh = eal.load_asset("/Game/Objects/Houses/New/%s/SM_%s" % (model, model))
    b = mesh.get_bounding_box()
    width, depth, half_h = b.max.x - b.min.x, b.max.y - b.min.y, (b.max.z - b.min.z) / 2.0
    s = min(lot_w / width, lot_d / depth) * FIT
    bp = eal.load_asset(path)
    done = False
    for h in sds.k2_gather_subobject_data_for_blueprint(bp):
        o = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(sds.k2_find_subobject_data_from_handle(h))
        if isinstance(o, unreal.StaticMeshComponent) and not done:
            o.modify()
            o.set_editor_property("static_mesh", mesh)
            o.set_editor_property("override_materials", [])
            o.set_editor_property("relative_location", unreal.Vector(0, 0, 0)); o.set_editor_property("relative_rotation", unreal.Rotator(0, 0, 0))
            o.set_editor_property("relative_scale3d", unreal.Vector(s, s, s))
            done = True
    print(bp_name, "->", model, "scale %.2f" % s, "size after scale: %.0f wide, %.0f deep, %.0f tall" % (width * s, depth * s, 2 * half_h * s), "| compiled:", G.compile_blueprint(bp), "saved:", eal.save_asset(path, only_if_is_dirty=False))

# 3. every placed house: face the nearest road, base where the cube's base was
turned = 0
for a in houses:
    x, y, base, already = seat[a.get_actor_label()]
    key = a.get_class().get_name()
    if key not in scale: continue
    s, lift = scale[key]
    rx, ry = nearest_on_road(x, y)
    yaw = math.degrees(math.atan2(ry - y, rx - x)) - 90.0          # the model's front is +Y
    if abs(yaw / 90.0 - round(yaw / 90.0)) < 0.12: yaw = round(yaw / 90.0) * 90.0     # square up the nearly-square ones
    a.modify()
    a.set_actor_rotation(unreal.Rotator(0, 0, yaw), False)
    a.set_actor_location(unreal.Vector(x, y, base + lift), False, False)
    turned += 1
print("houses turned and seated:", turned)
print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
for lab in ("BP_GenericHouse57", "BP_GenericHouse22", "BP_GenericHouse117", "BP_GenericHouse64", "BP_GenericHouse85"):
    a = next(h for h in houses if h.get_actor_label() == lab)
    o, e = a.get_actor_bounds(False)
    print(lab, "mesh", a.get_components_by_class(unreal.StaticMeshComponent)[0].static_mesh.get_name(), "yaw %.0f" % a.get_actor_rotation().yaw, "size (%.0f, %.0f, %.0f)" % (2 * e.x, 2 * e.y, 2 * e.z), "base z %.0f (was %.0f)" % (o.z - e.z, seat[lab][2]))
