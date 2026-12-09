"""Makes the Beach as its own small map (stand-in shapes) with a bus stop back to town, and adds a bus stop to the
beach in town beside the Casper High one. Safe to run again: the beach pieces (folder Beach) are rebuilt, the town
stop is reused."""
import math, random, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map changes"
MAP = "/Game/ThirdPerson/Maps/Beach/Beach"
if eal.does_asset_exist(MAP): les.load_level(MAP)
else:
    assert les.new_level_from_template(MAP, "/Engine/Maps/Templates/Template_Default")
    for a in list(eas.get_all_level_actors()):
        if isinstance(a, (unreal.StaticMeshActor, unreal.PlayerStart)): eas.destroy_actor(a)      # the template's own floor and start
w = ues.get_editor_world(); assert w.get_name() == "Beach", w.get_name()
w.get_world_settings().set_editor_property("default_game_mode", eal.load_blueprint_class("/Game/ThirdPerson/Blueprints/BP_ThirdPersonGameMode"))
for a in list(eas.get_all_level_actors()):
    if str(a.get_folder_path()).startswith("Beach"): eas.destroy_actor(a)
M = lambda n: eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + n)
n_made = [0]
def piece(label, centre, size, mat, shape="Cube", roll=0.0, pitch=0.0, yaw=0.0, folder="", hidden=False):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*centre), unreal.Rotator(roll, pitch, yaw))
    c = a.static_mesh_component; c.set_static_mesh(eal.load_asset("/Engine/BasicShapes/" + shape)); c.set_material(0, M(mat))
    a.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0)); a.set_actor_label(label); a.set_folder_path("Beach" + ("/" + folder if folder else ""))
    if hidden: a.set_actor_hidden_in_game(True)
    n_made[0] += 1; return a
X0, X1 = -8000.0, 8000.0
# ground: road, boardwalk, sand, shallow seabed, water
piece("Beach Base", (0, 0, -300), (17000, 12000, 400), "Concrete", folder="Ground")
piece("Beach Road", (0, -4950, -1), (16000, 900, 2), "Asphalt", folder="Ground")
piece("Beach Sidewalk", (0, -4350, 4), (16000, 300, 10), "Concrete", folder="Ground")
piece("Boardwalk", (0, -3800, 12), (16000, 800, 24), "GymWood", folder="Ground")
piece("Sand", (0, -200, -50), (16000, 6400, 100), "Yellow", folder="Ground")
piece("Seabed", (0, 3800, -140), (16000, 1700, 100), "Yellow", folder="Ground")
piece("Sea", (0, 9000, -25), (40000, 12000, 10), "Glass", folder="Ground").static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
piece("Sea Floor (far)", (0, 9000, -160), (40000, 12000, 20), "Chalkboard", folder="Ground")
# unseen walls so nobody leaves the area (they also stop a flying ghost boy)
for label, c, s in (("Wall West", (X0 - 50, 0, 2500), (100, 12000, 6000)), ("Wall East", (X1 + 50, 0, 2500), (100, 12000, 6000)), ("Wall Town", (0, -5450, 2500), (17000, 100, 6000)),
                    ("Wall Sea", (0, 4550, 2500), (17000, 100, 6000)), ("Wall Sky", (0, 0, 5550), (17000, 12000, 100))):
    piece("Beach " + label, c, s, "Glass", folder="Limits", hidden=True)
# town side backdrop
for i, x in enumerate(range(-7000, 7001, 2800)):
    piece("Beach Shop Block", (x, -6300, 450), (2200, 700, 900 + (i % 3) * 250), ("Brick", "WallInterior", "Concrete")[i % 3], folder="Backdrop")
# snack shack on the boardwalk
piece("Snack Shack", (-4500, -3900, 174), (600, 400, 300), "Brick", folder="Shack"); piece("Snack Shack Roof", (-4500, -3900, 340), (700, 500, 30), "Curtain", folder="Shack")
piece("Snack Shack Counter", (-4500, -3660, 110), (520, 80, 12), "Desk", folder="Shack"); piece("Snack Shack Awning", (-4500, -3600, 300), (600, 240, 10), "Curtain", pitch=0.0, roll=18.0, folder="Shack")
# lifeguard tower
lx, ly = 1500.0, 1200.0
for dx in (-110, 110):
    for dy in (-110, 110): piece("Lifeguard Post", (lx + dx, ly + dy, 150), (16, 16, 300), "Desk", "Cylinder", folder="Lifeguard")
piece("Lifeguard Deck", (lx, ly, 305), (300, 300, 12), "GymWood", folder="Lifeguard"); piece("Lifeguard Hut", (lx, ly - 40, 400), (220, 200, 180), "White", folder="Lifeguard")
piece("Lifeguard Roof", (lx, ly - 40, 500), (270, 250, 16), "Curtain", folder="Lifeguard"); piece("Lifeguard Ramp", (lx, ly - 330, 150), (120, 470, 10), "GymWood", roll=40.0, folder="Lifeguard")
# volleyball
vx, vy = -1800.0, 300.0
for dy in (-450, 450): piece("Volleyball Post", (vx, vy + dy, 125), (10, 10, 250), "Metal", "Cylinder", folder="Volleyball")
piece("Volleyball Net", (vx, vy, 200), (3, 900, 90), "White", folder="Volleyball"); piece("Volleyball", (vx + 260, vy + 120, 14), (26, 26, 26), "White", "Sphere", folder="Volleyball")
# pier
px = 5000.0
piece("Pier Deck", (px, 3000, 40), (360, 3600, 16), "GymWood", folder="Pier")
for y in range(1400, 4801, 680):
    for dx in (-160, 160): piece("Pier Post", (px + dx, y, -60), (22, 22, 220), "Bark", "Cylinder", folder="Pier")
for dx in (-175, 175): piece("Pier Rail", (px + dx, 3000, 110), (6, 3600, 6), "Desk", folder="Pier")
# umbrellas, towels, balls
rnd = random.Random(12); cols = ("Curtain", "Yellow", "White", "Green")
spots = [(-6200, -600), (-5200, 900), (-3600, -1400), (-3000, 1500), (-500, -900), (300, 1300), (2600, -1200), (3600, 700), (4300, -400), (6300, 600), (6700, -1500), (-6900, 1700)]
for i, (x, y) in enumerate(spots):
    piece("Umbrella Pole", (x, y, 110), (6, 6, 220), "Metal", "Cylinder", folder="Umbrellas"); piece("Umbrella Top", (x, y, 235), (260, 260, 60), cols[i % 4], "Cone", folder="Umbrellas")
    piece("Beach Towel", (x + 130, y + 40, 2), (90, 190, 3), cols[(i + 1) % 4], yaw=rnd.uniform(-25, 25), folder="Umbrellas")
    if i % 3 == 0: piece("Beach Ball", (x - 160, y + 120, 22), (44, 44, 44), cols[(i + 2) % 4], "Sphere", folder="Umbrellas")
# rocks at both ends
for i in range(16):
    side = X0 + 500 if i % 2 else X1 - 500; s = rnd.uniform(250, 620)
    piece("Beach Rock", (side + rnd.uniform(-350, 350), rnd.uniform(-1500, 3600), s * 0.2), (s, s * rnd.uniform(0.7, 1.2), s * rnd.uniform(0.5, 0.8)), "Concrete", "Sphere", folder="Rocks")
# benches and bins on the boardwalk
for x in range(-6600, 6601, 2200):
    piece("Boardwalk Bench", (x, -4080, 50), (180, 45, 8), "Desk", folder="Boardwalk"); piece("Boardwalk Bench Legs", (x, -4080, 34), (150, 30, 30), "Metal", folder="Boardwalk")
    piece("Boardwalk Bin", (x + 260, -4080, 60), (45, 45, 80), "Green", "Cylinder", folder="Boardwalk"); piece("Boardwalk Lamp Post", (x - 400, -4160, 200), (10, 10, 360), "Metal", "Cylinder", folder="Boardwalk")
# palms
palm = eal.load_asset("/Game/Environment/Trees/SM_Tree_Palm"); pb = palm.get_bounds(); foot = pb.box_extent.z - pb.origin.z; np_ = 0
for x in list(range(-7400, 7401, 1480)): 
    for (yy, zz) in ((-3350, 0),):
        s = rnd.uniform(0.9, 1.3); a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x + rnd.uniform(-150, 150), yy, zz + foot * s - 8), unreal.Rotator(0, 0, rnd.uniform(0, 360)))
        a.static_mesh_component.set_static_mesh(palm); a.set_actor_scale3d(unreal.Vector(s, s, s)); a.set_actor_label("Beach Palm"); a.set_folder_path("Beach/Palms"); np_ += 1
for (x, y) in ((-5600, -1900), (-2400, -2300), (1100, -2000), (5400, -2200), (-7000, 400), (7200, 2000), (2300, 2300), (-4400, 2400)):
    s = rnd.uniform(0.9, 1.3); a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, foot * s - 8), unreal.Rotator(0, 0, rnd.uniform(0, 360)))
    a.static_mesh_component.set_static_mesh(palm); a.set_actor_scale3d(unreal.Vector(s, s, s)); a.set_actor_label("Beach Palm"); a.set_folder_path("Beach/Palms"); np_ += 1
# arrival point and the bus back to town
ps = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(350, -4050, 130), unreal.Rotator(0, 0, 90)); ps.set_editor_property("player_start_tag", "Spawn_1"); ps.set_actor_label("Beach Arrival"); ps.set_folder_path("Beach/Travel")
stop = eas.spawn_actor_from_class(unreal.DPBusStop, unreal.Vector(0, -4420, 9), unreal.Rotator(0, 0, 180)); stop.set_actor_label("Bus Stop (to town)"); stop.set_folder_path("Beach/Travel")
stop.set_editor_property("level_name", "OpenWorldMap"); stop.set_editor_property("arrival_location", "Spawn_Beach"); stop.set_editor_property("bus_stop_offset", unreal.Vector(0, 450, -9))
stop.get_editor_property("bus_root").set_editor_property("relative_location", unreal.Vector(0, 450, -9)); stop.set_editor_property("drive_distance", 6000.0); stop.set_editor_property("not_yet_dialogue", "BusStop_NotYet")
cam = stop.get_editor_property("camera"); cam.set_editor_property("relative_location", unreal.Vector(-640, -420, 230)); cam.set_editor_property("relative_rotation", unreal.Rotator(0, -5.7, 43.2))
for comp, mat in (("bus_body", "Yellow"), ("bus_windows", "Glass"), ("bus_wheels_front", "Asphalt"), ("bus_wheels_rear", "Asphalt"), ("sign_pole", "Metal"), ("sign_plate", "White")): stop.get_editor_property(comp).set_material(0, M(mat))
print("beach pieces:", n_made[0], "palms:", np_, "save_map:", unreal.EditorLoadingAndSavingUtils.save_map(w, MAP))

# ---- town: a bus stop to the beach beside the one to Casper High ----
les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap"); w = ues.get_editor_world()
WP = unreal.WorldPartitionBlueprintLibrary
WP.load_actors([d.guid for d in WP.get_actor_descs() if (d.native_class and d.native_class.get_name() in ("DPBusStop", "PlayerStart")) or str(d.label).startswith("Town Tree")])
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
src = acts["Bus Stop (to Casper High)"]; t = src.get_actor_transform(); along = src.get_actor_forward_vector(); L = src.get_actor_location()
P = unreal.Vector(L.x + along.x * 1700.0, L.y + along.y * 1700.0, L.z)
new = acts.get("Bus Stop (to the Beach)") or eas.duplicate_actor(src, w, unreal.Vector(0, 0, 0))
new.set_actor_label("Bus Stop (to the Beach)"); new.set_actor_location(P, False, False); new.set_folder_path("Bus Stops"); new.tags = ["WP_ToBeach"]
new.set_editor_property("exit_zone", None); new.set_editor_property("level_name", "Beach"); new.set_editor_property("arrival_location", "Spawn_1")
txt = new.get_editor_property("sign_text"); txt.set_editor_property("text", unreal.Text("BUS<br>BEACH")); src.get_editor_property("sign_text").set_editor_property("text", unreal.Text("BUS<br>SCHOOL"))
side = src.get_actor_right_vector(); off = src.get_editor_property("bus_stop_offset")
sgn = -1.0 if off.y > 0 else 1.0                                   # stand on the side away from the bus
ps = acts.get("Arrival from the Beach") or eas.spawn_actor_from_class(unreal.PlayerStart, P, unreal.Rotator(0, 0, 0))
ps.set_actor_label("Arrival from the Beach"); ps.set_actor_location(unreal.Vector(P.x + side.x * 250.0 * sgn, P.y + side.y * 250.0 * sgn, L.z + 110.0), False, False); ps.set_editor_property("player_start_tag", "Spawn_Beach"); ps.set_folder_path("Bus Stops")
# a tree may have landed on the new stop
gone = 0
for a in list(eas.get_all_level_actors()):
    if a.get_actor_label().startswith("Town Tree") and math.hypot(a.get_actor_location().x - P.x, a.get_actor_location().y - P.y) < 900: eas.destroy_actor(a); gone += 1
print("town stop to the beach at (%d, %d, %d); trees moved out of its way: %d" % (P.x, P.y, P.z, gone), "saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
