"""Five ghost-chase side events on busy sidewalks of the open world (folder Dec13b). Safe to run again."""
import unreal
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
WP = unreal.WorldPartitionBlueprintLibrary
def run(count=5):
    if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if w.get_name() != "OpenWorldMap":
        assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
        les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap")
    ROUTES = ("Citizen Route 02A", "Citizen Route 05A", "Citizen Route 08A", "Citizen Route 11A", "Citizen Route 14A")[:count]
    WP.load_actors([d.guid for d in WP.get_actor_descs() if str(d.label) in ROUTES or str(d.label).startswith("Side Event - Ghost Chase")])
    acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
    for i, rl in enumerate(ROUTES, 1):
        rp = acts[rl]; sp = rp.get_editor_property("spline"); mid = sp.get_location_at_distance_along_spline(sp.get_spline_length() * 0.5, unreal.SplineCoordinateSpace.WORLD)
        label = "Side Event - Ghost Chase %d" % i
        ev = acts.get(label) or eas.spawn_actor_from_class(unreal.DPGhostChaseEvent, unreal.Vector(mid.x, mid.y, mid.z), unreal.Rotator(0, 0, 0))
        ev.set_actor_label(label); ev.set_folder_path("Dec13b/Side Events")
        ev.set_editor_property("look_from", rp)
        print(label, "at", (round(mid.x), round(mid.y)), "look from", rl)
    print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
