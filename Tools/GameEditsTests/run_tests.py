"""Runs the logic of Content/Python/game_edits.py against fake_unreal.py, outside the editor.
From the project folder:   python Tools/GameEditsTests/run_tests.py
It checks reading the text files, adding / changing / hiding / putting back, routes, settings, kinds, imports and models.
It cannot check that the real Unreal editor accepts each call."""
import importlib, json, os, shutil, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "..", "Content", "Python"))
import fake_unreal as unreal
sys.modules["unreal"] = unreal

FAILS = []
def check(what, ok):
    print(("  ok   " if ok else "  FAIL ") + what)
    if not ok: FAILS.append(what)

tmp = tempfile.mkdtemp()
unreal.PROJECT["dir"] = tmp + os.sep
os.makedirs(os.path.join(tmp, "Config")); os.makedirs(os.path.join(tmp, "Content", "Data"))
with open(os.path.join(tmp, "Config", "DefaultEngine.ini"), "w", newline="") as f: f.write("[/Script/Engine.Engine]\r\nA=1\r\n")
with open(os.path.join(tmp, "Content", "Data", "TownMap.json"), "w") as f: json.dump({"pois": [{"name": "Nasty Burger", "at": [-35046, -46846]}]}, f)
import game_edits as ge

def put(rel, text):
    path = os.path.join(ge.ROOT, rel); os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f: f.write(text)
def by_label(l): return next((a for a in unreal.LEVEL if a.label == l), None)

bench = unreal.add_asset("/Game/Objects/Park/SM_Bench", unreal.StaticMesh())
unreal.add_asset("/Game/Objects/A/SM_Crate", unreal.StaticMesh()); unreal.add_asset("/Game/Objects/B/SM_Crate", unreal.StaticMesh())
ghost = unreal.add_asset("/Game/AI/Evil/GenericGhost/BP_GenericGhost", unreal.Blueprint({"health": 100.0, "walk_speed": 300.0}))
unreal.add_asset("/Game/Audio/Ambience/Amb_Park", unreal.SoundWave())
console = unreal.Actor(); console.label = "Ops Console (town map)"; console.loc = unreal.Vector(10, 20, 30); unreal.LEVEL.append(console)
skulker = unreal.DPSkulkerBoss(); skulker.label = "M10 Skulker"; unreal.LEVEL.append(skulker)
skulker.tags = ["Boss", "M10_Boss"]; SKULKER_TAGS = ["Boss", "M10_Boss"]

print("reading")
s, b, p = ge.parse_text("# note\nDP.X = 2   # why\n[Add Bench one]\nthing = Bench\nat = 1, 2\n[Wobble thing]\nx=1\n[Sound area: Park]\nsound=Amb_Park\nat=0,0,0\nbroken line\n", "f.txt")
check("settings outside blocks", s == [("DP.X", "2", 2)])
check("blocks and verbs", [(x.verb, x.name) for x in b] == [("add", "Bench one"), ("area", "Park")])
check("two problems reported (unknown block, unreadable line)", len(p) == 2)
check("property spellings", "max_ghosts" in ge.prop_names("Max Ghosts") and "mute_music" in ge.prop_names("bMuteMusic") and "leash_radius" in ge.prop_names("LeashRadius"))

print("first pass")
put("Settings.txt", "DP.WheelHoldSeconds = 1.25\n[Kind GenericGhost]\nhealth = 150\n")
put("Maps/TestMap/Park.txt", """
[Add Bench by the fountain]
thing = Bench
at = -39500, -43750
facing = 90
size = 2
[Add Guard ghost]
thing = GenericGhost
at = 0, 0, 500
tags = Patrol
[Add Crate]
thing = Crate
at = 0,0,0
[Change M10 Skulker]
Leash Radius = 9000
tags = NoOvershadow
at = Nasty Burger
height = 800
[Hide Ops Console (town map)]
[Change Nobody Here]
at = 0,0,0
[Route Skulker chase]
tag = SkulkerRoute
height = 600
1 = -19000, -51000
2 = Nasty Burger
3 = -60000, -15000, 2000
[Sound area Park]
sound = Amb_Park
at = 5, 5, 5
area = 6000, 4000
missions = M5, M8
music off = yes
[Ghosts Park haunting]
at = 100, 100
count = 6
zone = park
[Light Lamp]
at = 0, 0
brightness = 9000
colour = ghost green
[Sound Fountain]
sound = Amb_Park
at = 1, 1
distance = 900
""")
r = ge.apply_all("test")
b1 = by_label("Bench by the fountain")
check("bench added on the ground, turned and sized", b1 and b1.static_mesh_component.props["static_mesh"] is bench and b1.loc.z == 100.0 and b1.rot.yaw == 90 and b1.scale.x == 2)
g1 = by_label("Guard ghost")
check("ghost added, keeps its own tag, gets the new one", g1 and g1.cls_override is ghost.cls and "Enemy" in g1.tags and "Patrol" in g1.tags and ge.TAG in g1.tags)
check("ambiguous name is a problem, not a guess", by_label("Crate") is None and any("more than one" in x for x in r.problems))
check("existing thing changed", skulker.props["leash_radius"] == 9000.0 and (skulker.loc.x, skulker.loc.z) == (-35046.0, 900.0))
check("existing thing hidden and not solid", console.props["hidden"] is True and console.collision is False)
check("missing name is a problem", any("Nobody Here" in x for x in r.problems))
pts = sorted((a for a in unreal.LEVEL if "SkulkerRoute" in a.tags), key=lambda a: a.label)
check("route: three ordered points, heights, always loaded", [a.tags[3] for a in pts] == ["Chase01", "Chase02", "Chase03"] and [a.loc.z for a in pts] == [700.0, 700.0, 700.0]
      and pts[1].loc.x == -35046.0 and all(a.props["is_spatially_loaded"] is False for a in pts))
ar = by_label("Park")
check("sound area", ar and ar.props["sound_name"] == "Amb_Park" and ar.props["only_during_missions"] == ["M5", "M8"] and ar.props["mute_music"] is True and ar.props["box"].extent.x == 3000 and ar.props["box"].extent.z == 400)
gh = by_label("Park haunting")
check("ghost area", gh and gh.props["max_ghosts"] == 6 and gh.props["zone"] is unreal.DPZone.PARK and gh.props["ghost_class"] is ghost.cls and gh.loc.z == 300.0)
check("light", by_label("Lamp") and by_label("Lamp").light.props["intensity"] == 9000.0)
snd = by_label("Fountain")
check("placed sound loops and is heard to 900", snd and snd.audio.props["attenuation_overrides"].props["falloff_distance"] == 900.0 and unreal.PROJECT["assets"]["/Game/Audio/Ambience/Amb_Park"].props["looping"] is True)
check("change block adds a tag and keeps the old ones", "NoOvershadow" in skulker.tags and all(t in skulker.tags for t in SKULKER_TAGS))
check("setting applied in the editor", unreal.PROJECT["cvars"].get("DP.WheelHoldSeconds") == "1.25")
ini = open(os.path.join(tmp, "Config", "DefaultEngine.ini"), newline="").read()
check("setting kept in the ini, line endings kept", "[ConsoleVariables]\r\nDP.WheelHoldSeconds=1.25\r\n" in ini and ini.startswith("[/Script/Engine.Engine]\r\nA=1\r\n"))
check("kind default changed", ghost.cdo.props["health"] == 150.0)
check("saved once", unreal.PROJECT["saved"] == 1)
listed = open(os.path.join(ge.LISTS, "Map TestMap.txt")).read() if os.path.isfile(os.path.join(ge.LISTS, "Map TestMap.txt")) else ""
check("map list names old and new things", "M10 Skulker" in listed and "* Bench by the fountain" in listed and "DPSkulkerBoss" in listed)
check("results and lists written", os.path.isfile(ge.RESULTS) and os.path.isfile(os.path.join(ge.LISTS, "Things I can add.txt")) and os.path.isfile(os.path.join(ge.LISTS, "Map TestMap.txt")))

print("second pass, nothing changed")
count = len(unreal.LEVEL)
r = ge.apply_all("test")
check("nothing done twice", len(unreal.LEVEL) == count and not r.done and unreal.PROJECT["saved"] == 1)

print("third pass, blocks removed")
unreal.PROJECT["dirty"] = ["/Game/Something"]
put("Settings.txt", "# nothing now\n")
put("Maps/TestMap/Park.txt", "[Add Bench by the fountain]\nthing = Bench\nat = 5, 6, 7\n")
r = ge.apply_all("test")
check("bench moved, not duplicated", len([a for a in unreal.LEVEL if a.label == "Bench by the fountain"]) == 1 and by_label("Bench by the fountain").loc.x == 5)
check("added things removed", by_label("Guard ghost") is None and by_label("Park") is None and not [a for a in unreal.LEVEL if "SkulkerRoute" in a.tags])
check("skulker put back", skulker.props["leash_radius"] == 2600.0 and (skulker.loc.x, skulker.loc.z) == (0.0, 0.0))
check("added tag taken off again, old ones kept", list(skulker.tags) == SKULKER_TAGS)
check("console shown again", console.props["hidden"] is False and console.collision is True)
check("setting put back", unreal.PROJECT["cvars"].get("DP.WheelHoldSeconds") == "0")
check("ini block removed", "ConsoleVariables" not in open(os.path.join(tmp, "Config", "DefaultEngine.ini")).read())
check("kind default put back", ghost.cdo.props["health"] == 100.0)
check("not saved over unsaved work, and says so", unreal.PROJECT["saved"] == 1 and any("unsaved" in n for n in r.notes))
check("only the bench and the two old things remain", len(unreal.LEVEL) == 3)
mem = json.load(open(ge.MEMORY_FILE))
check("notebook is clean", mem["maps"]["TestMap"]["changed"] == {} and mem["settings"] == {} and mem["kinds"] == {} and list(mem["maps"]["TestMap"]["added"].values()) == ["Bench by the fountain"])

print("dropped files")
unreal.PROJECT["dirty"] = []
put("Sounds/Effects/Portal Open.wav", "x"); put("Sounds/Ambience/Amb_Wisconsin.wav", "x"); put("Sounds/Music/Roadtrip.ogg", "x"); put("Models/Fruit Stand.fbx", "x")
put("Maps/TestMap/Park.txt", "[Add Stand]\nthing = Fruit Stand\nat = 0,0,0\n")
r = ge.apply_all("test")
check("sounds imported under the game's names", {"/Game/Audio/SFX/Game/SFX_Portal_Open", "/Game/Audio/Ambience/Amb_Wisconsin", "/Game/Audio/Music/Mus_Roadtrip"} <= set(unreal.PROJECT["imports"]))
check("music loops", unreal.PROJECT["assets"]["/Game/Audio/Music/Mus_Roadtrip"].props["looping"] is True)
check("model imported and usable by its file name", by_label("Stand") is not None and by_label("Stand").static_mesh_component.props["static_mesh"] is unreal.PROJECT["assets"]["/Game/GameEdits/Models/Fruit_Stand/SM_Fruit_Stand"])
n = len(unreal.PROJECT["imports"]); ge.apply_all("test")
check("files are imported once", len(unreal.PROJECT["imports"]) == n)

print("models")
# A small room: a wall along the west side, a plain block against it (a "Locker"), two desks and a board.
cube = unreal.add_asset("/Engine/BasicShapes/Cube", unreal.StaticMesh())
grey = unreal.add_asset("/Game/Materials/MI_PH_Locker", unreal.Object())
def block(label, at, size):
    a = unreal.StaticMeshActor(); a.label = label; a.loc = unreal.Vector(*at); a.scale = unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0)
    a.static_mesh_component.props["static_mesh"] = cube; a.static_mesh_component.props["override_materials"] = [grey]
    unreal.LEVEL.append(a); return a
wall = block("West Wall", (-15, 0, 200), (30, 2000, 400))
locker_a = block("Locker", (25, -300, 95), (50, 56, 190)); locker_b = block("Locker", (25, 300, 95), (50, 56, 190))
south_wall = block("South Wall", (500, -1015, 200), (2000, 30, 400))
locker_c = block("Locker", (600, -972, 95), (56, 50, 190))
board = block("Room Chalkboard", (5, 0, 150), (10, 700, 140))
desk = block("Room Student Desk", (500, 0, 37.5), (70, 90, 75))
round_table = block("Round Table", (800, 400, 40), (120, 120, 80))
# models made the way Tools/SchoolModels makes them: back on the zero line, standing on the floor
unreal.PROJECT["boxes"] = {"Locker Model": ((0, -28, 0), (51, 28, 190)), "Desk Model": ((0, -43, 0), (70, 43, 82)),
                           "Table Model": ((-60, -60, 0), (60, 60, 80)), "Giant": ((0, -5000, 0), (9000, 5000, 9000))}
unreal.PROJECT["glb_keeps_its_own_name"] = True
for n in unreal.PROJECT["boxes"]: put("Models/Room/%s.glb" % n, "x")
put("Maps/TestMap/Room.txt", """
[Swap Locker]
model = Locker Model
front = open side
[Swap * Student Desk]
model = Desk Model
front = toward Chalkboard
[Swap Round Table]
model = Table Model
[Swap West Wall]
model = Giant
""")
r = ge.apply_all("test")
lm = unreal.PROJECT["assets"].get("/Game/GameEdits/Models/Room/Locker_Model/SM_Locker_Model")
check("models in a folder inside Models are imported and named after their file", lm is not None)
check("imported models are made solid", lm is not None and lm.props["body_setup"].props["collision_trace_flag"] == unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
comp = lambda a: a.static_mesh_component.props
check("every thing with the name gets the model", all(comp(a)["static_mesh"] is lm for a in (locker_a, locker_b, locker_c)))
check("the grey paint comes off and the size goes back to 1", comp(locker_a)["override_materials"] == [] and ge.vec_list(locker_a.scale) == [1.0, 1.0, 1.0])
check("a locker on the west wall faces into the room, back to the wall", abs(locker_a.rot.yaw) < 0.01 and ge.vec_list(locker_a.loc) == [0.0, -300.0, 0.0])
check("a locker on the south wall is turned to face north", abs(locker_c.rot.yaw - 90) < 0.01 and ge.vec_list(locker_c.loc) == [600.0, -997.0, 0.0])
check("a desk faces the thing it is told to face", abs(abs(desk.rot.yaw) - 180) < 0.01 and ge.vec_list(desk.loc) == [535.0, 0.0, 0.0])
check("a model with no front is put in the middle", ge.vec_list(round_table.loc) == [800.0, 400.0, 0.0] and abs(round_table.rot.yaw) < 0.01)
check("a model of the wrong size is refused, with a reason", comp(wall)["static_mesh"] is cube and any("times the size" in x for x in r.problems))
locker_b.rot = unreal.Rotator(yaw=37.0)
r = ge.apply_all("test")
check("a turn made by hand in the editor stays", abs(locker_b.rot.yaw - 37.0) < 0.01)
put("Maps/TestMap/Room.txt", "[Swap Locker]\nmodel = Locker Model\nfront = open side\nturn = 180\n")
r = ge.apply_all("test")
check("turn = 180 turns them round", abs(abs(locker_a.rot.yaw) - 180) < 0.01 and ge.vec_list(locker_a.loc) == [50.0, -300.0, 0.0])
check("things whose block is gone get their old look back", comp(desk)["static_mesh"] is cube and comp(desk)["override_materials"] == [grey]
      and ge.vec_list(desk.loc) == [500.0, 0.0, 37.5] and ge.vec_list(desk.scale) == [0.7, 0.9, 0.75] and abs(desk.rot.yaw) < 0.01)
put("Maps/TestMap/Room.txt", "[Change Round Table]\nmodel = Table Model\n")
r = ge.apply_all("test")
check("lockers back to plain blocks", all(comp(a)["static_mesh"] is cube and comp(a)["override_materials"] == [grey] for a in (locker_a, locker_b, locker_c))
      and ge.vec_list(locker_a.loc) == [25.0, -300.0, 95.0] and ge.vec_list(locker_c.scale) == [0.56, 0.5, 1.9])
check("model = on a Change block works on one thing", comp(round_table)["static_mesh"] is not cube and ge.vec_list(round_table.loc) == [800.0, 400.0, 0.0])
# characters
bones_a, bones_b = unreal.Skeleton(), unreal.Skeleton()
old_body = unreal.add_asset("/Game/Characters/Mannequin/SK_Mannequin", unreal.SkeletalMesh(bones_a))
valerie = unreal.add_asset("/Game/Characters/Valerie/SK_Valerie", unreal.SkeletalMesh(bones_b))
idle = unreal.add_asset("/Game/Characters/Valerie/Animations/A_Valerie_Idle", unreal.AnimSequence())
moves = unreal.add_asset("/Game/Characters/Mannequin/ABP_Mannequin", unreal.Blueprint())
person = unreal.Character(); person.label = "Hall Monitor"; unreal.LEVEL.append(person)
body = person.props["mesh"]; body.mesh = old_body; body.props["override_materials"] = [grey]; body.props["anim_class"] = moves.cls
student = unreal.add_asset("/Game/Characters/NPCs/BP_Student_1", unreal.Blueprint({"mesh": unreal.SkeletalMeshComponent(), "capsule_component": unreal.CapsuleComponent(90.0), "walk_speed": 150.0}))
student.cdo.props["mesh"].mesh = old_body
put("Maps/TestMap/Room.txt", "[Change Hall Monitor]\nmodel = Valerie\nmodel size = 1.1\nIdle Animation = Valerie_Idle\n[Kind Student_1]\nmodel = Valerie\n")
r = ge.apply_all("test")
check("a character gets a character model, feet on the floor", body.mesh is valerie and ge.vec_list(body.props["relative_location"]) == [0.0, 0.0, -88.0]
      and ge.vec_list(body.props["relative_scale3d"]) == [1.1, 1.1, 1.1] and body.props["override_materials"] == [])
check("an animation made for other bones is switched off, and the idle line is set", body.props["anim_class"] is None and person.props["idle_animation"] is idle)
check("a whole kind of character can get a model", student.cdo.props["mesh"].mesh is valerie and ge.vec_list(student.cdo.props["mesh"].props["relative_location"]) == [0.0, 0.0, -90.0])
put("Maps/TestMap/Room.txt", "[Change Hall Monitor]\nmodel = Locker Model\n")
r = ge.apply_all("test")
check("the wrong sort of model for a character is explained", any("character model" in x for x in r.problems))
put("Maps/TestMap/Room.txt", "# nothing\n")
r = ge.apply_all("test")
check("the character and the kind get their old look back", body.mesh is old_body and body.props["override_materials"] == [grey] and body.props["anim_class"] is moves.cls
      and ge.vec_list(body.props["relative_scale3d"]) == [1.0, 1.0, 1.0] and student.cdo.props["mesh"].mesh is old_body and comp(round_table)["static_mesh"] is cube)
mem = json.load(open(ge.MEMORY_FILE))
check("notebook is clean again", mem["maps"]["TestMap"]["swapped"] == {} and mem["maps"]["TestMap"]["changed"] == {} and mem["kinds"] == {})
unreal.PROJECT["importer_says_nothing"] = True; put("Models/Quiet.glb", "x"); r = ge.apply_all("test")
check("a model is found even when the importer does not say what it made", "/Game/GameEdits/Models/Quiet/SM_Quiet" in unreal.PROJECT["assets"] and not r.problems)
unreal.PROJECT["importer_says_nothing"] = False
for a in (wall, south_wall, locker_a, locker_b, locker_c, board, desk, round_table, person): unreal.LEVEL.remove(a)

print("watching")
ge._state.update({"signature": None, "map": None, "pending": None})
ge.tick(2.0); n = len(unreal.LEVEL)
put("Maps/TestMap/More.txt", "[Spot Meeting place]\nat = 9, 9\n")
ge.tick(2.0); check("waits one look before reading a changed file", by_label("Meeting place") is None)
ge.tick(2.0); check("then applies it", by_label("Meeting place") is not None)
unreal.PROJECT["playing"] = True; put("Maps/TestMap/More.txt", "# gone\n"); ge.tick(2.0); ge.tick(2.0); ge.tick(2.0)
check("never applies while the game is playing", by_label("Meeting place") is not None)
unreal.PROJECT["playing"] = False; ge.tick(2.0); ge.tick(2.0)
check("applies after play stops", by_label("Meeting place") is None)
put("Settings.txt", "auto apply = no\n"); ge.tick(2.0); ge.tick(2.0)
put("Maps/TestMap/More.txt", "[Spot Later]\nat = 9, 9\n"); ge.tick(2.0); ge.tick(2.0)
check("auto apply = no holds changes back", by_label("Later") is None)
ge.menu_apply(); check("until asked from the menu", by_label("Later") is not None)
ge.menu_where(); check("where-am-I file", "at = 1, 2, 3" in open(os.path.join(ge.LISTS, "Where I am.txt")).read())

shutil.rmtree(tmp, ignore_errors=True)
print("\n%s" % ("ALL PASSED" if not FAILS else "%d FAILED: %s" % (len(FAILS), FAILS)))
sys.exit(1 if FAILS else 0)
