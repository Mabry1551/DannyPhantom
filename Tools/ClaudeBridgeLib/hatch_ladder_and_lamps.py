"""Fenton Works: the two lamps added to the parents' room are taken out again; the pull-down ladder under the roof hatch stays
hidden (and not solid) until the story flag OpsCenterUnlocked, using a story-flag relay; the walkable area is rebuilt after the
furniture collision change. Safe to run again."""
import unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if w.get_name() != "FentonWorks":
    assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(); les.load_level("/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"); w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
gone = 0
for a in list(eas.get_all_level_actors()):
    if a.get_actor_label().startswith("Parents Room Lamp"): eas.destroy_actor(a); gone += 1
print("parents' room lamps removed:", gone)
ladder = [a for a in eas.get_all_level_actors() if a.get_actor_label() in ("Ops Hatch Ladder Rail", "Ops Hatch Ladder Rung")]
names = sorted({str(a.static_mesh_component.get_name()) for a in ladder})
relay = next((a for a in eas.get_all_level_actors() if a.get_actor_label() == "Ops Hatch Ladder (until unlocked)"), None) or eas.spawn_actor_from_class(unreal.DPStoryFlagRelay, ladder[0].get_actor_location(), unreal.Rotator(0, 0, 0))
relay.set_actor_label("Ops Hatch Ladder (until unlocked)"); relay.set_folder_path("OpsCenter Hatch")
for k, v in (("story_flag", "OpsCenterUnlocked"), ("targets", ladder), ("trigger_components", names), ("hide_until_flag", True), ("function_name", "None"), ("delay", 0.0)):
    relay.set_editor_property(k, v)
print("ladder pieces hidden until OpsCenterUnlocked:", len(ladder), "components named", names)
unreal.SystemLibrary.execute_console_command(w, "RebuildNavigation")
print("saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))
