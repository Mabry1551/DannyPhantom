"""Checks the baked road network without playing: lane connections, that every junction and road has its pieces,
and what stands on a carriageway. Open world, after bake_roads.py."""
import math, unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
A = list(eas.get_all_level_actors())
lanes = [a for a in A if isinstance(a, unreal.DPTrafficLane)]; juncs = [a for a in A if isinstance(a, unreal.DPJunction)]; roads = [a for a in A if isinstance(a, unreal.DPRoad)]
nxt = {l: [n for n in l.get_editor_property("next") if n] for l in lanes}
bad = [l.get_actor_label() for l in lanes if not nxt[l] or not l.get_editor_property("end_junction")]
# can a car starting anywhere reach every lane?
def reach(start):
    seen = {start}; todo = [start]
    while todo:
        for n in nxt[todo.pop()]:
            if n not in seen: seen.add(n); todo.append(n)
    return seen
least = min(len(reach(l)) for l in lanes) if lanes else 0
print("lanes: %d, with no way on: %s, fewest lanes reachable from any lane: %d of %d" % (len(lanes), bad or "none", least, len(lanes)))
ctl = {}
for j in juncs:
    c = str(j.get_editor_property("control")).split(".")[-1].split(":")[0]; ctl[c] = ctl.get(c, 0) + 1
    if j.get_editor_property("asphalt").get_instance_count() == 0 or not j.get_editor_property("incoming"): print("  junction with nothing built:", j.get_actor_label())
print("junctions:", len(juncs), ctl, "| light poles:", sum(j.get_editor_property("poles").get_instance_count() for j in juncs if "LIGHTS" in str(j.get_editor_property("control"))), "| stop signs:", sum(j.get_editor_property("signs").get_instance_count() for j in juncs))
print("road stretches: %d, asphalt pieces: %d, pavement pieces: %d, centre dashes: %d" % (len(roads), sum(r.get_editor_property("asphalt").get_instance_count() for r in roads), sum(r.get_editor_property("pavement").get_instance_count() for r in roads), sum(r.get_editor_property("lines").get_instance_count() for r in roads)))
# anything of the game's standing in a carriageway
segs = []
for r in roads:
    sp = r.get_editor_property("spline"); n = sp.get_number_of_spline_points(); a = sp.get_location_at_spline_point(0, unreal.SplineCoordinateSpace.WORLD); b = sp.get_location_at_spline_point(n - 1, unreal.SplineCoordinateSpace.WORLD); segs.append((a.x, a.y, b.x, b.y))
def d_road(x, y):
    best = 1e9
    for ax, ay, bx, by in segs:
        dx, dy = bx - ax, by - ay; L = dx * dx + dy * dy; t = 0 if L == 0 else max(0, min(1, ((x - ax) * dx + (y - ay) * dy) / L)); best = min(best, math.hypot(x - ax - dx * t, y - ay - dy * t))
    for j in juncs:
        l = j.get_actor_location(); best = min(best, max(abs(x - l.x), abs(y - l.y)))
    return best
on_road = []
for a in A:
    cn = a.get_class().get_name(); l = a.get_actor_label(); f = str(a.get_folder_path())
    if f.startswith("Roads") or "Landscape" in cn or isinstance(a, (unreal.DPTrafficLane, unreal.DPJunction, unreal.DPRoad)): continue
    if cn in ("PlayerStart", "DPBusStop", "DPLevelDoor", "DPObjectiveTrigger", "DPInteractPoint", "DPStoryNPC", "DPGhostWave", "TargetPoint", "BP_TeleportZone_C", "BPCheckpoint_C", "StaticMeshActor") or cn.startswith(("DPUpgrade", "DPHit", "DPFlood", "DPGenerator", "DPStakeout", "DPSkulker", "BP_")) or (isinstance(a, unreal.DPCitizenPath) and not l.startswith("Citizen Route")):
        loc = a.get_actor_location(); d = d_road(loc.x, loc.y)
        if d < 600.0 and abs(loc.z) < 1500: on_road.append("%s (%s) %d cm from a centre line at (%d, %d)" % (l, cn, d, loc.x, loc.y))
print("standing in a carriageway:", len(on_road))
for s in on_road[:25]: print("   ", s)
for a in A:
    if isinstance(a, unreal.DPBusStop):
        loc = a.get_actor_location(); bus = a.get_actor_transform().transform_location(a.get_editor_property("bus_stop_offset"))
        print("bus stop %s: sign %d cm from the centre line, bus %d cm (kerb is at 600), level %s" % ([str(t) for t in a.tags][-1], d_road(loc.x, loc.y), d_road(bus.x, bus.y), a.get_editor_property("level_name")))
