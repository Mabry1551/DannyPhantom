"""Fenton Works: gives Jazz, Maddie and Jack two or three places each to move between (the first pass found only one each,
because the furniture is joined into big meshes with no names). Spots are found by tracing for clear floor near
hand-picked room positions. Safe to run again (replaces only its own 'Routine ...' points)."""
import math, unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(); assert w.get_name() == "FentonWorks", w.get_name()
TT = unreal.TraceTypeQuery.TRACE_TYPE_QUERY1
def hit(a, b):
    h = unreal.SystemLibrary.line_trace_single(w, a, b, TT, False, [], unreal.DrawDebugTrace.NONE, True)
    t = h.to_tuple() if h else None
    return t if t and t[0] else None
def clear_floor(x, y, z):
    """floor point near (x, y) at about height z with 45 cm of room on every side, or None."""
    for r in (0, 60, 120, 180, 240, 300):
        for k in range(1 if r == 0 else 8):
            px, py = x + r * math.cos(k * math.pi / 4), y + r * math.sin(k * math.pi / 4)
            d = hit(unreal.Vector(px, py, z + 140), unreal.Vector(px, py, z - 160))
            if not d or abs(d[4].z - z) > 120: continue
            f = d[4]; mid = unreal.Vector(f.x, f.y, f.z + 90)
            if hit(unreal.Vector(f.x, f.y, f.z + 20), unreal.Vector(f.x, f.y, f.z + 170)): continue          # something low overhead
            if any(hit(mid, unreal.Vector(mid.x + 45 * math.cos(j * math.pi / 2), mid.y + 45 * math.sin(j * math.pi / 2), mid.z)) for j in range(4)): continue
            return f
    return None
PLAN = {"Jazz":   [("kitchen", 8797, -260, -36), ("bedroom", 8600, 380, 359), ("living room", 7000, -500, -27)],
        "Maddie": [("kitchen", 8895, -116, -36), ("lab", 10150, -1990, -317)],
        "Jack":   [("lab", 9950, -1500, -317), ("living room", 7150, -150, -27), ("garage", 10587, -2400, -797)]}
for a in list(eas.get_all_level_actors()):
    if a.get_actor_label().startswith("Routine ") and isinstance(a, unreal.TargetPoint): eas.destroy_actor(a)
made = {}
for who, rooms in PLAN.items():
    pts = []
    for room, x, y, z in rooms:
        f = clear_floor(x, y, z)
        if not f: print("  no clear floor for", who, room, "near", (x, y, z)); continue
        t = eas.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(f.x, f.y, f.z + 2), unreal.Rotator(0, 0, 0))
        t.set_actor_label("Routine %s %s" % (who, room)); t.set_folder_path("Routine"); pts.append(t)
        print("  %s %s at (%d, %d, %d)" % (who, room, f.x, f.y, f.z))
    made[who] = pts
r = next(a for a in eas.get_all_level_actors() if isinstance(a, unreal.DPHouseRoutine))
members = list(r.get_editor_property("members"))
for m in members:
    p = m.get_editor_property("who"); name = p.get_actor_label() if p else "?"
    key = next((k for k in made if k.lower() in name.lower()), None)
    if key: m.set_editor_property("spots", made[key])
    print("  member", name, "->", key, len(made.get(key, [])), "spots")
r.modify(); r.set_editor_property("members", members)
chars = [(a.get_actor_label(), a.get_class().get_name()) for a in eas.get_all_level_actors() if isinstance(a, unreal.Character)]
print("characters in the house:", chars)
print("saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))

# the mission's own copies of Mom and Dad stand in for the routine ones, so the routine ones step out of the way then
AWAY = {"Maddie": ["M3", "M4", "M5", "M10"], "Jack": ["M3", "M4", "M5", "M9", "M10", "M11", "M12"]}
members = list(r.get_editor_property("members"))
for m in members:
    name = m.get_editor_property("who").get_actor_label()
    key = next((k for k in AWAY if k in name), None)
    if key: m.set_editor_property("away_missions", AWAY[key]); print("  ", name, "steps aside during", AWAY[key])
r.modify(); r.set_editor_property("members", members)
print("saved again:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))
