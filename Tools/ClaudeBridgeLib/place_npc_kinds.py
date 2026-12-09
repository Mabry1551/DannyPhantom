"""Uses the NPC kinds from make_npcs: townspeople kinds on every open-world route, and student routes in and around
Casper High. Run with the level you want open; it handles whichever of the two maps is loaded. Safe to run again."""
import sys, importlib, unreal
sys.path.insert(0, unreal.Paths.project_saved_dir() + "ClaudeBridge/lib")
N = importlib.reload(sys.modules["make_npcs"]) if "make_npcs" in sys.modules else importlib.import_module("make_npcs")
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
walk = unreal.load_object(None, "/Engine/Tutorial/SubEditors/TutorialAssets/Character/Tutorial_Walk_Fwd.Tutorial_Walk_Fwd")
idle = unreal.load_object(None, "/Engine/Tutorial/SubEditors/TutorialAssets/Character/Tutorial_Idle.Tutorial_Idle")
if w.get_name() == "OpenWorldMap":
    WP = unreal.WorldPartitionBlueprintLibrary
    WP.load_actors([d.guid for d in WP.get_actor_descs() if d.native_class and d.native_class.get_name() == "DPCitizenPath"])
    n = 0
    for a in eas.get_all_level_actors():
        if isinstance(a, unreal.DPCitizenPath):
            a.modify(); a.set_editor_property("citizen_classes", N.CITIZENS); n += 1
    print("open world routes using the five townspeople kinds:", n)
    print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
elif w.get_name() == "Casper_High":
    import school_common as S; importlib.reload(S)
    for a in eas.get_all_level_actors():
        if str(a.get_folder_path()).startswith("School/Students"): eas.destroy_actor(a)
    Z = S.FZ - 40.0        # just under the floor top, so the walkers' ground check starts below the invisible ceiling
    ROUTES = [("Main Hall", [(16, 14), (16, 46), (16, 78)], 5), ("North Hall", [(3, 83), (28, 83), (53, 83)], 4), ("Cross Hall", [(21.5, 43), (38, 43), (54, 43)], 3),
              ("Front Walk", [(16, -11), (16, -1.2)], 2), ("Front Lawn", [(2, -5.5), (13, -5.5), (19, -8.5), (30, -9.5), (54, -9.5)], 4), ("Lobby", [(10, 6), (16, 9), (22, 6)], 2)]
    people = 0
    for label, pts, count in ROUTES:
        p0 = unreal.Vector(S.UX(pts[0][0]), S.UY(pts[0][1]), Z)
        a = eas.spawn_actor_from_class(unreal.DPCitizenPath, p0, unreal.Rotator(0, 0, 0))
        a.set_actor_label("Student Route - " + label); a.set_folder_path("School/Students")
        sp = a.get_editor_property("spline"); sp.clear_spline_points(False)
        for x, y in pts: sp.add_spline_point(unreal.Vector(S.UX(x), S.UY(y), Z), unreal.SplineCoordinateSpace.WORLD, False)
        for i in range(len(pts)): sp.set_spline_point_type(i, unreal.SplinePointType.LINEAR, False)
        sp.update_spline()
        a.set_editor_property("citizen_count", count); a.set_editor_property("citizen_classes", N.STUDENTS)
        a.set_editor_property("walk_animation", walk); a.set_editor_property("idle_animation", idle)
        a.set_editor_property("keep_right", 55.0); a.set_editor_property("active_distance", 6000.0)
        a.set_editor_property("pause_every", unreal.Vector2D(6, 18)); a.set_editor_property("pause_for", unreal.Vector2D(3, 9))
        people += count
    print("student routes:", len(ROUTES), "students:", people)
    print("saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, S.MAP))
else:
    raise RuntimeError("open the open world or Casper High first: " + w.get_name())
print("dirty left:", [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()][:8], len(unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()))
