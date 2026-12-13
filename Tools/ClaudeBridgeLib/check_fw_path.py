"""Checks a walking path from the lab talk spot to the Fenton Works front door (run a few seconds after playtest_fixes_dec12.py)."""
import unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
door = next((a for a in eas.get_all_level_actors() if "DP_WayOut" in [str(t) for t in a.tags]), None)
mom = next((a for a in eas.get_all_level_actors() if a.get_actor_label().startswith("M4") and "Mom" in a.get_actor_label()), None)
if door and mom:
    p = unreal.NavigationSystemV1.find_path_to_location_synchronously(w, mom.get_actor_location(), door.get_actor_location())
    print("lab -> door path:", p.is_valid() if p else None, "partial:", p.is_partial() if p else None, "length:", int(p.get_path_length()) if p else 0)
    print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
else:
    print("missing:", "door" if not door else "", "lab spot" if not mom else "")
