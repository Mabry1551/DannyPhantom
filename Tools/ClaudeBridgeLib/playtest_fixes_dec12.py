"""Playtest fixes, 12 Dec (run after build b820 or later, with Play stopped). Fenton Works: make the walkable area cover the
whole house (lab, stairs, ground floor) so Sam and Tucker can walk from the lab to the front door when they leave,
then report whether a path from the lab to the door exists. Changes only the nav bounds volume and saves the map."""
import unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map changes"
MAP = "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"
les.load_level(MAP); w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
house = (8239.0, -917.0, 473.0), (2600.0, 2700.0, 1500.0)          # house mesh bounds, with room for the sub-basement and roof
navs = [a for a in eas.get_all_level_actors() if isinstance(a, unreal.NavMeshBoundsVolume)]
nav = navs[0] if navs else eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(*house[0]), unreal.Rotator(0, 0, 0))
o, e = nav.get_actor_bounds(False)
print("nav volumes:", len(navs), "before: centre", [int(v) for v in (o.x, o.y, o.z)], "half", [int(v) for v in (e.x, e.y, e.z)])
covers = all(abs(c - oc) + hc <= he + 1 for c, hc, oc, he in zip(house[0], house[1], (o.x, o.y, o.z), (e.x, e.y, e.z)))
if not covers:
    nav.modify(); s = nav.get_actor_scale3d(); base = (e.x / s.x, e.y / s.y, e.z / s.z)
    nav.set_actor_location(unreal.Vector(*house[0]), False, False)
    nav.set_actor_scale3d(unreal.Vector(house[1][0] / base[0], house[1][1] / base[1], house[1][2] / base[2]))
    o, e = nav.get_actor_bounds(False); print("after: centre", [int(v) for v in (o.x, o.y, o.z)], "half", [int(v) for v in (e.x, e.y, e.z)])
unreal.SystemLibrary.execute_console_command(w, "RebuildNavigation")
door = next((a for a in eas.get_all_level_actors() if "DP_WayOut" in [str(t) for t in a.tags]), None)
mom = next((a for a in eas.get_all_level_actors() if a.get_actor_label().startswith("M4") and "Mom" in a.get_actor_label()), None)
print("way out:", door.get_actor_label() if door else None, "| lab talk spot:", mom.get_actor_label() if mom else None)
print("save_map:", unreal.EditorLoadingAndSavingUtils.save_map(w, MAP))
# the path check needs the rebuilt nav data: run lib/check_fw_path.py a few seconds later
