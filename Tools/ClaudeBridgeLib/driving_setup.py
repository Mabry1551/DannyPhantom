"""Sets up driving: the input files for the car, its few lines of dialogue, the mission steps where the car is locked,
and the family car parked at the Fenton Works kerb in the open world with a "bring the car home" marker beside it.
Safe to run again (it reuses what exists). Loads the open world."""
import math, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
tools = unreal.AssetToolsHelpers.get_asset_tools()
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"

# ---------------------------------------------------------------- input
A = "/Game/ThirdPerson/Input/Actions/"; V = unreal.InputActionValueType
def action(name, kind):
    if not eal.does_asset_exist(A + name):
        a = tools.create_asset(name, A[:-1], unreal.InputAction, None); a.set_editor_property("value_type", kind); print("made", name, eal.save_asset(A + name, only_if_is_dirty=False))
    return eal.load_asset(A + name)
acts = {n: action("IA_Drive_" + n, k) for n, k in (("Throttle", V.AXIS1D), ("Brake", V.AXIS1D), ("Steer", V.AXIS1D), ("SteerLeft", V.BOOLEAN), ("SteerRight", V.BOOLEAN), ("Handbrake", V.BOOLEAN))}
IMC = "/Game/ThirdPerson/Input/IMC_Driving"
if not eal.does_asset_exist(IMC): tools.create_asset("IMC_Driving", "/Game/ThirdPerson/Input", unreal.InputMappingContext, None)
imc = eal.load_asset(IMC)
def K(n):
    k = unreal.Key(); k.set_editor_property("key_name", n); return k
have = {(m.get_editor_property("action").get_name() if m.get_editor_property("action") else None, str(m.get_editor_property("key").get_editor_property("key_name"))) for m in imc.get_editor_property("default_key_mappings").get_editor_property("mappings")}
WANT = (("Throttle", ("Gamepad_RightTriggerAxis", "W", "Up")), ("Brake", ("Gamepad_LeftTriggerAxis", "S", "Down")), ("Steer", ("Gamepad_LeftX",)),
        ("SteerLeft", ("A", "Left")), ("SteerRight", ("D", "Right")), ("Handbrake", ("Gamepad_FaceButton_Bottom", "SpaceBar")))
for n, keys in WANT:
    for k in keys:
        if (acts[n].get_name(), k) not in have: imc.map_key(acts[n], K(k))
print("driving controls:", sorted((m.get_editor_property("action").get_name(), str(m.get_editor_property("key").get_editor_property("key_name"))) for m in imc.get_editor_property("default_key_mappings").get_editor_property("mappings")), "saved:", eal.save_asset(IMC, only_if_is_dirty=False))

# ---------------------------------------------------------------- dialogue (original lines)
NEW = [("Car_Ghost", [("Danny", "Ghost hands go straight through the wheel. I'd better be human for this.")]),
       ("Car_Locked", [("Danny", "Not this time. I need to do this part on foot.")]),
       ("Car_NotYet", [("Danny", "Dad would notice if the car moved. Maybe once things calm down around here.")]),
       ("Car_Home", [("Danny", "There. Back where Dad parked it, and nobody saw a thing.")])]
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue"); before = dt.export_to_csv_string().splitlines()
def row(key, who, line): return '%s,"%s","None","%s","0.000000","None"' % (key, who, line)
got = {l.split(",")[0] for l in before}
add = [row("%s_%d" % (k, i + 1), who, line) for k, lines in NEW for i, (who, line) in enumerate(lines) if "%s_%d" % (k, i + 1) not in got]
if add:
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add)); after = dt.export_to_csv_string().splitlines()
    if after[:len(before)] != before or len(after) != len(before) + len(add):
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
    print("dialogue rows added:", len(add), eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))

# ---------------------------------------------------------------- steps where the car stays parked
LOCK = {"DA_M8_ConcertInThePark": ("M5_Ember", "M8_Speaker", "M8_EmberPhase1", "M8_EmberPhase3", "M8_EmberCapture"),
        "DA_M10_TheHunter": ("M10_Ambush", "M10_FirstShot", "M10_Skirmish", "M10_Van", "M10_VanDoor", "M10_VanRide", "M10_GenStart", "M10_LampTested", "M10_CannonTest", "M10_WentGhost", "M10_HuntIsOn", "M10_Skulker", "M10_SkulkerCapture", "M10_Trophy")}
for name, tags in LOCK.items():
    p = "/Game/Missions/Act1/" + name; m = eal.load_asset(p); objs = list(m.get_editor_property("objectives")); n = 0
    for o in objs:
        want = str(o.get_editor_property("target_tag")) in tags
        if o.get_editor_property("no_driving") != want: o.set_editor_property("no_driving", want)
        n += want
    m.set_editor_property("objectives", objs); print(name, "steps with the car locked:", n, "of", len(objs), "saved:", eal.save_asset(p, only_if_is_dirty=False))

# ---------------------------------------------------------------- the family car at the Fenton Works kerb
les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap"); w = ues.get_editor_world()
WP = unreal.WorldPartitionBlueprintLibrary; descs = list(WP.get_actor_descs())
door_d = next(d for d in descs if str(d.label) == "Fenton Works Front Door")
dc = ((door_d.bounds.min.x + door_d.bounds.max.x) / 2, (door_d.bounds.min.y + door_d.bounds.max.y) / 2)
near = [d.guid for d in descs if d.native_class and "Landscape" not in d.native_class.get_name() and "HLOD" not in d.native_class.get_name()
        and (d.bounds.max.x - d.bounds.min.x) < 30000 and d.bounds.max.x > dc[0] - 6000 and d.bounds.min.x < dc[0] + 6000 and d.bounds.max.y > dc[1] - 6000 and d.bounds.min.y < dc[1] + 6000]
WP.load_actors(near + [d.guid for d in descs if d.native_class and d.native_class.get_name() in ("DPTrafficLane", "VehDrivableCar", "VehCarHomeSpot")])
allc = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
door = allc["Fenton Works Front Door"].get_actor_location()
S = unreal.SplineCoordinateSpace.WORLD; best = None
for a in eas.get_all_level_actors():
    if isinstance(a, unreal.DPTrafficLane):
        sp = a.get_editor_property("spline"); p = sp.find_location_closest_to_world_location(door, S); d = math.hypot(p.x - door.x, p.y - door.y)
        if best is None or d < best[0]: best = (d, a, sp, p, sp.find_direction_closest_to_world_location(door, S))
dist, lane, sp, pt, dr = best
L = math.hypot(dr.x, dr.y); fx, fy = dr.x / L, dr.y / L; rx, ry = -fy, fx
p0 = sp.get_location_at_spline_point(0, S); length = sp.get_spline_length(); along0 = (pt.x - p0.x) * fx + (pt.y - p0.y) * fy
solid = []
for a in eas.get_all_level_actors():
    lab = a.get_actor_label(); cn = a.get_class().get_name()
    if cn in ("DPRoad", "DPJunction", "DPTrafficLane", "DPCitizenPath", "VehDrivableCar", "VehCarHomeSpot") or "Landscape" in cn or lab.startswith(("Town Tree",)) and False: continue
    o, e = a.get_actor_bounds(False)
    if max(e.x, e.y) < 3000 and (e.x + e.y) > 1: solid.append((lab, o, e))
def clear(x, y):
    for lab, o, e in solid:
        if abs(x - o.x) < e.x + 330 and abs(y - o.y) < e.y + 330 and o.z - e.z < pt.z + 300: return lab
    return None
spot = None
for k in (0, 1, -1, 2, -2, 3, -3, 4, -4):
    al = along0 + k * 650.0
    if al < 1100 or al > length - 1100: continue
    x, y = p0.x + fx * al + rx * 205.0, p0.y + fy * al + ry * 205.0
    blocker = clear(x, y)
    if not blocker: spot = (x, y, al); break
    print("  spot", k, "is taken by", blocker)
if not spot: raise RuntimeError("no clear kerb space near Fenton Works")
x, y, al = spot; z = sp.get_location_at_distance_along_spline(al, S).z; yaw = math.degrees(math.atan2(fy, fx))
car = allc.get("Family Car (drivable)") or eas.spawn_actor_from_class(unreal.VehDrivableCar, unreal.Vector(x, y, z + 105.0), unreal.Rotator(0, 0, yaw))
car.set_actor_label("Family Car (drivable)"); car.set_actor_location(unreal.Vector(x, y, z + 105.0), False, False); car.set_actor_rotation(unreal.Rotator(0, 0, yaw), False); car.set_folder_path("Roads/Drivable")
car.set_editor_property("car_id", "FamilyCar"); car.set_editor_property("required_mission", "M4")
hx, hy = x + rx * 175.0 + fx * 120.0, y + ry * 175.0 + fy * 120.0
home = allc.get("Car Home Spot") or eas.spawn_actor_from_class(unreal.VehCarHomeSpot, unreal.Vector(hx, hy, z + 60.0), unreal.Rotator(0, 0, 0))
home.set_actor_label("Car Home Spot"); home.set_actor_location(unreal.Vector(hx, hy, z + 60.0), False, False); home.set_folder_path("Roads/Drivable"); home.set_editor_property("car_id", "FamilyCar")
home.get_editor_property("post").set_material(0, eal.load_asset("/Game/Materials/Placeholder/MI_PH_Yellow"))
print("family car at (%d, %d, %d) facing %d, %d cm from the front door, on %s; home marker beside it" % (x, y, z + 105, yaw, math.hypot(x - door.x, y - door.y), lane.get_actor_label()))
print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
