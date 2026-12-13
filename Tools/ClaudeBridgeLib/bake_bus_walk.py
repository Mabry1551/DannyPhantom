"""Bakes the route Sam and Tucker walk from the Fenton Works front door to the bus stop for Casper High.
The road paths are no longer in the map, so this follows the pavements the townspeople already walk
(Citizen Routes 06A, 04A, 05B: the south side of the main east-west road), then turns down the bus stop's own road,
keeping level with its sign. Makes or updates one actor, "M5 Walk To The Bus". Open world. Safe to run again."""
import math, unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if w.get_name() != "OpenWorldMap":
    assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
    les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap"); w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
WP = unreal.WorldPartitionBlueprintLibrary
WP.load_actors([d.guid for d in WP.get_actor_descs() if (d.native_class and d.native_class.get_name() in ("DPCitizenPath", "DPBusStop", "DPLevelDoor", "DPScriptedWalk", "LandscapeStreamingProxy"))])
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
door = next(a for a in eas.get_all_level_actors() if isinstance(a, unreal.DPLevelDoor) and "WP_ToFentonWorks" in [str(t) for t in a.tags])
stop = next(a for a in eas.get_all_level_actors() if isinstance(a, unreal.DPBusStop) and "WP_ToCasperHigh" in [str(t) for t in a.tags])
D, S = door.get_actor_location(), stop.get_actor_location()
def pave(label):
    sp = acts[label].get_editor_property("spline")
    return [(p.x, p.y) for p in (sp.get_location_at_spline_point(i, unreal.SplineCoordinateSpace.WORLD) for i in range(sp.get_number_of_spline_points()))]
def toward(p, target):       # run the pavement so that it ends nearer the target
    return p if math.dist(p[-1], target) < math.dist(p[0], target) else p[::-1]
bus = stop.get_actor_transform().transform_location(stop.get_editor_property("bus_stop_offset"))
f = stop.get_actor_forward_vector(); fx, fy = f.x, f.y
# a spot beside the sign, on the side away from where the bus pulls in
away = (S.x - bus.x, S.y - bus.y); al = math.hypot(*away) or 1.0
wait = (S.x + away[0] / al * 130.0, S.y + away[1] / al * 130.0)
# the pavement of the bus stop's road: the line through the waiting spot along the way the bus drives
def on_line(t): return (wait[0] + fx * t, wait[1] + fy * t)
r6, r4, r5 = pave("Citizen Route 06A"), pave("Citizen Route 04A"), pave("Citizen Route 05B")
r6 = toward(r6, r4[0]); r4 = toward(r4, r5[0]); r5 = toward(r5, (r5[0][0] + 1e6, r5[0][1])) if r5[0][0] < r5[-1][0] else r5[::-1]
# where route 05B comes closest to that line: the corner where they turn toward the stop
best = min(range(len(r5)), key=lambda i: abs((r5[i][0] - wait[0]) * fy - (r5[i][1] - wait[1]) * fx))
corner = r5[best]; t_corner = (corner[0] - wait[0]) * fx + (corner[1] - wait[1]) * fy
leg = [on_line(t_corner * (1.0 - k / 30.0)) for k in range(1, 31)]            # from the corner down to the sign
route = [(D.x, D.y)] + r6 + r4 + r5[:best + 1] + leg
clean = [route[0]]
for q in route[1:]:
    if math.dist(clean[-1], q) > 80.0: clean.append(q)
def ground(x, y):
    h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, 20000), unreal.Vector(x, y, -20000), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
    t = h.to_tuple() if h else None
    return t[4].z if t else 0.0
a = acts.get("M5 Walk To The Bus") or eas.spawn_actor_from_class(unreal.DPScriptedWalk, unreal.Vector(D.x, D.y, D.z), unreal.Rotator(0, 0, 0))
a.set_actor_label("M5 Walk To The Bus"); a.set_actor_location(unreal.Vector(D.x, D.y, D.z), False, False); a.set_folder_path("Missions/M5"); a.set_editor_property("is_spatially_loaded", False)
sp = a.get_editor_property("route"); sp.clear_spline_points(False)
for x, y in clean: sp.add_spline_point(unreal.Vector(x, y, ground(x, y) + 5.0), unreal.SplineCoordinateSpace.WORLD, False)
for i in range(len(clean)): sp.set_spline_point_type(i, unreal.SplinePointType.LINEAR, False)
sp.update_spline(); L = sp.get_spline_length()
gaps = sorted(((math.dist(clean[i], clean[i + 1]), i) for i in range(len(clean) - 1)), reverse=True)[:4]
print("route: %d points, %.0f m, about %.0f s at walking pace" % (len(clean), L / 100.0, L / 190.0))
print("corner at (%d, %d), %d cm from the stop; ends %d cm from the sign; longest straight stretches (cm): %s" % (corner[0], corner[1], abs(t_corner), math.dist(clean[-1], (S.x, S.y)), [(int(g), "(%d, %d)" % clean[i]) for g, i in gaps]))
print("distance of the corner from the stop's road line: %d cm" % abs((corner[0] - wait[0]) * fy - (corner[1] - wait[1]) * fx))
print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
