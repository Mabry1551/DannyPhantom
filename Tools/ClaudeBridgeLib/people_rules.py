"""People and ghost Danny: talk points for people stop working while he is a ghost, Jazz gets small talk and runs
from the ghost like Mom and Dad, and Sam and Tucker say goodbye and walk out of the front door after the concert talk.
Loads each map in turn. Safe to run again. All lines are original."""
import unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
NEW = [("Jazz_Chat1", [("Jazz", "You look tired, little brother. Are you sleeping at all?"), ("Danny", "Define sleeping.")]),
       ("Jazz_Chat2", [("Jazz", "If Mom and Dad start on about ghosts at dinner again, I'm eating in my room.")]),
       ("Jazz_Chat3", [("Jazz", "I'm reading about how teenagers hide stress. No reason. Completely unrelated to you.")]),
       ("Jazz_Chat4", [("Jazz", "Whatever is going on with you lately, you can tell me. I mean it."), ("Danny", "I know, Jazz. Thanks.")]),
       ("M5_Bye", [("Sam", "A concert at school? This I have to see. We'll meet you there, Danny."), ("Tucker", "Don't be late. I'm saving you a spot near the snacks.")])]
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue"); before = dt.export_to_csv_string().splitlines()
def row(key, who, line): return '%s,"%s","None","%s","0.000000","None"' % (key, who, line)
have = {l.split(",")[0] for l in before}
add = [row("%s_%d" % (k, i + 1), who, line) for k, lines in NEW for i, (who, line) in enumerate(lines) if "%s_%d" % (k, i + 1) not in have]
if add:
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add)); after = dt.export_to_csv_string().splitlines()
    if after[:len(before)] != before or len(after) != len(before) + len(add):
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
    print("dialogue rows added:", len(add), eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))
m5 = eal.load_asset("/Game/Missions/Act1/DA_M5_EmbersConcert"); objs = list(m5.get_editor_property("objectives")); objs[0].set_editor_property("dialogue_on_start", "M5_Bye"); m5.set_editor_property("objectives", objs)
print("M5 goodbye line set:", eal.save_asset("/Game/Missions/Act1/DA_M5_EmbersConcert", only_if_is_dirty=False))
WORDS = ("talk", "check", "sit down", "report", "try sam", "find tucker", "speak")
for path in ("/Game/ThirdPerson/Maps/NastyBurger/NastyBurger", "/Game/ThirdPerson/Maps/CasperHigh/Casper_High", "/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap", "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"):
    les.load_level(path); w = ues.get_editor_world(); wp = w.get_name() == "OpenWorldMap"
    if wp:
        WP = unreal.WorldPartitionBlueprintLibrary; WP.load_actors([d.guid for d in WP.get_actor_descs() if d.native_class and d.native_class.get_name() in ("DPInteractPoint", "DPStoryNPC")])
    n = 0
    for a in eas.get_all_level_actors():
        if isinstance(a, unreal.DPInteractPoint):
            c = a.get_components_by_class(unreal.DPInteractableComponent)[0]
            if any(wd in str(c.get_editor_property("prompt_text")).lower() for wd in WORDS) and not c.get_editor_property("not_as_ghost"): a.modify(); c.set_editor_property("not_as_ghost", True); n += 1
        elif isinstance(a, unreal.DPStoryNPC):
            c = a.get_editor_property("interactable")
            if not c.get_editor_property("not_as_ghost"): a.modify(); c.set_editor_property("not_as_ghost", True); n += 1
    msg = "%s: %d talk points now refuse ghost Danny" % (w.get_name(), n)
    if w.get_name() == "FentonWorks":
        acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
        door = next((a for a in eas.get_all_level_actors() if isinstance(a, unreal.DPLevelDoor)), None)
        if door and "DP_WayOut" not in [str(t) for t in door.tags]: door.modify(); door.tags = list(door.tags) + ["DP_WayOut"]
        jazz = next((a for a in eas.get_all_level_actors() if a.get_class().get_name().startswith("BP_Jazz")), None)
        watch = next((a for a in eas.get_all_level_actors() if isinstance(a, unreal.DPGhostFormWatcher)), None)
        if jazz and watch:
            t = list(watch.get_editor_property("targets"))
            if jazz not in t: watch.modify(); watch.set_editor_property("targets", t + [jazz])
        if jazz:
            l = jazz.get_actor_location(); p = acts.get("Jazz Chat") or eas.spawn_actor_from_class(unreal.DPInteractPoint, l, unreal.Rotator(0, 0, 0))
            p.set_actor_label("Jazz Chat"); p.set_actor_location(unreal.Vector(l.x, l.y, l.z + 10), False, False); p.set_folder_path("People")
            c = p.get_components_by_class(unreal.DPInteractableComponent)[0]
            for k, v in (("interact_tag", "Jazz_Chat"), ("prompt_text", unreal.Text("Talk to Jazz")), ("interact_radius", 240.0), ("only_during_objective", False), ("not_as_ghost", True), ("yield_to_objectives", True), ("random_scenes", ["Jazz_Chat1", "Jazz_Chat2", "Jazz_Chat3", "Jazz_Chat4"])): c.set_editor_property(k, v)
        msg += " | way out: %s | Jazz: %s at %s | watcher: %s (%d people)" % (door.get_actor_label() if door else None, jazz.get_actor_label() if jazz else None, ("(%d, %d)" % (jazz.get_actor_location().x, jazz.get_actor_location().y)) if jazz else "-", watch.get_actor_label() if watch else None, len(watch.get_editor_property("targets")) if watch else 0)
    ok = unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True) if wp else unreal.EditorLoadingAndSavingUtils.save_map(w, path)
    print(msg, "| saved:", ok)
