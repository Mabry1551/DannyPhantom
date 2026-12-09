"""Places the bus stop outside Casper High (on the bus-loop curb beside the front walk), points it at the existing
BP_TeleportZone so it reuses that zone's destination, and adds the 'Catch the bus' step to M1. Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
MAP = "/Game/ThirdPerson/Maps/CasperHigh/Casper_High"
FZ = -174.45
if les.is_in_play_in_editor():
    raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if w.get_name() != "Casper_High":
    les.load_level(MAP)
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
actors = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
zone = next(a for a in eas.get_all_level_actors() if a.get_class().get_name() == "BP_TeleportZone_C")
stop = actors.get("Bus Stop")
if not stop:
    stop = eas.spawn_actor_from_class(unreal.DPBusStop, unreal.Vector(860, -5170, FZ), unreal.Rotator(0, 0, 180))
    stop.set_actor_label("Bus Stop"); stop.set_folder_path("School/Exterior/Front")
stop.set_actor_location(unreal.Vector(860, -5170, FZ), False, False)
stop.set_actor_rotation(unreal.Rotator(0, 0, 180), False)      # sign faces the school; the bus drives west along the loop
stop.set_editor_property("exit_zone", zone)
stop.set_editor_property("level_name", "OpenWorldMap")
stop.set_editor_property("bus_stop_offset", unreal.Vector(0, 400, -1))
stop.set_editor_property("drive_distance", 6000.0)
stop.set_editor_property("not_yet_dialogue", "BusStop_NotYet")
stop.get_editor_property("bus_root").set_editor_property("relative_location", unreal.Vector(0, 400, -1))
cam = stop.get_editor_property("camera")
cam.set_editor_property("relative_location", unreal.Vector(-640, -420, 230))
cam.set_editor_property("relative_rotation", unreal.Rotator(0, -5.7, 43.2))   # (roll, pitch, yaw)
M = lambda n: eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + n)
for comp, mat in (("bus_body", "Yellow"), ("bus_windows", "Glass"), ("bus_wheels_front", "Asphalt"), ("bus_wheels_rear", "Asphalt"),
                  ("sign_pole", "Metal"), ("sign_plate", "White")):
    stop.get_editor_property(comp).set_material(0, M(mat))
print("bus stop at", stop.get_actor_location(), "exit zone:", zone.get_actor_label(), zone.get_editor_property("LevelName"), zone.get_editor_property("Location"))
print("save_map:", unreal.EditorLoadingAndSavingUtils.save_map(w, MAP))

# the "not yet" line
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue")
names = [str(n) for n in unreal.DataTableFunctionLibrary.get_data_table_row_names(dt)]
if "BusStop_NotYet_1" not in names:
    before = dt.export_to_csv_string().splitlines()
    ok = unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + ['BusStop_NotYet_1,"Danny","None","Not yet. I still have things to do here.","0.000000","None"']))
    after = dt.export_to_csv_string().splitlines()
    if not ok or after[:len(before)] != before or len(after) != len(before) + 1:
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before))
        raise RuntimeError("dialogue import did not round-trip; table restored")
    print("dialogue row added, saved:", eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))

# M1: "Catch the bus home" before "Head home to Fenton Works"
da = eal.load_asset("/Game/Missions/Act1/DA_M1_ANormalDay")
objs = list(da.get_editor_property("objectives"))
if not any(str(o.get_editor_property("target_tag")) == "BusStop" for o in objs):
    i = next(n for n, o in enumerate(objs) if o.get_editor_property("type") == unreal.DPObjectiveType.REACH_MAP)
    o = unreal.DPObjective()
    o.set_editor_property("text", unreal.Text("Catch the bus home"))
    o.set_editor_property("type", unreal.DPObjectiveType.INTERACT)
    o.set_editor_property("target_tag", "BusStop")
    objs.insert(i, o)
    da.set_editor_property("objectives", objs)
    print("mission saved:", eal.save_asset("/Game/Missions/Act1/DA_M1_ANormalDay", only_if_is_dirty=False))
for i, o in enumerate(da.get_editor_property("objectives")):
    g = o.get_editor_property
    print(i, "|", g("text"), "|", g("type"), "|", g("target_tag"))
