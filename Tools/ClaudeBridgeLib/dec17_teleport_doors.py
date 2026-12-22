"""Dec 17, item 3, step 2: an interact door (ADPLevelDoor) on every old teleport zone except the Ghost Zone's (kept,
as the plan says), set to replace that zone: while the door exists the zone is hidden and switched off when play
starts. The zones are not deleted yet (owner tests the doors first); they are moved to the folder Retired/TeleportZones.
Each door stands on the ground under the zone, leads to the same map and arrives at the same spawn. Safe to run again."""
import json, unreal
eal = unreal.EditorAssetLibrary; eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
ELS = unreal.EditorLoadingAndSavingUtils; WP = unreal.WorldPartitionBlueprintLibrary
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not ELS.get_dirty_map_packages(), "unsaved map"
came = ues.get_editor_world().get_path_name().split(".")[0]
M = "/Game/ThirdPerson/Maps/"
PATH = {"Casper_High": "CasperHigh/Casper_High", "NastyBurger": "NastyBurger/NastyBurger", "SamsHouse": "SamsHouse/SamsHouse", "VladsMansion": "VladsMansion/VladsMansion", "OpenWorldMap": "OpenWorld/OpenWorldMap"}
PROMPT = {"OpenWorldMap": "Go outside", "SamsHouse": "Go into Sam's house", "VladsMansion": "Go into Vlad's mansion", "NastyBurger": "Go into the Nasty Burger"}
zones = [z for z in json.load(open(unreal.Paths.project_saved_dir() + "ClaudeBridge/tmp/teleports.json"))["zones"] if z["map"] != "GhostZone"]
done = []
for m in sorted({z["map"] for z in zones}):
    les.load_level(M + PATH[m]); w = ues.get_editor_world()
    try:
        descs = WP.get_actor_descs(); WP.load_actors([d.guid for d in descs if "Teleport" in str(d.label) or "Door (was" in str(d.label)])
    except Exception: pass
    acts = list(eas.get_all_level_actors())
    for z in [z for z in zones if z["map"] == m]:
        zone = next((a for a in acts if a.get_actor_label() == z["label"] and a.get_class().get_name().startswith("BP_TeleportZone")), None)
        if not zone: print("  !! not found", m, z["label"]); continue
        l = zone.get_actor_location()
        hit = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(l.x, l.y, l.z + 200), unreal.Vector(l.x, l.y, l.z - 3000), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [zone], unreal.DrawDebugTrace.NONE, True)
        g = hit.to_tuple()[4].z if hit and hit.to_tuple()[0] else l.z
        label = "Door (was %s)" % z["label"]
        door = next((a for a in acts if a.get_actor_label() == label), None) or eas.spawn_actor_from_class(unreal.DPLevelDoor, unreal.Vector(l.x, l.y, g + 100), zone.get_actor_rotation())
        door.modify(); door.set_actor_location(unreal.Vector(l.x, l.y, g + 100), False, False)
        door.set_actor_label(label); door.set_folder_path("Doors")
        door.set_editor_property("level_name", z["leads"]); door.set_editor_property("arrival_location", z["arrives"]); door.set_editor_property("replaces_zone", zone)
        it = door.get_editor_property("interactable"); it.set_editor_property("prompt_text", unreal.Text(PROMPT.get(z["leads"], "Go to " + z["leads"]))); it.set_editor_property("interact_radius", 260.0)
        zone.modify(); zone.set_folder_path("Retired/TeleportZones")
        done.append((m, z["label"], z["leads"], z["arrives"], round(l.x), round(l.y), round(g)))
    print(m, "saved:", ELS.save_dirty_packages(True, True))
for d in done: print("  door:", d)
les.load_level(came)
