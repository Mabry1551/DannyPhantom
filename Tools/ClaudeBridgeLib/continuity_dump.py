"""Continuity audit, step 1: dump every mission step and every rule-bearing actor in every map to outbox/continuity_dump.json.
Read-only: loads maps but changes and saves nothing."""
import json, unreal
eal = unreal.EditorAssetLibrary; eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
def empty(v):
    if v is None or v is False: return True
    t = str(v) if isinstance(v, (unreal.Name, unreal.Text, str)) else None
    if t is not None: return t in ("", "None")
    try: return len(v) == 0
    except Exception: return False
def s(v):
    if v is None: return None
    if isinstance(v, (bool, int, float, str)): return v
    if isinstance(v, unreal.Name) or isinstance(v, unreal.Text): return str(v)
    if isinstance(v, unreal.Actor): return "@" + v.get_actor_label()
    if isinstance(v, unreal.Object): return v.get_path_name().split(".")[-1]
    try: return [s(x) for x in v]
    except TypeError: return str(v)
OUT = {"missions": [], "maps": {}}
m = eal.load_asset("/Game/Missions/Act1/DA_M1_ANormalDay"); seen = set()
while m and m.get_name() not in seen:
    seen.add(m.get_name()); steps = []
    for i, o in enumerate(m.get_editor_property("objectives")):
        g = lambda k: (s(o.get_editor_property(k)) if True else None)
        st = {"i": i}
        for k in ("text", "type", "target_tag", "count", "waypoint_tag", "dialogue_on_start", "dialogue_on_complete", "teleport_player_to", "start_following", "stop_following", "set_story_flags", "cutscene", "complete_when_player_is", "hide_marker", "tip_on_complete", "unlock_powers"):
            try: st[k] = g(k)
            except Exception: pass
        for k in ("secret_rule_off", "allow_overshadow_tag", "lock_car", "time_card", "card_text"):
            try: st[k] = s(o.get_editor_property(k))
            except Exception: pass
        steps.append(st)
    OUT["missions"].append({"id": str(m.get_editor_property("mission_id")), "asset": m.get_name(), "title": str(m.get_editor_property("title")), "steps": steps})
    m = m.get_editor_property("next_mission")
PROPS = ("only_during_missions", "show_only_during_missions", "hide_during_missions", "missions", "target", "targets", "story_flag", "hide_until_flag", "trigger_components", "function_name", "delay",
         "gone_after_story_flag", "walk_off_at_mission_end", "leave_to_tag", "requires_mission", "mission_id", "objective_index", "wave_tag", "objective_tag", "report_tag", "report_objective_tag",
         "story_missions", "required_mission", "lock_flag", "companion", "idle_animation", "door_tag", "stop_after_story_flag", "flee_on_story_flag", "level_name", "arrival_location", "fight_tag", "capture_tag",
         "away_missions", "away_at_night_in_missions", "members", "ghost_count", "boss")
CPROPS = ("interact_tag", "prompt_text", "only_during_objective", "required_mission_complete", "blocked_by_story_flag", "story_flag_on_use", "not_as_ghost", "yield_to_objectives", "dialogue_scene", "random_scenes")
SKIP = ("Landscape", "HLOD", "WorldDataLayers", "WorldSettings", "Brush", "SkyAtmosphere", "SkyLight", "DirectionalLight", "ExponentialHeightFog", "PostProcess", "LevelBounds", "NavMesh", "RecastNavMesh", "AbstractNavData", "WorldPartitionMiniMap", "BP_GenericHouse")
MAPS = ["FentonWorks/FentonWorks", "CasperHigh/Casper_High", "NastyBurger/NastyBurger", "VladsMansion/VladsMansion", "SamsHouse/SamsHouse", "Beach/Beach", "OpenWorld/OpenWorldMap"]
for mp in MAPS:
    les.load_level("/Game/ThirdPerson/Maps/" + mp); w = ues.get_editor_world()
    if w.get_name() == "OpenWorldMap":
        WP = unreal.WorldPartitionBlueprintLibrary
        WP.load_actors([d.guid for d in WP.get_actor_descs() if not (d.native_class and any(k in d.native_class.get_name() for k in SKIP)) and not str(d.label).startswith(("Town Tree", "Park Tree", "Road ", "Kerb", "Pavement", "Lane", "Crossing"))])
    rows = []
    for a in eas.get_all_level_actors():
        cn = a.get_class().get_name()
        if any(k in cn for k in SKIP): continue
        f = str(a.get_folder_path()); lab = a.get_actor_label()
        rule = {}
        for k in PROPS:
            try:
                v = a.get_editor_property(k)
                if not empty(v) and v != 0 or k == "only_during_missions": rule[k] = s(v)
            except Exception: pass
        if "members" in rule:
            rule["members"] = [{"who": s(x.get_editor_property("who")), "spots": s(x.get_editor_property("spots")), "away": s(x.get_editor_property("away_missions")), "night": s(x.get_editor_property("away_at_night_in_missions")), "followers": s(x.get_editor_property("followers"))} for x in a.get_editor_property("members")]
        comps = a.get_components_by_class(unreal.DPInteractableComponent) if hasattr(unreal, "DPInteractableComponent") else []
        ic = {}
        for c in comps:
            for k in CPROPS:
                try:
                    v = c.get_editor_property(k)
                    if not empty(v): ic[k] = s(v)
                except Exception: pass
        mission_like = f.startswith(("Missions", "WorldLife", "Routine", "People", "Bus Stops", "Zones")) or lab[:1] == "M" and lab[1:2].isdigit() or cn.startswith(("DP", "Veh", "Eco", "Fit", "BP_")) or "Character" in cn
        if not mission_like and not rule and not ic: continue
        l = a.get_actor_location()
        rows.append({"label": lab, "class": cn, "folder": f, "loc": [round(l.x), round(l.y), round(l.z)], "hidden": bool(a.get_editor_property("hidden")), "tags": [str(t) for t in a.tags], "rule": rule, "interact": ic})
    OUT["maps"][w.get_name()] = rows
    print(w.get_name(), "actors recorded:", len(rows))
open(unreal.Paths.project_saved_dir() + "ClaudeBridge/outbox/continuity_dump.json", "w").write(json.dumps(OUT, indent=1))
print("missions:", [(x["id"], len(x["steps"])) for x in OUT["missions"]])
