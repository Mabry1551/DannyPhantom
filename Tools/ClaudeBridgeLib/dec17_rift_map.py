"""Dec 17, stage D item 4a: places the rift behind Sam's house in OpenWorldMap (always loaded, so the map pop-up and
the waypoint can find it from anywhere), tagged M10b_RiftSpot. Behind = on the far side of the house from its front
door point, on open ground. Returns to the map that was open. Safe to run again (moves the one it placed)."""
import math, unreal
eal = unreal.EditorAssetLibrary; eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
WP = unreal.WorldPartitionBlueprintLibrary; ELS = unreal.EditorLoadingAndSavingUtils
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
came_from = ues.get_editor_world().get_path_name().split(".")[0]
if ues.get_editor_world().get_name() != "OpenWorldMap":
    assert not ELS.get_dirty_map_packages(), "unsaved map"
    les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap")
else: came_from = "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"
w = ues.get_editor_world()
descs = WP.get_actor_descs()
house = next((d for d in descs if str(d.label) == "BP_SamsHouse"), None); assert house, "no BP_SamsHouse"
hb = house.bounds; hc = (hb.min + hb.max) * 0.5; he = (hb.max - hb.min) * 0.5
print("Sam's house centre", round(hc.x), round(hc.y), "half size", round(he.x), round(he.y), round(he.z))
near = lambda d, r: abs(((d.bounds.min + d.bounds.max) * 0.5).x - hc.x) < r and abs(((d.bounds.min + d.bounds.max) * 0.5).y - hc.y) < r
WP.load_actors([d.guid for d in descs if near(d, 4500) or str(d.label) in ("Sam's House Door", "M10b Rift")])
acts = list(eas.get_all_level_actors())
old_rift = [a for a in acts if a.get_actor_label() == "M10b Rift"]
door = next((a for a in acts if a.get_actor_label() == "Sam's House Door"), None)
front = door.get_actor_location() if door else None
if front is None: raise RuntimeError("no Sam's House Door point")
away = unreal.Vector(hc.x - front.x, hc.y - front.y, 0.0); away = away * (1.0 / max(1.0, away.length()))
side = unreal.Vector(-away.y, away.x, 0.0)
reach = abs(away.x) * he.x + abs(away.y) * he.y          # house half-depth along that direction
def ground(x, y):
    hit = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, hc.z + he.z + 2000), unreal.Vector(x, y, hc.z - he.z - 3000), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, old_rift, unreal.DrawDebugTrace.NONE, True)
    if not hit: return (None, None)
    t = hit.to_tuple(); return (t[4].z, t[9]) if t[0] else (None, None)
def clear(p):          # nothing in a 2 m box around the spot, 0.5 to 3.5 m up
    for dz in (60.0, 180.0, 320.0):
        for dx, dy in ((0, 0), (150, 0), (-150, 0), (0, 150), (0, -150)):
            a = unreal.Vector(p.x, p.y, p.z + dz); b = unreal.Vector(p.x + dx + 1, p.y + dy + 1, p.z + dz)
            h = unreal.SystemLibrary.line_trace_single(w, a, b, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, old_rift, unreal.DrawDebugTrace.NONE, True)
            if h and h.to_tuple()[0]: return False
    return True
best = None; cands = []
# all round the house: trace in from beyond the lot at chest height to find its outside wall, then look for open
# ground (not road or pavement) a few metres out; the spot most directly behind the house (away from its door) wins
for k in range(36):
    ang = math.radians(k * 10.0); d = unreal.Vector(math.cos(ang), math.sin(ang), 0.0)
    far = unreal.Vector(hc.x + d.x * 3500, hc.y + d.y * 3500, hc.z - he.z + 150)
    hit = unreal.SystemLibrary.line_trace_single(w, far, unreal.Vector(hc.x, hc.y, far.z), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, old_rift, unreal.DrawDebugTrace.NONE, True)
    if not (hit and hit.to_tuple()[0] and hit.to_tuple()[9] and "SamsHouse" in hit.to_tuple()[9].get_actor_label()): continue
    wall = hit.to_tuple()[4]
    for back in (200.0, 300.0, 400.0, 550.0):
        x = wall.x + d.x * back; y = wall.y + d.y * back
        z, what = ground(x, y); lab = what.get_actor_label() if what else ""
        if z is None or any(t in lab.lower() for t in ("road", "street", "sidewalk", "lane", "crosswalk", "pavement")): continue
        pt = unreal.Vector(x, y, z)
        if clear(pt): cands.append((d.x * away.x + d.y * away.y, pt, lab, k * 10)); break
cands.sort(key=lambda c: -c[0])
print("open spots round the house (behind-ness, angle, ground):", [(round(c[0], 2), c[3], c[2]) for c in cands[:8]])
if cands: best = cands[0][1]; away = unreal.Vector(best.x - hc.x, best.y - hc.y, 0.0); away = away * (1.0 / away.length()); side = unreal.Vector(-away.y, away.x, 0.0)
assert best, "no clear ground behind Sam's house"
rift = next((a for a in acts if a.get_actor_label() == "M10b Rift"), None) or eas.spawn_actor_from_class(unreal.DPRift, best, unreal.Rotator(0, 0, 0))
yaw = math.degrees(math.atan2(-away.y, -away.x))          # its face toward the house (where Danny comes from)
rift.modify()          # (without this a move of an existing actor is not saved)
rift.set_actor_location_and_rotation(best, unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw), False, False)
rift.set_actor_label("M10b Rift"); rift.set_folder_path("Missions/M10b"); rift.tags = ["M10b_RiftSpot"]
rift.set_editor_property("is_spatially_loaded", False)
print("rift at", round(best.x), round(best.y), round(best.z), "yaw", round(yaw), "| front door point", round(front.x), round(front.y))
import sys, importlib
sys.path.insert(0, unreal.Paths.project_saved_dir() + "ClaudeBridge/lib"); import snap; importlib.reload(snap)
cam = best + away * 700.0 + side * 300.0 + unreal.Vector(0, 0, 350)
f = rift.get_actor_forward_vector(); p = best
print(snap.shots([("rift_back", (p.x - f.x * 550, p.y - f.y * 550, p.z + 200), (p.x, p.y, p.z + 160)), ("rift_front", (p.x + f.x * 450, p.y + f.y * 450, p.z + 220), (p.x, p.y, p.z + 160))], bias=1.5))
#print(snap.shots([("rift_samshouse", (cam.x, cam.y, cam.z), (best.x, best.y, best.z + 150)), ("rift_samshouse_far", (best.x + away.x * 1800 + 900, best.y + away.y * 1800 + 900, best.z + 1500), (hc.x, hc.y, hc.z))]))
print("saved:", ELS.save_dirty_packages(True, True))
les.load_level(came_from)
