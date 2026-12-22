"""22 Dec: read-only story check. Follows the missions from M1 and checks that every step's target, waypoint, arrival spot, dialogue,
cutscene and map exists, in the map where the step happens. Loads maps, saves nothing."""
import unreal
eal = unreal.EditorAssetLibrary; eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
AR = unreal.AssetRegistryHelpers.get_asset_registry()
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
came = ues.get_editor_world().get_path_name().split(".")[0]
S = lambda v: "" if v is None or str(v) == "None" else str(v)
maps = {str(a.asset_name): str(a.package_name) for a in AR.get_assets_by_class(unreal.TopLevelAssetPath("/Script/Engine", "World")) if str(a.package_name).startswith("/Game/") and "_Backups" not in str(a.package_name)}
HAVE = {}; DOORS = []
def gather(name):
    h = {"tag": set(), "area": set(), "interact": set(), "wave": set(), "other": set()}
    for a in eas.get_all_level_actors():
        h["tag"] |= {str(t) for t in a.tags}
        if isinstance(a, unreal.PlayerStart): h["tag"].add(S(a.get_editor_property("player_start_tag")))
        for p, k in (("objective_tag", "area"), ("wave_tag", "wave"), ("report_tag", "other"), ("target_tag", "other"), ("custom_tag", "other"), ("mission_tag", "other"), ("event_tag", "other")):
            try: h[k].add(S(a.get_editor_property(p)))
            except Exception: pass
        for c in a.get_components_by_class(unreal.DPInteractableComponent): h["interact"].add(S(c.get_editor_property("interact_tag")))
        if isinstance(a, unreal.DPLevelDoor): DOORS.append((name, a.get_actor_label(), S(a.get_editor_property("level_name")), str(a.get_editor_property("arrival_location")), S(a.get_editor_property("required_story_flag"))))
    HAVE[name] = h
SKIP = ("Level1", "ThirdPersonMap", "TestLab", "MainMenu")
for n, p in sorted(maps.items()):
    if n in SKIP: continue
    if not les.load_level(p): print("COULD NOT OPEN", n); continue
    if n == "OpenWorldMap":
        WP = unreal.WorldPartitionBlueprintLibrary
        g = [d.guid for d in WP.get_actor_descs() if d.native_class and (d.native_class.get_name().startswith(("DP", "Veh", "Eco")) or d.native_class.get_name() in ("TargetPoint", "PlayerStart", "Character", "Pawn", "Actor"))]
        WP.load_actors(g); print("town actors loaded", len(g))
    gather(n)
print("maps read:", sorted(HAVE))
T = unreal.DPObjectiveType
rows = {l.split(",")[0] for l in eal.load_asset("/Game/DialogueSystem/DT_Dialogue").export_to_csv_string().splitlines()}
m = eal.load_asset("/Game/Missions/Act1/DA_M1_ANormalDay"); where = None; bad = 0
def where_is(tag, kinds): return [n for n, h in HAVE.items() if any(tag in h[k] for k in kinds)]
def need(mid, i, what, tag, kinds, here):
    global bad
    w = where_is(tag, kinds)
    if not w: bad += 1; print("  MISSING  %s step %d: %s '%s' is nowhere" % (mid, i, what, tag))
    elif here and here not in w: print("  elsewhere %s step %d: %s '%s' in %s (step starts in %s)" % (mid, i, what, tag, w, here))
where = "Casper_High"; used = []
while m and m not in used:
    used.append(m); mid = S(m.get_editor_property("mission_id")); obs = m.get_editor_property("objectives")
    for k in ("dialogue_on_start", "dialogue_on_complete"):
        d = S(m.get_editor_property(k))
        if d and d + "_1" not in rows: bad += 1; print("  MISSING ", mid, k, d)
    for i, o in enumerate(obs):
        g = lambda k: S(o.get_editor_property(k)); t = o.get_editor_property("type"); tag = g("target_tag"); here = where
        for k in ("dialogue_on_start", "dialogue_on_complete"):
            if g(k) and g(k) + "_1" not in rows: bad += 1; print("  MISSING  %s step %d: dialogue %s" % (mid, i, g(k)))
        if t == T.PLAY_DIALOGUE and tag + "_1" not in rows: bad += 1; print("  MISSING  %s step %d: dialogue %s" % (mid, i, tag))
        if t == T.REACH_MAP:
            if tag not in maps: bad += 1; print("  MISSING  %s step %d: map %s" % (mid, i, tag))
            where = tag
        if t == T.REACH_AREA: need(mid, i, "area", tag, ("area",), here)
        if t == T.INTERACT: need(mid, i, "interact", tag, ("interact",), here)
        if t == T.DEFEAT_GHOSTS and tag: need(mid, i, "ghosts", tag, ("wave", "other", "tag"), here)
        if t == T.CUTSCENE and not o.get_editor_property("cutscene"): print("  no cutscene asset %s step %d %s" % (mid, i, tag))
        if t == T.CUSTOM: print("  custom   %s step %d: %s %s" % (mid, i, tag, ("done when player is " + g("complete_when_player_is")) if g("complete_when_player_is") else ""))
        if g("waypoint_tag"): need(mid, i, "waypoint", g("waypoint_tag"), ("tag", "area", "interact", "wave"), here)
        if g("teleport_player_to"): need(mid, i, "teleport", g("teleport_player_to"), ("tag",), here)
        om = g("open_map_on_complete")
        if om:
            if om not in maps: bad += 1; print("  MISSING  %s step %d: map %s" % (mid, i, om))
            if i == len(obs) - 1: bad += 1; print("  LAST STEP TRAVELS (never happens)", mid)
            where = om
            if g("open_map_arrival_tag"): need(mid, i, "arrival", g("open_map_arrival_tag"), ("tag",), om)
    print(mid, S(m.get_editor_property("title")), "| steps", len(obs), "| ends in", where)
    m = m.get_editor_property("next_mission")
for (mp, lab, to, arr, fl) in DOORS:
    ok = to in HAVE and arr in HAVE[to]["tag"]
    print("door", "ok  " if ok else "CHECK", mp, "|", lab, "->", to, arr, fl)
les.load_level(came) if eal.does_asset_exist(came) else None
print("PROBLEMS:", bad)
