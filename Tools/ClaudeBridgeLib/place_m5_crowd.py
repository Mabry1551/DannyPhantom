"""The concert crowd: during M5 the hallway students are away and three rows of students stand in the gym facing
the stage; when the fight starts they run out of the south doors. Also keeps Mom and Dad in the lab through M5.
Handles whichever of Casper High / Fenton Works is loaded. Safe to run again."""
import sys, importlib, unreal
sys.path.insert(0, unreal.Paths.project_saved_dir() + "ClaudeBridge/lib")
N = importlib.reload(sys.modules["make_npcs"]) if "make_npcs" in sys.modules else importlib.import_module("make_npcs")
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
if w.get_name() == "Casper_High":
    import school_common as S; importlib.reload(S)
    walk = unreal.load_object(None, "/Engine/Tutorial/SubEditors/TutorialAssets/Character/Tutorial_Walk_Fwd.Tutorial_Walk_Fwd")
    idle = unreal.load_object(None, "/Engine/Tutorial/SubEditors/TutorialAssets/Character/Tutorial_Idle.Tutorial_Idle")
    n = 0
    for a in eas.get_all_level_actors():
        if isinstance(a, unreal.DPCitizenPath) and str(a.get_folder_path()) == "School/Students":
            a.modify(); a.set_editor_property("hide_during_missions", ["M5"]); n += 1
    for a in list(eas.get_all_level_actors()):
        if str(a.get_folder_path()) == "School/Students/Concert": eas.destroy_actor(a)
    ember = acts["M5 Ember"].get_actor_location()
    def point(label, loc, tag):
        t = eas.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(*loc), unreal.Rotator(0, 0, 0)); t.set_actor_label(label); t.set_folder_path("School/Students/Concert"); t.tags = [tag]
    point("M5 Stage (crowd faces this)", (ember.x, ember.y, ember.z), "M5_Stage")
    point("M5 Crowd Exit", (3200.0, 430.0, S.FZ + 90.0), "M5_CrowdExit")
    Z = S.FZ - 40.0
    rows = [(ember.y - 800.0, 7), (ember.y - 1060.0, 7), (ember.y - 1320.0, 7)]
    for i, (y, count) in enumerate(rows):
        a = eas.spawn_actor_from_class(unreal.DPCitizenPath, unreal.Vector(2500.0, y, Z), unreal.Rotator(0, 0, 0))
        a.set_actor_label("Concert Crowd Row %d" % (i + 1)); a.set_folder_path("School/Students/Concert")
        sp = a.get_editor_property("spline"); sp.clear_spline_points(False)
        for x in (2500.0 + i * 60.0, 3900.0 - (2 - i) * 60.0): sp.add_spline_point(unreal.Vector(x, y, Z), unreal.SplineCoordinateSpace.WORLD, False)
        sp.update_spline()
        for k, v in (("citizen_count", count), ("citizen_classes", N.STUDENTS), ("walk_animation", walk), ("idle_animation", idle), ("keep_right", 0.0), ("stand_still", True),
                     ("face_tag", "M5_Stage"), ("show_only_during_missions", ["M5"]), ("flee_on_story_flag", "M5_FightStarted"), ("flee_to_tag", "M5_CrowdExit"), ("active_distance", 8000.0)):
            a.set_editor_property(k, v)
    print("hallway routes away during M5:", n, "| crowd rows:", len(rows), "students:", sum(c for _, c in rows), "| stage at (%.0f, %.0f)" % (ember.x, ember.y))
    print("saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, S.MAP))
elif w.get_name() == "FentonWorks":
    for l in ("M3 Maddie", "M3 Jack"):
        a = acts[l]; m = [str(x) for x in a.get_editor_property("only_during_missions")]
        if "M5" not in m: a.modify(); a.set_editor_property("only_during_missions", m + ["M5"])
        print(l, "is there during", [str(x) for x in a.get_editor_property("only_during_missions")])
    print("saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))
else:
    raise RuntimeError("open Casper High or Fenton Works: " + w.get_name())
