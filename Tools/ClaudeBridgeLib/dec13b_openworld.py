"""Dec 13 (2), open world: front doors and people for Paulina's, Tucker's and Star's houses (the door opens only
while Danny overshadows the owner); where Sam and Tucker walk home after Ember; the park bench where Danny waits for
night in M9; the Fenton van (prop) for the ride in M10 instead of the yellow marker; five ghost-chase side events.
Only places its own pieces (folder Dec13b); safe to run again."""
import unreal, math
eal = unreal.EditorAssetLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
WP = unreal.WorldPartitionBlueprintLibrary
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if w.get_name() != "OpenWorldMap":
    assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
    les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap"); w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
F = "Dec13b"
HOUSES = {"Tucker": "BP_GenericHouse54", "Paulina": "BP_GenericHouse98", "Star": "BP_GenericHouse94"}
ROUTES = ("Citizen Route 02A", "Citizen Route 05A", "Citizen Route 08A", "Citizen Route 11A", "Citizen Route 14A")
want = set(HOUSES.values()) | set(ROUTES) | {"M8 Sam", "M8 Tucker", "M10 Van Door (at the house)", "M8 Park", "BP_SamsHouse"}
descs = WP.get_actor_descs()
house_c = {}
for d in descs:
    if str(d.label) in HOUSES.values(): b = d.bounds; house_c[str(d.label)] = ((b.min + b.max) * 0.5, (b.max - b.min) * 0.5)
def near_any(d, pts, r):
    b = d.bounds; c = (b.min + b.max) * 0.5
    return any(abs(c.x - p.x) < r and abs(c.y - p.y) < r for p in pts)
WP.load_actors([d.guid for d in descs if str(d.label) in want or str(d.label).startswith(("Side Event - Ghost Chase", "M9 Park", "M9 Wait For Night", "M8 Friends Walk Home", "M10 Fenton Van", "Sam's House Door")) or "(at home, can be overshadowed)" in str(d.label) or "House Door" in str(d.label) or "Front Door" in str(d.label)
                or (d.native_class and d.native_class.get_name() in ("DPTrafficLane", "Landscape", "LandscapeStreamingProxy") and near_any(d, [c for c, e in house_c.values()], 6000))
                or near_any(d, [c for c, e in house_c.values()], 2500)])
acts = {}
for a in eas.get_all_level_actors(): acts.setdefault(a.get_actor_label(), a)
mine = {a.get_actor_label(): a for a in eas.get_all_level_actors() if str(a.get_folder_path()).startswith(F)}
def ground(x, y, z=3000.0):
    hit = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, z), unreal.Vector(x, y, -3000), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
    t = hit.to_tuple(); return t[4].z if t[0] else 0.0
def put(cls, label, loc, yaw=0.0, folder=F):
    a = mine.get(label) or eas.spawn_actor_from_class(cls, loc, unreal.Rotator(0, 0, yaw))
    a.set_actor_label(label); a.set_folder_path(folder); a.set_actor_location(loc, False, False); a.set_actor_rotation(unreal.Rotator(0, 0, yaw), False); mine[label] = a; return a
lanes = [a for a in eas.get_all_level_actors() if a.get_class().get_name() == "DPTrafficLane"]
LA = eal.load_asset
LOOK = {"Paulina": ("/Game/Characters/Paulina/V2/SK_PaulinaV2", "/Game/Characters/Paulina/V2/Animations/A_PaulinaV2_Idle", "/Game/Characters/Paulina/V2/Animations/A_PaulinaV2_Walk", 0.87, "/Game/Characters/Paulina/V2/MI_PaulinaV2_AtHome"),
        "Star": ("/Game/Characters/Star/SK_Star", "/Game/Characters/Star/Animations/A_Star_Idle", "/Game/Characters/Star/Animations/A_Star_Walk", 0.87, None),
        "Tucker": ("/Game/Characters/Tucker/TuckerFoley/TuckerFoley1", "/Game/Characters/Tucker/TuckerFoley/Animations/Idle", "/Game/Characters/Tucker/TuckerFoley/Animations/Walking_While_Texting", None, None)}
for owner, hl in HOUSES.items():
    c, e = house_c[hl]
    best = None
    for ln in lanes:
        sp = ln.get_editor_property("spline")
        p = sp.find_location_closest_to_world_location(c, unreal.SplineCoordinateSpace.WORLD)
        dd = math.hypot(p.x - c.x, p.y - c.y)
        if best is None or dd < best[0]: best = (dd, p)
    dx, dy = (best[1].x - c.x, best[1].y - c.y) if best else (1.0, 0.0)
    if abs(dx) > abs(dy): d = (math.copysign(1, dx), 0.0); half = e.x
    else: d = (0.0, math.copysign(1, dy)); half = e.y
    yaw = math.degrees(math.atan2(d[1], d[0]))
    def at(k, side=0.0): x = c.x + d[0] * (half + k) - d[1] * side; y = c.y + d[1] * (half + k) + d[0] * side; return x, y
    x, y = at(60); door = put(unreal.DPLevelDoor, "%s's Front Door" % owner, unreal.Vector(x, y, ground(x, y) + 100), yaw + 180)
    door.set_editor_property("level_name", "%sHouse" % owner); door.set_editor_property("arrival_location", "Spawn_1"); door.set_editor_property("owner_host", owner)
    door.set_editor_property("locked_prompt", unreal.Text("Locked (only %s has a key)" % owner))
    door.get_editor_property("interactable").set_editor_property("prompt_text", unreal.Text("Go inside"))
    x, y = at(320); ps = put(unreal.PlayerStart, "Arrival from %s's house" % owner, unreal.Vector(x, y, ground(x, y) + 100), yaw)
    ps.set_editor_property("player_start_tag", "Spawn_%sHouse" % owner)
    x, y = at(260, 120); tp = put(unreal.TargetPoint, "%s's House Door" % owner, unreal.Vector(x, y, ground(x, y) + 90), yaw); tp.tags = ["%sHouseDoor" % owner]
    mesh, idle, walk, sc, mat = LOOK[owner]
    x, y = at(220, -160); npc = put(unreal.DPStoryNPC, "%s (at home, can be overshadowed)" % owner, unreal.Vector(x, y, ground(x, y) + 92), yaw)
    npc.tags = ["CanOvershadow", "Owner:%s" % owner] + (["KnowsSecret"] if owner == "Tucker" else [])
    m = npc.get_editor_property("mesh"); m.set_skeletal_mesh_asset(LA(mesh))
    hh = npc.get_editor_property("capsule_component").get_unscaled_capsule_half_height()
    if sc: m.set_editor_property("relative_scale3d", unreal.Vector(sc, sc, sc)); m.set_editor_property("relative_location", unreal.Vector(0, 0, -hh))
    else: m.set_editor_property("relative_scale3d", unreal.Vector(0.012, 0.012, 0.012)); m.set_editor_property("relative_location", unreal.Vector(0, 0, -82.69))
    m.set_editor_property("relative_rotation", unreal.Rotator(0, 0, -90))
    m.set_editor_property("override_materials", [LA(mat)] if mat else [])
    npc.set_editor_property("idle_animation", LA(idle)); npc.set_editor_property("walk_animation", LA(walk))
    m.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE); m.override_animation_data(LA(idle), True, True, 0.0, 1.0)
    npc.get_editor_property("interactable").set_editor_property("interact_tag", "NoTalk")
    print(owner, "house", hl, "front", d, "door at (%.0f, %.0f)" % (door.get_actor_location().x, door.get_actor_location().y))
# Sam walks home to his own front door area (where the game puts you outside his house)
sp4 = [a for a in eas.get_all_level_actors() if a.get_class().get_name() == "PlayerStart" and str(a.get_editor_property("player_start_tag")) == "Spawn_4"]
if sp4:
    p = sp4[0].get_actor_location(); t = put(unreal.TargetPoint, "Sam's House Door", p); t.tags = ["SamHouseDoor"]
for who, tag in (("M8 Sam", "SamHouseDoor"), ("M8 Tucker", "TuckerHouseDoor")):
    if who in acts: acts[who].modify(); acts[who].set_editor_property("leave_to_tag", tag)
r = put(unreal.DPStoryFlagRelay, "M8 Friends Walk Home", unreal.Vector(-39500, -44400, 200))
r.set_editor_property("story_flag", "M8_FriendsHome"); r.set_editor_property("targets", [acts[k] for k in ("M8 Sam", "M8 Tucker") if k in acts]); r.set_editor_property("function_name", "Leave")
# M9: go to the park and wait for night on a bench
park = acts["M8 Park"]
trig = put(unreal.DPObjectiveTrigger, "M9 Park", park.get_actor_location()); trig.set_editor_property("objective_tag", "M9_Park")
trig.get_editor_property("box").set_box_extent(park.get_editor_property("box").get_unscaled_box_extent())
bx, by = -41250.0, -43740.0
bench = put(unreal.DPInteractPoint, "M9 Wait For Night (bench)", unreal.Vector(bx, by, ground(bx, by) + 80))
bench.set_editor_property("only_during_missions", ["M9"]); bench.get_editor_property("prop").set_static_mesh(None)
it = bench.get_editor_property("interactable"); it.set_editor_property("interact_tag", "M9_WaitNight"); it.set_editor_property("prompt_text", unreal.Text("Wait until night")); it.set_editor_property("only_during_objective", True)
# M10: the van they ride in is the Fenton van, not a yellow marker
vd = acts.get("M10 Van Door (at the house)")
if vd:
    vd.modify(); vd.get_editor_property("prop").set_visibility(False); vd.get_editor_property("prop").set_hidden_in_game(True)
    l = vd.get_actor_location(); van = put(unreal.DPStakeoutVan, "M10 Fenton Van (for the ride)", unreal.Vector(l.x + 260, l.y, ground(l.x + 260, l.y)), 90.0)
    van.set_editor_property("prop_only", True); van.set_editor_property("only_during_missions", ["M10"]); van.set_editor_property("from_step", 13)
# five ghost-chase side events on busy sidewalks (placed by place_events() on its own)
for i, rl in (enumerate(ROUTES, 1) if False else []):
    if rl not in acts: print("route missing:", rl); continue
    rp = acts[rl]; sp = rp.get_editor_property("spline"); mid = sp.get_location_at_distance_along_spline(sp.get_spline_length() * 0.5, unreal.SplineCoordinateSpace.WORLD)
    ev = put(unreal.DPGhostChaseEvent, "Side Event - Ghost Chase %d" % i, unreal.Vector(mid.x, mid.y, ground(mid.x, mid.y) + 5))
    ev.set_editor_property("look_from", rp)
print("pieces:", len(mine), "saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
