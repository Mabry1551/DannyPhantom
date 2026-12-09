"""Front doors you use on purpose (instead of walk-in teleport zones), the safety net under Fenton Works, and the
bus stop to Casper High in the open world. Works on whichever of Fenton Works / the open world is loaded.
The old teleport zones are left in the level but switched off by the door or bus stop. Safe to run again."""
import math, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
def spawn(cls, label, loc, yaw=0.0, folder="Doors"):
    a = acts.get(label) or eas.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(0, 0, yaw))
    a.set_actor_label(label); a.set_actor_location(unreal.Vector(*loc), False, False); a.set_actor_rotation(unreal.Rotator(0, 0, yaw), False); a.set_folder_path(folder); acts[label] = a
    return a
def door(label, loc, zone, prompt, radius=210.0):
    d = spawn(unreal.DPLevelDoor, label, loc)
    d.set_editor_property("level_name", str(zone.get_editor_property("LevelName"))); d.set_editor_property("arrival_location", str(zone.get_editor_property("Location")))
    d.set_editor_property("replaces_zone", zone)
    i = d.get_editor_property("interactable"); i.set_editor_property("prompt_text", unreal.Text(prompt)); i.set_editor_property("interact_radius", radius)
    print(label, "->", d.get_editor_property("level_name"), d.get_editor_property("arrival_location"), "| replaces", zone.get_actor_label(), "at (%.0f, %.0f, %.0f)" % loc)
    return d
zones = [a for a in eas.get_all_level_actors() if a.get_class().get_name() in ("BP_TeleportZone_C", "BP_SaveZone_C")]
if w.get_name() == "FentonWorks":
    z = next(a for a in zones if str(a.get_editor_property("LevelName")) == "OpenWorldMap")
    l = z.get_actor_location()
    door("Front Door (to the town)", (l.x + 40.0, l.y, l.z - 20.0), z, "Go outside")
    net = spawn(unreal.DPSafetyNet, "Safety Net (under the house)", (8240.0, -920.0, -1500.0), folder="Safety")
    net.get_editor_property("net").set_box_extent(unreal.Vector(4500, 4500, 200)); net.set_editor_property("fallback_tag", "FW_FrontDoor")
    print("safety net under the house at z -1500; tag FW_FrontDoor on:", [a.get_actor_label() for a in eas.get_all_level_actors() if "FW_FrontDoor" in [str(t) for t in a.tags]])
    print("saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))
elif w.get_name() == "OpenWorldMap":
    for z in zones:
        l = z.get_actor_location(); print("zone:", z.get_actor_label(), z.get_class().get_name(), "(%.0f, %.0f, %.0f)" % (l.x, l.y, l.z), z.get_editor_property("LevelName"), z.get_editor_property("Location"))
    fw = next((a for a in zones if "Fenton" in str(a.get_editor_property("LevelName"))), None)
    if fw:
        l = fw.get_actor_location()
        door("Fenton Works Front Door", (l.x, l.y, l.z), fw, "Go into Fenton Works", radius=260.0)
    ch = next((a for a in zones if "Casper" in str(a.get_editor_property("LevelName"))), None)
    if ch:
        l = ch.get_actor_location()
        roads = [[tuple(float(v) for v in p.split(",")[:3]) for p in line.split("|")[3].split(";")] for line in unreal.DPWorldTools.get_landscape_spline_segments() or []]
        best = None
        for pts in roads:
            for a, b in zip(pts, pts[1:]):
                dx, dy = b[0] - a[0], b[1] - a[1]; L = dx * dx + dy * dy
                t = 0.0 if L == 0 else max(0.0, min(1.0, ((l.x - a[0]) * dx + (l.y - a[1]) * dy) / L))
                q = (a[0] + dx * t, a[1] + dy * t, a[2] + (b[2] - a[2]) * t); d = math.hypot(q[0] - l.x, q[1] - l.y)
                if best is None or d < best[0]: best = (d, q, math.atan2(dy, dx))
        d, q, ang = best
        # the sign stands on the sidewalk on the zone's side of the road; the bus drives along the road (the actor's X)
        sx, sy = l.x - q[0], l.y - q[1]; n = math.hypot(sx, sy) or 1.0
        px, py = -math.sin(ang), math.cos(ang)                 # left of the road direction
        if px * sx + py * sy < 0: ang += math.pi; px, py = -px, -py
        sign = (q[0] + px * 840.0, q[1] + py * 840.0, q[2] + 5.0)
        stop = spawn(unreal.DPBusStop, "Bus Stop (to Casper High)", sign, math.degrees(ang), folder="Bus Stops")
        stop.set_editor_property("exit_zone", ch); stop.set_editor_property("level_name", str(ch.get_editor_property("LevelName")))
        off = unreal.Vector(0, -420, -4)
        stop.set_editor_property("bus_stop_offset", off); stop.get_editor_property("bus_root").set_editor_property("relative_location", off)
        stop.set_editor_property("drive_distance", 5000.0); stop.set_editor_property("not_yet_dialogue", "BusStop_NotYet")
        M = lambda n: eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + n)
        for comp, mat in (("bus_body", "Yellow"), ("bus_windows", "Glass"), ("bus_wheels_front", "Asphalt"), ("bus_wheels_rear", "Asphalt"), ("sign_pole", "Metal"), ("sign_plate", "White")):
            stop.get_editor_property(comp).set_material(0, M(mat))
        print("bus stop to Casper High at (%.0f, %.0f, %.0f), %.0f cm from the old zone, road %.0f cm away; arrives at %s" % (*sign, math.hypot(sign[0] - l.x, sign[1] - l.y), d, ch.get_editor_property("Location")))
    print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
else:
    raise RuntimeError("open Fenton Works or the open world first: " + w.get_name())
print("dirty left:", [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()][:6], len(unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()))
