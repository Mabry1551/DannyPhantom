"""Ambience areas (lab, gym, park, and the two concerts) and the bus driver's line for ghost Danny.
Handles whichever map is loaded. Safe to run again. Sound names are listed in Tools/Audio/README_audio_names.txt."""
import unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue")
before = dt.export_to_csv_string().splitlines()
new = ['BusStop_Ghost_1,"Bus Driver","None","A ghost! Get away from my bus!","0.000000","None"', 'BusStop_Ghost_2,"Danny","None","Right. Ghost. I should change back first.","0.000000","None"']
have = {l.split(",")[0] for l in before}; add = [l for l in new if l.split(",")[0] not in have]
if add:
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add))
    after = dt.export_to_csv_string().splitlines()
    if after[:len(before)] != before or len(after) != len(before) + len(add):
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
    print("dialogue rows added:", len(add), eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
def area(label, loc, ext, sound, missions=(), mute=False, priority=0):
    a = acts.get(label) or eas.spawn_actor_from_class(unreal.DPAmbienceArea, unreal.Vector(*loc), unreal.Rotator(0, 0, 0))
    a.set_actor_label(label); a.set_actor_location(unreal.Vector(*loc), False, False); a.set_folder_path("Audio")
    a.get_editor_property("box").set_box_extent(unreal.Vector(*ext))
    for k, v in (("sound_name", sound), ("only_during_missions", list(missions)), ("mute_music", mute), ("priority", priority)): a.set_editor_property(k, v)
    print("  area:", label, "->", sound, list(missions), "music off" if mute else "")
if w.get_name() == "FentonWorks":
    area("Ambience - Lab", (9700.0, -2300.0, -450.0), (1800, 1800, 600), "Amb_Lab")
    print("saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))
elif w.get_name() == "Casper_High":
    area("Ambience - Gym", (3200.0, 2300.0, 270.0), (1400, 1700, 450), "Amb_Gym")
    area("Ambience - Gym Concert (M5)", (3200.0, 2300.0, 270.0), (1400, 1700, 450), "Amb_Concert", ["M5"], True, 1)
    print("saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/CasperHigh/Casper_High"))
elif w.get_name() == "OpenWorldMap":
    area("Ambience - Park", (-39500.0, -43500.0, 400.0), (3300, 2900, 800), "Amb_Park")
    area("Ambience - Park Concert (M8)", (-39500.0, -43500.0, 400.0), (3300, 2900, 800), "Amb_Concert", ["M8"], True, 1)
    print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
