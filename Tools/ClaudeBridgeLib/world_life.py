"""Open world life (the roads, lanes and parked cars themselves come from bake_roads.py; run that first):
townspeople who can be talked to, and small groups doing things (jogger, playground, hot-dog cart, busker, bus queue...).
Everything is a stand-in. Only this script's own folders (Traffic, WorldLife) are rebuilt on a re-run. All lines are original."""
import math, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if w.get_name() != "OpenWorldMap":
    assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
    les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap"); w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
WP = unreal.WorldPartitionBlueprintLibrary
descs = list(WP.get_actor_descs())
WP.load_actors([d.guid for d in descs if (d.native_class and d.native_class.get_name() in ("DPCitizenPath", "DPBusStop", "LandscapeStreamingProxy", "Landscape", "DPTrafficLane", "DPTrafficCar", "TargetPoint")) or str(d.label).startswith(("Park Bench", "WL ", "Parked Car", "Traffic Lane"))])
for a in list(eas.get_all_level_actors()):
    f = str(a.get_folder_path())
    if f.startswith("WorldLife"): eas.destroy_actor(a)
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}

# ---------------------------------------------------------------- small talk (all original)
CHAT = [("Did you hear about the ghost at the school dance? My cousin swears it glowed.", "People will say anything."),
        ("That concert in the park was the strangest night. I can't remember half of it.", "Probably for the best."),
        ("The Nasty Burger changed its menu and then changed it straight back. Nobody will say why.", "I heard the kitchen had opinions."),
        ("Lovely day for the park. They finally fixed the swings.", "The slide is still a little wobbly."),
        ("You're the Fenton boy, aren't you? Your father drove a van over my hedge last spring.", "Sorry. He was chasing something."),
        ("My dog has been barking at empty rooms all week.", "Maybe he sees something you don't."),
        ("They say the lights at Casper High flicker when nobody is there.", "Old wiring. Definitely old wiring."),
        ("I keep finding my garden gnomes facing the other way.", "That one might just be wind."),
        ("The bus was four minutes late. In this town that counts as news.", "It's been a busy month for news."),
        ("Is it true your parents built a door to another world in the basement?", "It's more of a science project."),
        ("Cold snap coming, the paper says. I felt a chill just now, actually.", "Yeah. I get that a lot."),
        ("Somebody saw a boy flying over the rooftops. A boy! Flying!", "Must have been a big bird."),
        ("My daughter wants a guitar now. I blame that singer.", "Maybe start her on something quieter."),
        ("The fountain in the park is new. Makes the place feel proper.", "It's a good spot to think."),
        ("I don't go out after dark any more. Too many odd noises.", "Stay near the street lamps. It helps."),
        ("Lancer set three essays this week, my boy says. Three!", "Tell me about it."),
        ("That shop with the strange tokens in the window opened again.", "I've been meaning to look in."),
        ("Your sister tutors my nephew. Clever girl. Asks a lot of questions.", "That's Jazz."),
        ("Whatever is haunting this town, I hope somebody is dealing with it.", "I think somebody's trying."),
        ("Have you tried the beach bus? Twenty minutes and you're on the sand.", "I could use a day off.")]
SPECIAL = {"Vendor": [("Hot dogs! Best in Amity Park, and the only ones in this park.", "One, please. No mystery meat."), ("Business is slow since the ghost stories started.", "They'll come back. People always get hungry."), ("A kid in a white wig bought two yesterday and paid in a hurry.", "Sounds like a good customer.")],
           "Busker": [("I play here most afternoons. The stage is too big for one guitar.", "Sounds good from here."), ("That pop star had the whole town humming. I had it stuck in my head for days.", "You and everyone else.")],
           "Washer": [("Third time this week. Something keeps leaving green smears on the bonnet.", "Weird. No idea what that could be.")]}
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue"); before = dt.export_to_csv_string().splitlines(); have = {l.split(",")[0] for l in before}
def row(key, who, line): return '%s,"%s","None","%s","0.000000","None"' % (key, who, line)
rows = []; TOWN = []
for i, (a, b) in enumerate(CHAT, 1):
    k = "Town_Chat%02d" % i; TOWN.append(k); rows += [row(k + "_1", "Townsperson", a), row(k + "_2", "Danny", b)]
SCENES = {}
for who, lines in SPECIAL.items():
    SCENES[who] = []
    for i, (a, b) in enumerate(lines, 1):
        k = "%s_Chat%d" % (who, i); SCENES[who].append(k); rows += [row(k + "_1", {"Vendor": "Hot Dog Seller", "Busker": "Street Musician", "Washer": "Neighbour"}[who], a), row(k + "_2", "Danny", b)]
add = [r for r in rows if r.split(",")[0] not in have]
if add:
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add)); after = dt.export_to_csv_string().splitlines()
    if after[:len(before)] != before or len(after) != len(before) + len(add):
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
    print("dialogue rows added:", len(add), eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))

# ---------------------------------------------------------------- roads, lanes and parked cars are made by bake_roads.py; this only uses them
routes = sorted(l for l in acts if l.startswith("Citizen Route") and l.endswith("A") and (l[:-1] + "B") in acts)
parked = sorted((a for l, a in acts.items() if l.startswith("Parked Car") and isinstance(a, unreal.DPTrafficCar)), key=lambda a: int(a.get_actor_label().split()[-1]))
print("pavement routes:", len(routes) * 2, "parked cars found:", len(parked))

# ---------------------------------------------------------------- townspeople on the pavements can be talked to
tmpl = acts[routes[0]]; n_routes = 0
for l, a in acts.items():
    if l.startswith("Citizen Route") and isinstance(a, unreal.DPCitizenPath):
        a.modify(); a.set_editor_property("talk_share", 0.25); a.set_editor_property("talk_scenes", TOWN); n_routes += 1
print("pavement routes with talkers (one in four):", n_routes)

# ---------------------------------------------------------------- people doing things
F = "WorldLife"; n_groups = 0; n_people = 0
M = lambda n: eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + n)
def prop(label, c, s, mat, shape="Cube", yaw=0.0):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*c), unreal.Rotator(0, 0, yaw)); sm = a.static_mesh_component
    sm.set_static_mesh(eal.load_asset("/Engine/BasicShapes/" + shape)); sm.set_material(0, M(mat)); a.set_actor_scale3d(unreal.Vector(s[0] / 100.0, s[1] / 100.0, s[2] / 100.0)); a.set_actor_label("WL " + label); a.set_folder_path(F + "/Props"); return a
def face(tag, x, y, z=100.0):
    t = eas.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(x, y, z), unreal.Rotator(0, 0, 0)); t.set_actor_label("WL Look At " + tag); t.tags = [tag]; t.set_folder_path(F + "/Props"); return t
def group(label, points, count, face_tag="None", still=True, scenes=None, share=0.0, hide=(), speed=None, loop=False, running=False):
    global n_groups, n_people
    z = 20.0
    a = eas.spawn_actor_from_class(unreal.DPCitizenPath, unreal.Vector(points[0][0], points[0][1], z), unreal.Rotator(0, 0, 0)); a.set_actor_label("WL " + label); a.set_folder_path(F)
    sp = a.get_editor_property("spline"); sp.clear_spline_points(False)
    for p in points: sp.add_spline_point(unreal.Vector(p[0], p[1], z), unreal.SplineCoordinateSpace.WORLD, False)
    if loop: sp.set_closed_loop(True, False)
    sp.update_spline()
    for k in ("citizen_classes", "meshes", "walk_animation", "idle_animation", "run_animation", "mesh_scale", "mesh_yaw", "tints", "tint_parameter"): a.set_editor_property(k, tmpl.get_editor_property(k))
    if running and tmpl.get_editor_property("run_animation"): a.set_editor_property("walk_animation", tmpl.get_editor_property("run_animation"))
    for k, v in (("citizen_count", count), ("stand_still", still), ("face_tag", face_tag), ("keep_right", 0.0 if still else 40.0), ("hide_during_missions", list(hide)), ("talk_share", share), ("talk_scenes", scenes or []), ("active_distance", 9000.0)): a.set_editor_property(k, v)
    if speed: a.set_editor_property("walk_speed_min", speed[0]); a.set_editor_property("walk_speed_max", speed[1])
    n_groups += 1; n_people += count; return a
PX = -39500.0; PARK = ["M8"]
# park: someone by a bench, a jogger loop, children at the playground, a hot-dog cart, a busker
bench = next((a for l, a in acts.items() if l.startswith("Park Bench") and "Legs" not in l), None)
bl = bench.get_actor_location() if bench else unreal.Vector(PX - 900, -42600, 0)
face("WL_Bench", bl.x, bl.y + 400); group("Resting By The Bench", [(bl.x - 60, bl.y + 90), (bl.x + 60, bl.y + 90)], 1, "WL_Bench", scenes=TOWN, share=1.0, hide=PARK)
group("Joggers", [(PX - 3350, -46350), (PX + 3350, -46350), (PX + 3350, -40050), (PX - 3350, -40050)], 2, still=False, hide=PARK, speed=(360.0, 420.0), loop=True, running=True)
PGX, PGY = PX - 2350.0, -42500.0
face("WL_Swings", PGX - 350, PGY - 650); group("Children At The Playground", [(PGX - 150, PGY - 250), (PGX + 250, PGY - 250)], 3, "WL_Swings", hide=PARK)
face("WL_Sandbox", PGX + 350, PGY + 150); group("Parent Watching", [(PGX + 650, PGY + 500), (PGX + 700, PGY + 560)], 1, "WL_Sandbox", scenes=TOWN, share=1.0, hide=PARK)
hx, hy = PX + 520.0, -40650.0
prop("Hot Dog Cart", (hx, hy, 55), (150, 80, 70), "Metal"); prop("Hot Dog Cart Top", (hx, hy, 93), (160, 90, 6), "Curtain"); prop("Cart Umbrella Pole", (hx - 50, hy, 170), (5, 5, 150), "Metal", "Cylinder"); prop("Cart Umbrella", (hx - 50, hy, 250), (220, 220, 50), "Yellow", "Cone")
for dx in (-60, 60): prop("Cart Wheel", (hx + dx, hy - 45, 22), (44, 44, 8), "Asphalt", "Cylinder").set_actor_rotation(unreal.Rotator(90, 0, 0), False)
face("WL_CartFront", hx, hy + 400); group("Hot Dog Seller", [(hx - 20, hy - 90), (hx + 20, hy - 90)], 1, "WL_CartFront", scenes=SCENES["Vendor"], share=1.0, hide=PARK)
group("Hot Dog Queue", [(hx - 40, hy + 150), (hx + 160, hy + 260)], 2, "WL_CartFront" if False else "None", hide=PARK)
mx, my = PX - 650.0, -44150.0
prop("Guitar Case", (mx + 90, my + 60, 8), (110, 40, 14), "Chalkboard", yaw=20.0); prop("Hat For Coins", (mx - 70, my + 80, 6), (30, 30, 10), "Bark", "Cylinder")
face("WL_BuskerCrowd", mx, my + 500); group("Street Musician", [(mx - 15, my), (mx + 15, my)], 1, "WL_BuskerCrowd", scenes=SCENES["Busker"], share=1.0, hide=PARK)
face("WL_Busker", mx, my); group("Listening To The Music", [(mx - 180, my + 330), (mx + 220, my + 360)], 3, "WL_Busker", hide=PARK)
# outside the Nasty Burger: two people chatting
nx, ny = -34650.0, -46250.0
face("WL_NBChat", nx, ny); group("Chatting Outside The Nasty Burger", [(nx - 70, ny), (nx + 70, ny)], 2, "WL_NBChat", scenes=TOWN, share=0.5)
# a neighbour washing a parked car
if parked:
    c = parked[5 if len(parked) > 5 else 0]; cl = c.get_actor_location(); r = c.get_actor_right_vector(); c.tags = ["WL_WashedCar"]
    bx, by = cl.x + r.x * 190.0, cl.y + r.y * 190.0
    prop("Bucket", (bx + 60, by + 40, 16), (30, 30, 30), "Metal", "Cylinder"); prop("Sponge", (bx - 40, by + 20, 4), (16, 10, 6), "Yellow")
    group("Washing The Car", [(bx - 10, by), (bx + 10, by)], 1, "WL_WashedCar", scenes=SCENES["Washer"], share=1.0)
# a queue at the beach bus stop
stop = acts.get("Bus Stop (to the Beach)")
if stop:
    S = stop.get_actor_location(); bus = stop.get_actor_transform().transform_location(stop.get_editor_property("bus_stop_offset")); f = stop.get_actor_forward_vector()
    ax, ay = S.x - bus.x, S.y - bus.y; al = math.hypot(ax, ay) or 1.0; ax, ay = ax / al, ay / al
    face("WL_BeachBus", bus.x, bus.y); group("Waiting For The Beach Bus", [(S.x + ax * 150 + f.x * 180, S.y + ay * 150 + f.y * 180), (S.x + ax * 150 + f.x * 420, S.y + ay * 150 + f.y * 420)], 3, "WL_BeachBus", scenes=TOWN, share=0.34)
print("activity groups:", n_groups, "people in them:", n_people)
print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
