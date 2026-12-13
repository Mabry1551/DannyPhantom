"""Zones, the town map button, the Ember park cutscenes, the time cards, Jazz's small talk following her and the lab coin.
Loads the open world, then Fenton Works. Safe to run again. All lines are original.
The map screen reads Content/Data/TownMap.json (roads and places); re-make it after re-baking roads (see README_zones.txt)."""
import sys, importlib, unreal
sys.path.insert(0, unreal.Paths.project_saved_dir() + "ClaudeBridge/lib") if not any("ClaudeBridge/lib" in p for p in sys.path) else None
import cine; importlib.reload(cine)
from cine import Scene, MESH_YAW
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
T = unreal.DPObjectiveType; Z = unreal.DPZone; A1 = "/Game/Missions/Act1/"; CS = "/Game/Cinematics/Act1/"

# ---- the map button: View/Back on a controller, M on the keyboard ----
AP = "/Game/ThirdPerson/Input/Actions/IA_Map"
if not eal.does_asset_exist(AP):
    a = unreal.AssetToolsHelpers.get_asset_tools().create_asset("IA_Map", AP.rsplit("/", 1)[0], unreal.InputAction, None); a.set_editor_property("value_type", unreal.InputActionValueType.BOOLEAN); eal.save_asset(AP, only_if_is_dirty=False)
act = eal.load_asset(AP)
def K(n):
    k = unreal.Key(); k.set_editor_property("key_name", n); return k
for path in ("/Game/ThirdPerson/Input/IMC_Default", "/Game/ThirdPerson/Input/IMC_lockedOn"):
    imc = eal.load_asset(path); ms = imc.get_editor_property("default_key_mappings").get_editor_property("mappings")
    have = {(m.get_editor_property("action").get_name() if m.get_editor_property("action") else None, str(m.get_editor_property("key").get_editor_property("key_name"))) for m in ms}; taken = {k for _, k in have}
    for k in ("Gamepad_Special_Left", "M"):
        if ("IA_Map", k) in have: continue
        if k in taken: print("  key", k, "already used in", path.split("/")[-1]); continue
        imc.map_key(act, K(k)); print("  map button:", path.split("/")[-1], "->", k)
    eal.save_asset(path, only_if_is_dirty=False)

# ---- dialogue ----
NEW = [("ZoneFree_Park", [("Sam", "Look at that. People are back on the grass like nothing happened."), ("Danny", "Something happened. They just don't know who to thank.")]),
       ("ZoneFree_NastyBurger", [("Tucker", "The Nasty Burger smells like burgers again and not like doom. Best day of my life.")]),
       ("ZoneFree_EastSide", [("Tucker", "No more hunter on the east side. My PDA hasn't been this quiet in weeks.")]),
       ("ZoneFree_School", [("Sam", "The school road is clear. Even the vending machines have stopped humming at people.")]),
       ("TownPhantom1", [("Townsperson", "You're the ghost kid. You cleared those things out of our street."), ("Danny", "Just passing through. Stay safe.")]),
       ("TownPhantom2", [("Townsperson", "My daughter drew a picture of you. The hair is wrong, but she tried."), ("Danny", "Tell her I said thanks.")]),
       ("TownPhantom3", [("Townsperson", "I used to cross the road when I saw a glow like yours. Not any more.")]),
       ("TownPhantom4", [("Townsperson", "Is it true you fought that thing in the park?"), ("Danny", "It's true the park is quiet now.")])]
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue"); before = dt.export_to_csv_string().splitlines()
def row(key, who, line): return '%s,"%s","None","%s","0.000000","None"' % (key, who, line)
have = {l.split(",")[0] for l in before}
add = [row("%s_%d" % (k, i + 1), who, line) for k, lines in NEW for i, (who, line) in enumerate(lines) if "%s_%d" % (k, i + 1) not in have]
if add:
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add)); after = dt.export_to_csv_string().splitlines()
    if after[:len(before)] != before or len(after) != len(before) + len(add):
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
    print("dialogue rows added:", len(add), eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))

# ---- open world: the zones ----
w = ues.get_editor_world()
if w.get_name() != "OpenWorldMap": les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap"); w = ues.get_editor_world()
WP = unreal.WorldPartitionBlueprintLibrary
WP.load_actors([d.guid for d in WP.get_actor_descs() if (d.native_class and d.native_class.get_name() in ("DPZoneArea", "DPCitizenPath", "DPHitTarget")) or str(d.label).startswith(("M8 ", "Park", "Zone - "))])
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
QUIET = ["M5", "M8", "M10"]                      # the concert evening, Ember's park concert, Skulker's hunt: no roaming ghosts anywhere
#            label                          zone                   x0      x1      y0      y1   ghosts
ZONES = [("The Park",                    Z.PARK,              -43400, -36200, -47000, -39600, 2),
         ("Nasty Burger Block",          Z.NASTY_BURGER_AREA, -36200, -28200, -52000, -39000, 2),
         ("East Side",                   Z.EAST_SIDE,         -28200, -12000, -62500, -44600, 2),
         ("School Road",                 Z.SCHOOL_AREA,       -28200, -12000, -44600, -33300, 2),
         ("Fenton Works Neighbourhood",  Z.FENTON_WORKS_AREA, -53500, -40000, -33300, -18000, 1),
         ("The Subdivision",             Z.SUBDIVISION,       -76000, -53500, -57500, -20500, 2),
         ("Sam's Neighbourhood",         Z.SAMS_HOUSE_AREA,   -70000, -53500, -20500,  -8000, 1)]
for label, zone, x0, x1, y0, y1, n in ZONES:
    name = "Zone - " + label; loc = unreal.Vector((x0 + x1) / 2.0, (y0 + y1) / 2.0, 1500.0)
    a = acts.get(name) or eas.spawn_actor_from_class(unreal.DPZoneArea, loc, unreal.Rotator(0, 0, 0))
    a.set_actor_label(name); a.set_actor_location(loc, False, False); a.set_folder_path("Zones")
    a.get_editor_property("area").set_box_extent(unreal.Vector((x1 - x0) / 2.0, (y1 - y0) / 2.0, 4000.0))
    for k, v in (("zone", zone), ("max_roaming_ghosts", n), ("respawn_seconds", 60.0), ("quiet_during_missions", QUIET)): a.set_editor_property(k, v)
    try: a.set_is_spatially_loaded(False)
    except Exception: a.set_editor_property("is_spatially_loaded", False)
print("zones placed:", len(ZONES))

# ---- the two missing park cutscenes (first-pass staging) ----
PX = -39500.0
S = Scene("LS_M8_Arrive", 9.0)
d = S.person("Danny", "/Game/Characters/danny/DannyFenton/DannyFenton1", 0.7212)
S.transform(d, [(0.0, PX, -42300.0, 7.0, -90 + MESH_YAW, 0), (9.0, PX, -42300.0, 7.0, -90 + MESH_YAW, 0)], scale=0.7212)
S.anim(d, "/Game/Characters/danny/DannyFenton/Animations/Breathing_Idle", 0.0, 9.0)
S.cuts([S.shot("Cam 1 Park", (PX + 600.0, -41900.0, 300.0), (PX, -45150.0, 330.0), 0.0, 4.5, 24.0, pos2=(PX + 300.0, -42600.0, 260.0)),
        S.shot("Cam 2 Danny", (PX - 130.0, -42040.0, 190.0), (PX, -45000.0, 300.0), 4.5, 9.0, 35.0)])
S.fade([(0.0, 1.0), (0.8, 0.0)]); S.save()
S = Scene("LS_M8_CrowdWakes", 12.0)
S.cuts([S.shot("Cam 1 Crowd", (PX - 900.0, -45000.0, 520.0), (PX, -42500.0, 100.0), 0.0, 5.0, 22.0, pos2=(PX - 700.0, -44800.0, 480.0)),
        S.shot("Cam 2 Way Out", (PX + 250.0, -40300.0, 150.0), (PX, -43500.0, 160.0), 5.0, 8.5, 28.0),
        S.shot("Cam 3 Ember", (PX + 350.0, -44350.0, 330.0), (PX, -45150.0, 330.0), 8.5, 12.0, 40.0)])
S.save()
print("open world saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))

# ---- missions: the cutscene steps and the time cards ----
def step_cutscene(tag, seq, start):
    o = unreal.DPObjective()
    for k, v in (("type", T.CUTSCENE), ("target_tag", tag), ("cutscene", eal.load_asset(CS + seq)), ("dialogue_on_start", start)): o.set_editor_property(k, v)
    return o
m8 = eal.load_asset(A1 + "DA_M8_ConcertInThePark"); objs = list(m8.get_editor_property("objectives")); tags = [str(o.get_editor_property("target_tag")) for o in objs]
if "M8_ArriveScene" not in tags:
    i = tags.index("M8_Park"); objs[i].set_editor_property("dialogue_on_complete", "None"); objs.insert(i + 1, step_cutscene("M8_ArriveScene", "LS_M8_Arrive", "M8_Arrive"))
    tags = [str(o.get_editor_property("target_tag")) for o in objs]
if "M8_CrowdScene" not in tags:
    i = tags.index("M8_Speaker"); line = objs[i].get_editor_property("dialogue_on_complete"); objs[i].set_editor_property("dialogue_on_complete", "None"); objs.insert(i + 1, step_cutscene("M8_CrowdScene", "LS_M8_CrowdWakes", line))
m8.set_editor_property("objectives", objs)
CARDS = {"DA_M6_SomethingsOff": {"M6_Jazz": "Later that night", "Casper_High": "The next day"}, "DA_M8_ConcertInThePark": {"M8_Park": "The next day"},
         "DA_M10_TheHunter": {"M10_Downstairs": "Saturday morning", "M10_Van": "That evening", "FentonWorks": "The next morning"}}
for name, cards in CARDS.items():
    m = eal.load_asset(A1 + name); objs = list(m.get_editor_property("objectives")) if name != "DA_M8_ConcertInThePark" else list(m8.get_editor_property("objectives")); n = 0
    for o in objs:
        t = str(o.get_editor_property("target_tag"))
        if t in cards: o.set_editor_property("time_card", unreal.Text(cards[t])); n += 1
    m.set_editor_property("objectives", objs); print(name, "steps:", len(objs), "time cards:", n, "saved:", eal.save_asset(A1 + name, only_if_is_dirty=False))

# ---- Fenton Works: Jazz's small talk goes where she goes; the lab coin ----
les.load_level("/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"); w = ues.get_editor_world()
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
jazz = next((a for a in eas.get_all_level_actors() if a.get_class().get_name().startswith("BP_Jazz")), None); chat = acts.get("Jazz Chat")
if jazz and chat: chat.modify(); chat.set_editor_property("follow_actor", jazz)
print("Jazz chat follows:", jazz.get_actor_label() if jazz and chat else None)
bench = next((a for a in eas.get_all_level_actors() if a.get_class().get_name() == "DPShopCounter"), None)
if "Money - lab" not in acts and bench:
    b = bench.get_actor_location(); placed = None
    for dx, dy in ((260, 0), (-260, 0), (0, 260), (0, -260), (380, 380), (-380, 380), (380, -380), (-380, -380), (520, 0), (0, 520), (-520, 0), (0, -520)):
        x, y = b.x + dx, b.y + dy
        h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, b.z + 60), unreal.Vector(x, y, b.z - 400), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [bench], unreal.DrawDebugTrace.NONE, True)
        t = h.to_tuple() if h else None
        if not t or abs(t[4].z - (-317.0)) > 25: continue                       # not the lab floor
        side = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(b.x, b.y, t[4].z + 90), unreal.Vector(x, y, t[4].z + 90), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [bench], unreal.DrawDebugTrace.NONE, True)
        if side: continue                                                        # something stands between the bench and the spot
        placed = eas.spawn_actor_from_class(unreal.DPMoneyPickup, unreal.Vector(x, y, t[4].z + 75), unreal.Rotator(0, 0, 0))
        placed.set_actor_label("Money - lab"); placed.set_folder_path("Economy/Money"); placed.set_editor_property("pickup_id", "Money_FentonWorks_Lab"); placed.set_editor_property("amount", 15); break
    print("lab coin:", ("placed at (%d, %d, %d)" % (placed.get_actor_location().x, placed.get_actor_location().y, placed.get_actor_location().z)) if placed else "no clear floor found beside the workbench")
else: print("lab coin: already there" if "Money - lab" in acts else "lab coin: no workbench found")
print("Fenton Works saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))
