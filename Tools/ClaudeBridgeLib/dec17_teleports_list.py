"""Dec 17, item 3, step 1 (read only): lists every BP_TeleportZone (map, label, where it leads, where it arrives,
location, whether an ADPLevelDoor already replaces it) and every actor carrying the old AC_Dialogue /
AC_CutsceneDialogue component, in every game map. Writes tmp/teleports.json. Changes nothing."""
import json, unreal
eal = unreal.EditorAssetLibrary; eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
ELS = unreal.EditorLoadingAndSavingUtils; WP = unreal.WorldPartitionBlueprintLibrary
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not ELS.get_dirty_map_packages(), "unsaved map"
came = ues.get_editor_world().get_path_name().split(".")[0]
M = "/Game/ThirdPerson/Maps/"
MAPS = ["FentonWorks/FentonWorks", "CasperHigh/Casper_High", "NastyBurger/NastyBurger", "SamsHouse/SamsHouse", "Houses/PaulinaHouse", "Houses/StarHouse",
        "Houses/TuckerHouse", "Beach/Beach", "VladsMansion/VladsMansion", "GhostZone/GhostZone", "OpsCenter/OpsCenter", "OpenWorld/OpenWorldMap"]
TZ = eal.load_blueprint_class("/Game/Objects/BP_TeleportZone")
DLG = [eal.load_blueprint_class("/Game/DialogueSystem/AC_Dialogue"), eal.load_blueprint_class("/Game/DialogueSystem/AC_CutsceneDialogue")]
def prop(a, *names):
    for n in names:
        try: return str(a.get_editor_property(n))
        except Exception: pass
    return None
out = {"zones": [], "dialogue": []}
for m in MAPS:
    if not eal.does_asset_exist(M + m): print("no map", m); continue
    les.load_level(M + m); w = ues.get_editor_world()
    try:
        descs = WP.get_actor_descs()
        def is_zone(d):
            for k in ("base_class", "actor_native_class", "native_class", "class_path"):
                try:
                    if "TeleportZone" in str(getattr(d, k)): return True
                except Exception: pass
            return "Teleport" in str(d.label)
        WP.load_actors([d.guid for d in descs if is_zone(d)])
    except Exception: pass
    acts = list(eas.get_all_level_actors())
    doors = [a for a in acts if isinstance(a, unreal.DPLevelDoor)]
    replaced = {d.get_editor_property("replaces_zone").get_path_name() for d in doors if d.get_editor_property("replaces_zone")}
    for a in acts:
        if a.get_class().get_name().startswith("BP_TeleportZone"):
            l = a.get_actor_location()
            out["zones"].append({"map": m.split("/")[-1], "label": a.get_actor_label(), "leads": prop(a, "LevelName", "level_name"), "arrives": prop(a, "Location", "location"),
                                 "at": [round(l.x), round(l.y), round(l.z)], "replaced_by_door": a.get_path_name() in replaced, "hidden": a.is_hidden_ed()})
        for c in DLG:
            if c and a.get_components_by_class(c):
                out["dialogue"].append({"map": m.split("/")[-1], "label": a.get_actor_label(), "class": a.get_class().get_name(), "component": c.get_name()})
    print(m, "zones:", sum(1 for z in out["zones"] if z["map"] == m.split("/")[-1]), "| doors:", len(doors), "| old-dialogue actors:", sum(1 for z in out["dialogue"] if z["map"] == m.split("/")[-1]))
for c in ("/Game/DialogueSystem/AC_Dialogue", "/Game/DialogueSystem/AC_CutsceneDialogue", "/Game/Objects/BP_TeleportZone"):
    out["referencers:" + c.split("/")[-1]] = [str(r) for r in eal.find_package_referencers_for_asset(c, False)]
    print(c.split("/")[-1], "used by:", out["referencers:" + c.split("/")[-1]])
json.dump(out, open(unreal.Paths.project_saved_dir() + "ClaudeBridge/tmp/teleports.json", "w"), indent=1)
les.load_level(came)
