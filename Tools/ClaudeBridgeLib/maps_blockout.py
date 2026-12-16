"""Stand-in interiors and scenery for four maps: NastyBurger, VladsMansion, SamsHouse, Beach. Run on each map in turn.
Only pieces in this script's own folder (Blockout) are rebuilt on a re-run; nothing of the user's is removed.
In the mansion, the placed BP_Plasmius is moved into the hidden lab and the nav volume is stretched to cover it."""
import math, random, sys, importlib, unreal
sys.path.insert(0, unreal.Paths.project_saved_dir() + "ClaudeBridge/lib") if not any("ClaudeBridge/lib" in p for p in sys.path) else None
import blockout; importlib.reload(blockout)
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(); name = w.get_name()
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
def save(path): print(name, "pieces:", b.n, "save_map:", unreal.EditorLoadingAndSavingUtils.save_map(w, path))

# =====================================================================================================================
if name == "NastyBurger":
    for a in list(eas.get_all_level_actors()):                      # this script's own earlier, simpler block-out
        if str(a.get_folder_path()).startswith("NastyBurger/Blockout"): eas.destroy_actor(a)
    b = blockout.Build("Blockout", -174.0); H = 420.0
    X0, X1, Y0, Y1 = -1060.0, 2960.0, -2480.0, 2330.0
    b.wall_y("Wall North", Y1, X0, X1, H); b.wall_y("Wall South", Y0, X0, X1, H); b.wall_x("Wall East", X1, Y0, Y1, H)
    # shop front: low wall, a band of glass, wall above; the front doors sit behind the way out
    b.box("Front Low Wall", X0 - 15, X0 + 15, Y0, Y1, 0, 100, "Brick", "Walls", shadow=False); b.box("Front Glass", X0 - 6, X0 + 6, Y0, Y1, 100, 300, "Glass", "Walls", shadow=False)
    b.box("Front Top Wall", X0 - 15, X0 + 15, Y0, Y1, 300, H, "WallInterior", "Walls", shadow=False); b.box("Front Doors", X0 + 14, X0 + 26, -110, 200, 0, 260, "Door", "Walls")
    b.box("Ceiling", X0 - 30, X1 + 30, Y0 - 30, Y1 + 30, H, H + 20, "White", "Walls", shadow=False)
    b.box("Floor Stripe", -900, 1300, -60, 150, 0, 1.5, "Curtain", "Decor", collide=False)
    # booths along the north and south walls
    def booth(x, y):
        b.table("Booth Table", x, y, 120, 80, folder="Booths"); b.sofa("Booth Seat", x - 100, y, 50, 150, "-x", folder="Booths"); b.sofa("Booth Seat", x + 100, y, 50, 150, "+x", folder="Booths")
    for x in (-780, -280, 220, 720): booth(x, 2180)
    for x in (80, 580, 1080): booth(x, -2330)
    # loose tables (the lane from the door to the counter and the friends' spot stay clear)
    for x, y in ((-450, -1050), (350, -1050), (-450, 1050), (350, 1050), (900, 1350)):
        b.table("Table", x, y, 110, 110, folder="Tables")
        for dx, dy, s in ((-85, 0, "-x"), (85, 0, "+x"), (0, -85, "-y"), (0, 85, "+y")): b.chair("Chair", x + dx, y + dy, s, folder="Tables")
    b.table("Friends Table", 540, 40, 130, 90, folder="Tables"); b.chair("Chair", 650, 40, "+x", folder="Tables")
    # the counter that is already here gets tills, a drinks machine and menu boards over it
    for y in (0, 700, 1400): b.at("Till", 1480, y, 138, 45, 40, 32, "Chalkboard", "Counter")
    b.at("Drinks Machine", 1640, -850, 138, 90, 200, 110, "Metal", "Counter"); b.at("Straws And Napkins", 1420, 2000, 138, 40, 90, 25, "White", "Counter")
    for i, y in enumerate((-650, 250, 1150)): b.box("Menu Board", 1745, 1757, y, y + 800, 285, 400, ("Chalkboard", "Yellow", "Chalkboard")[i], "Counter", collide=False)
    for y in (-200, 1000): b.cyl("Queue Post", 1150, y, 0, 95, 8, "Metal", "Counter")
    b.box("Queue Rope", 1147, 1153, -200, 1000, 82, 88, "Curtain", "Counter", collide=False)
    # kitchen behind the counter
    b.box("Grill", 2800, 2940, -800, 1200, 0, 90, "Metal", "Kitchen"); b.box("Grill Hood", 2740, 2940, -800, 1200, 300, H, "Metal", "Kitchen", collide=False)
    b.box("Fryers", 2800, 2940, 1400, 2000, 0, 95, "Metal", "Kitchen"); b.box("Fridge", 2700, 2940, 2050, 2300, 0, 220, "White", "Kitchen")
    b.box("Prep Island", 2200, 2450, 1000, 1800, 0, 90, "Metal", "Kitchen"); b.box("Sink", 1800, 1900, 1900, 2300, 0, 90, "White", "Kitchen")
    b.box("Order Shelf", 1790, 1830, -700, 1700, 0, 120, "Metal", "Kitchen")
    for i, (x, y) in enumerate(((2300, 1300), (2350, 1600), (2860, -300), (2860, 500))): b.at("Tray Of Food", x, y, 90, 50, 36, 8, ("Yellow", "Curtain", "Green", "Yellow")[i], "Kitchen", collide=False)
    # storeroom in the back corner
    b.wall_y("Storeroom Wall", -1500, 2100, X1, H, doors=((2420, 130),)); b.wall_x("Storeroom Wall", 2100, Y0, -1500, H)
    b.shelf("Storeroom Shelf", 2780, 2930, -2440, -1560, 300); b.shelf("Storeroom Shelf", 2130, 2260, -2440, -1900, 300)
    for x, y, s in ((2450, -2300, 90), (2560, -2320, 70), (2480, -2180, 60), (2380, -1800, 80)): b.at("Crate", x, y, 0, s, s, s, "Desk", "Storeroom")
    # staff wall south of the counter, with a swing door
    b.wall_x("Staff Wall", 1552, Y0, -1054, H, doors=((-1500, 130),)); b.box("Staff Door", 1546, 1558, -1565, -1435, 0, 200, "Door", "Walls", collide=False)
    # restrooms in the front corner
    b.wall_y("Restroom Wall", -1700, X0, -300, H, doors=((-860, 110), (-500, 110))); b.wall_x("Restroom Wall", -300, Y0, -1700, H); b.wall_x("Restroom Divider", -680, Y0, -1700, H)
    for x in (-900, -520):
        b.at("Stall", x - 40, -2300, 0, 6, 300, 200, "Locker", "Restrooms"); b.at("Toilet", x + 40, -2380, 0, 50, 70, 45, "White", "Restrooms"); b.at("Basin", x + 100, -1800, 60, 60, 45, 25, "White", "Restrooms")
    # decoration
    for x, y in ((-950, -300), (-950, 400), (1250, -1000), (1250, 2200)): b.plant("Plant", x, y)
    for x, y in ((-900, 600), (1200, -900)): b.cyl("Bin", x, y, 0, 90, 50, "Green", "Decor")
    b.box("Wall Sign", 2946, 2952, -700, 300, 180, 300, "Yellow", "Decor", collide=False); b.box("Jukebox", -1020, -940, 1300, 1420, 0, 150, "Curtain", "Decor")
    # people: a queue, a few in the dining room, staff behind the counter
    b.point("Counter (people face this)", "NB_Counter", 1552, 500); b.point("Dining Room (staff face this)", "NB_Dining", 0, 600)
    b.people("Queue", (1040, 250), (1040, 850), 4, "NB_Counter"); b.people("Diners", (-650, 1650), (650, 1650), 4, "NB_Counter"); b.people("Staff", (1960, 100), (1960, 1500), 3, "NB_Dining")
    save("/Game/ThirdPerson/Maps/NastyBurger/NastyBurger")

# =====================================================================================================================
elif name == "VladsMansion":
    b = blockout.Build("Blockout", -174.0); H = 900.0
    X0, X1, Y0, Y1 = -1000.0, 3880.0, -6000.0, 6030.0
    b.box("Ceiling", X0 - 60, X1 + 60, Y0 - 60, Y1 + 60, H, H + 20, "White", "Walls", shadow=False)
    HS, HN = -1500.0, 1289.0                                              # entrance hall between these
    b.wall_y("Hall North Wall", HN, 1434, X1, H, doors=((2600, 280),), door_h=300); b.wall_y("Hall South Wall", HS, X0, X1, H, doors=((300, 280), (2700, 280)), door_h=300)
    b.wall_x("Trophy / Library Wall", 1700, -3800, HS, H, doors=((-2650, 240),), door_h=300); b.wall_y("Library Back Wall", -3800, X0, X1, H, doors=((3000, 200),), door_h=280)
    # --- entrance hall: carpet, grand stair up to a gallery, columns, chandelier
    b.box("Front Doors", X0 + 14, X0 + 30, -160, 250, 0, 340, "Door", "Hall"); b.box("Hall Carpet", -850, 1700, -150, 240, 0, 2, "Curtain", "Hall", collide=False)
    b.stairs("Grand Stair", 1190, -360, "y", 1, 500, 21, rise=20.0, run=60.0, mat="GymWood", folder="Hall/Stair")
    for x in (1175, 1705): b.box("Stair Rail", x - 8, x + 8, -360, 900, 0, 520, "Trim", "Hall/Stair", pitch=0.0, collide=True) if False else None
    b.box("Gallery", X0, X1, 900, HN, 400, 420, "GymWood", "Hall/Gallery", shadow=False)
    b.box("Gallery Rail", X0, 1190, 895, 905, 420, 520, "Trim", "Hall/Gallery"); b.box("Gallery Rail", 1690, X1, 895, 905, 420, 520, "Trim", "Hall/Gallery")
    for x in (-700, 100, 900, 1980, 2780, 3580): b.cyl("Gallery Column", x, 930, 0, 400, 70, "White", "Hall/Gallery")
    for x in (-500, 2100, 3300): b.box("Gallery Door", x - 70, x + 70, HN - 24, HN - 14, 420, 680, "Door", "Hall/Gallery", collide=False)
    for x in (0, 1000, 1900, 2900):
        for y in (-1380,): b.cyl("Hall Column", x, y, 0, H, 90, "White", "Hall")
    b.cyl("Chandelier Chain", 1440, -500, 700, H, 8, "Metal", "Hall", collide=False); b.ball("Chandelier", 1440, -500, 640, 220, "Yellow", "Hall", collide=False)
    for y in (-900, 600): b.at("Hall Table", -940, y, 0, 60, 200, 85, "Desk", "Hall"); b.cyl("Vase", -940, y, 85, 150, 40, "Green", "Hall")
    for x in (2300, 3300): b.box("Portrait", x - 110, x + 110, HS + 16, HS + 22, 180, 460, "Chalkboard", "Hall", collide=False); b.box("Portrait Frame", x - 125, x + 125, HS + 14, HS + 18, 165, 475, "Yellow", "Hall", collide=False)
    b.sofa("Hall Bench", 3300, -400, 70, 300, "+x", folder="Hall"); b.plant("Hall Plant", 3700, 700, s=1.5); b.plant("Hall Plant", -850, -1350, s=1.5)
    # --- ballroom (north-west room that is already walled off)
    R = "Ballroom"
    b.box("Fireplace", 0, 500, Y1 - 120, Y1 - 20, 0, 320, "Brick", R); b.box("Fireplace Opening", 120, 380, Y1 - 130, Y1 - 118, 0, 180, "Chalkboard", R, collide=False); b.box("Mantel", -30, 530, Y1 - 150, Y1 - 20, 320, 340, "Desk", R)
    b.at("Piano", -500, 3000, 0, 300, 180, 100, "Chalkboard", R); b.at("Piano Lid", -500, 3000, 100, 300, 180, 8, "Chalkboard", R, roll=0.0); b.at("Piano Stool", -500, 2850, 0, 60, 40, 50, "Curtain", R)
    b.sofa("Ballroom Sofa", 250, 5300, 320, 90, "-y", folder=R); b.sofa("Ballroom Armchair", -250, 5600, 90, 90, "-x", folder=R); b.sofa("Ballroom Armchair", 750, 5600, 90, 90, "+x", folder=R)
    b.box("Ballroom Rug", -200, 700, 5150, 5850, 0, 2, "Curtain", R, collide=False); b.box("Dance Floor", -700, 1100, 1900, 4600, 0, 2, "GymWood", R, collide=False)
    for y in (2200, 3400, 4600): b.box("Tall Window", X0 + 14, X0 + 22, y - 150, y + 150, 100, 700, "Glass", R, collide=False)
    b.cyl("Chandelier Chain", 200, 3300, 700, H, 8, "Metal", R, collide=False); b.ball("Chandelier", 200, 3300, 640, 260, "Yellow", R, collide=False)
    # --- dining room (north-east)
    R = "Dining Room"
    b.box("Dining Table", 2500, 2800, 2300, 5100, 70, 80, "Desk", R)
    for y in (2400, 3700, 5000):
        for x in (2540, 2760): b.at("Dining Table Leg", x, y, 0, 16, 16, 70, "Desk", R)
    for y in range(2500, 5001, 500): b.chair("Dining Chair", 2400, y, "-x", folder=R); b.chair("Dining Chair", 2900, y, "+x", folder=R)
    b.chair("Head Chair", 2650, 5200, "+y", "Curtain", R); b.chair("Head Chair", 2650, 2200, "-y", "Curtain", R)
    for y in (2900, 3700, 4500): b.cyl("Candlestick", 2650, y, 80, 130, 14, "Yellow", R, collide=False)
    b.box("Sideboard", X1 - 110, X1 - 20, 3000, 4400, 0, 100, "Desk", R); b.box("Dining Fireplace", 2400, 2900, Y1 - 120, Y1 - 20, 0, 320, "Brick", R); b.box("Dining Rug", 2250, 3050, 2100, 5300, 0, 2, "Curtain", R, collide=False)
    for y in (2800, 4600): b.cyl("Chandelier Chain", 2650, y, 700, H, 8, "Metal", R, collide=False); b.ball("Chandelier", 2650, y, 640, 220, "Yellow", R, collide=False)
    # --- trophy room (south-west)
    R = "Trophy Room"
    for x in (-500, 300, 1100):
        for y in (-3200, -2300):
            b.at("Display Plinth", x, y, 0, 120, 120, 90, "Desk", R); b.at("Display Glass", x, y, 90, 110, 110, 130, "Glass", R); b.cyl("Trophy", x, y, 95, 150, 30, "Yellow", R, collide=False); b.ball("Trophy Top", x, y, 170, 50, "Yellow", R, collide=False)
    for y in (-3400, -2700, -2000): b.box("Banner", X0 + 14, X0 + 20, y - 120, y + 120, 250, 650, ("Green", "Yellow", "Green")[int((y + 3400) / 700) % 3], R, collide=False)
    for x in (-400, 500, 1300): b.box("Plaque", x - 90, x + 90, -3780, -3774, 200, 320, "Trim", R, collide=False)
    b.sofa("Trophy Armchair", 1450, -1750, 100, 100, "+x", folder=R); b.at("Side Table", 1250, -1750, 0, 50, 50, 60, "Desk", R); b.box("Trophy Rug", -300, 900, -3000, -2500, 0, 2, "Green", R, collide=False)
    # --- library (south-east), with the way into the lab behind a bookcase
    R = "Library"
    b.shelf("Bookcase", 1730, 1790, -3700, -2850, 500, folder=R); b.shelf("Bookcase", 1730, 1790, -2450, -1560, 500, folder=R); b.shelf("Bookcase", X1 - 70, X1 - 10, -3700, -3100, 500, folder=R); b.shelf("Bookcase", X1 - 70, X1 - 10, -2700, -1600, 500, folder=R)   # gap: way through to Vlad's study (Dec 14)
    b.shelf("Bookcase", 1850, 2850, -3780, -3720, 500, folder=R); b.shelf("Bookcase", 3150, 3750, -3780, -3720, 500, folder=R)
    b.box("Bookcase That Slid Aside", 2700, 2900, -3700, -3640, 0, 300, "Bark", R, yaw=28.0)
    for x in (2250, 2800, 3350): b.shelf("Bookcase Row", x - 30, x + 30, -3200, -2300, 260, folder=R)
    b.table("Reading Desk", 2600, -1850, 220, 100, folder=R); b.chair("Desk Chair", 2600, -1760, "+y", folder=R); b.cyl("Desk Lamp", 2680, -1860, 74, 120, 16, "Yellow", R, collide=False)
    b.cyl("Globe Stand", 3500, -1800, 0, 80, 20, "Desk", R); b.ball("Globe", 3500, -1800, 120, 90, "Green", R); b.sofa("Reading Chair", 2000, -1850, 100, 100, "-x", folder=R)
    # --- hidden lab (far south): open floor in the middle for the fight
    R = "Lab"
    b.box("Lab Floor", X0, X1, Y0, -3815, 0, 3, "Metal", R, collide=False)
    for x in (1140, 1740): b.box("Portal Frame", x - 40, x + 40, Y0 + 30, Y0 + 130, 0, 460, "Metal", R)
    b.box("Portal Frame Top", 1100, 1780, Y0 + 30, Y0 + 130, 460, 540, "Metal", R); b.box("Portal Glow", 1180, 1700, Y0 + 60, Y0 + 70, 0, 460, "Green", R, collide=False)
    for y in (-5700, -5200, -4700, -4200): b.box("Console", X0 + 20, X0 + 150, y - 180, y + 180, 0, 110, "Metal", R); b.box("Console Screen", X0 + 20, X0 + 30, y - 150, y + 150, 130, 260, "Chalkboard", R, collide=False)
    for y in (-5650, -5150, -4650, -4150): b.cyl("Tank Base", X1 - 160, y, 0, 40, 180, "Metal", R); b.cyl("Tank", X1 - 160, y, 40, 340, 160, "Glass", R); b.cyl("Tank Cap", X1 - 160, y, 340, 370, 180, "Metal", R)
    b.box("Lab Bench", -300, 100, -4500, -4300, 0, 95, "Metal", R); b.box("Lab Bench", 2800, 3200, -5500, -5300, 0, 95, "Metal", R)
    for x, y in ((-200, -4400), (0, -4400), (2900, -5400), (3100, -5400)): b.cyl("Flask", x, y, 95, 130, 18, "Green", R, collide=False)
    for x in (300, 2600): b.cyl("Lab Pillar", x, -3900, 0, H, 70, "Metal", R)
    # --- the fight moves into the lab
    vlad = next((a for a in eas.get_all_level_actors() if a.get_class().get_name() == "BP_Plasmius_C"), None); spot = unreal.Vector(1440, -4900, 0)
    nav = next((a for a in eas.get_all_level_actors() if isinstance(a, unreal.NavMeshBoundsVolume)), None)
    if nav:
        nav.modify(); _, e = nav.get_actor_bounds(False); s = nav.get_actor_scale3d(); base = (e.x / s.x, e.y / s.y, e.z / s.z)
        nav.set_actor_location(unreal.Vector(1440, 0, -174 + 200), False, False); nav.set_actor_scale3d(unreal.Vector(2500.0 / base[0], 6100.0 / base[1], 400.0 / base[2]))
        unreal.SystemLibrary.execute_console_command(w, "RebuildNavigation")
    if vlad:
        old = vlad.get_actor_location(); vlad.modify(); vlad.set_actor_location(unreal.Vector(spot.x, spot.y, old.z), False, False); vlad.set_actor_rotation(unreal.Rotator(0, 0, 90), False)
        wt = acts.get("M12 Vlad Watcher")
        if wt: wt.set_actor_location(unreal.Vector(spot.x, spot.y, old.z + 300), False, False); wt.tags = ["WP_Vlad"]
        print("BP_Plasmius moved from (%d, %d) to the lab at (%d, %d)" % (old.x, old.y, spot.x, spot.y))
    m = eal.load_asset("/Game/Missions/Act1/DA_M12_TheReunion"); objs = list(m.get_editor_property("objectives")); objs[1].set_editor_property("waypoint_tag", "WP_Vlad"); m.set_editor_property("objectives", objs); eal.save_asset("/Game/Missions/Act1/DA_M12_TheReunion", only_if_is_dirty=False)
    save("/Game/ThirdPerson/Maps/VladsMansion/VladsMansion")

# =====================================================================================================================
elif name == "SamsHouse":
    b = blockout.Build("Blockout", -174.0); H = 420.0; U = 440.0; H2 = 860.0
    X0, X1, Y0, Y1, XE = -1000.0, 3840.0, -2600.0, 2600.0, 1800.0          # XE: where the two-storey east wing begins
    b.wall_y("Outer Wall", Y0, X0 - 20, X1 + 20, H2, doors=((1300, 200),), door_h=250)        # to the game room, gym and garage
    b.wall_y("Outer Wall", Y1, X0 - 20, X1 + 20, H2, doors=((2600, 160),), door_h=250)        # sunroom to the back garden
    b.box("West Wing Roof", X0 - 40, XE, Y0, Y1, H, U, "White", "Walls", shadow=False); b.box("East Wing Ceiling", XE - 20, X1 + 40, Y0, Y1, H2, H2 + 20, "White", "Walls", shadow=False)
    b.wall_x("East Wing Wall", XE, Y0, Y1, H, doors=((-1650, 170), (0, 420), (1650, 170)), door_h=250); b.wall_x("East Wing Upper Wall", XE, Y0, Y1, H2 - U, z0=U)
    b.wall_y("Hall Wall", -700, X0, XE, H, doors=((300, 320),), door_h=260); b.wall_y("Hall Wall", 700, X0, XE, H, doors=((300, 320),), door_h=260)
    b.wall_y("Stair Hall Wall", -700, XE, X1, H); b.wall_y("Stair Hall Wall", 700, XE, X1, H)
    b.wall_y("Upstairs Wall", -700, XE, X1, H2 - U, doors=((3560, 150),), z0=U); b.wall_y("Upstairs Wall", 700, XE, X1, H2 - U, doors=((3560, 150),), z0=U)
    # upper floor, with an opening over the stairs
    SX0, SX1 = 2000.0, 3320.0
    for x0, x1, y0, y1 in ((XE, X1, Y0, -150), (XE, X1, 150, Y1), (XE, SX0, -150, 150), (SX1, X1, -150, 150)): b.box("Upper Floor", x0, x1, y0, y1, H, U, "GymWood", "Walls", shadow=False)
    b.stairs("Stairs", SX0, -150, "x", 1, 300, 22, rise=20.0, run=60.0, folder="Stair Hall")
    b.box("Landing Rail", SX0, SX1, -156, -148, U, U + 100, "Trim", "Stair Hall"); b.box("Landing Rail", SX0, SX1, 148, 156, U, U + 100, "Trim", "Stair Hall"); b.box("Landing Rail", SX0 - 6, SX0 + 2, -150, 150, U, U + 100, "Trim", "Stair Hall")
    # --- entry hall
    R = "Hall"
    b.box("Front Doors", X0 + 14, X0 + 28, -130, 220, 0, 300, "Door", R); b.box("Hall Rug", -700, 1500, -200, 280, 0, 2, "Curtain", R, collide=False)
    b.at("Hall Table", 600, -640, 0, 240, 60, 85, "Desk", R); b.cyl("Vase", 600, -640, 85, 150, 36, "Yellow", R); b.box("Mirror", 480, 720, -684, -680, 110, 300, "Glass", R, collide=False)
    b.plant("Hall Plant", -900, -600, s=1.4); b.plant("Hall Plant", -900, 600, s=1.4); b.at("Coat Stand", 1650, 600, 0, 30, 30, 190, "Desk", R)
    b.at("Stair Hall Table", 2600, -600, 0, 300, 70, 85, "Desk", "Stair Hall"); b.plant("Stair Hall Plant", 3700, 550, s=1.3)
    # --- living room (south-west)
    R = "Living Room"
    b.prop("Television", "TV", 450, Y0 + 60, 60, 90, R); b.box("TV Unit", 100, 800, Y0 + 20, Y0 + 90, 0, 60, "Desk", R)
    b.prop("Sofa", "Sofa", 450, -1900, 0, -90, R); b.sofa("Sofa", 30, -2250, 110, 320, "-x", folder=R); b.table("Coffee Table", 450, -2230, 200, 90, h=45, folder=R)
    b.box("Living Rug", 50, 900, -2480, -1850, 0, 2, "Chalkboard", R, collide=False)
    b.box("Fireplace", X0 + 20, X0 + 120, -1900, -1400, 0, 300, "Brick", R); b.box("Fireplace Opening", X0 + 118, X0 + 126, -1780, -1520, 0, 170, "Chalkboard", R, collide=False)
    b.sofa("Armchair", -600, -1250, 100, 100, "-y", folder=R); b.sofa("Armchair", -600, -2050, 100, 100, "+y", folder=R)
    b.shelf("Living Bookcase", 1300, 1750, -760, -720, 300, folder=R); b.plant("Living Plant", 1650, -2450, s=1.5); b.at("Floor Lamp", 1000, -2450, 0, 30, 30, 190, "Metal", R)
    # --- kitchen and dining (north-west)
    R = "Kitchen"
    b.box("Kitchen Counter", -900, 1300, Y1 - 90, Y1 - 20, 0, 90, "White", R); b.box("Counter Top", -910, 1310, Y1 - 95, Y1 - 20, 90, 96, "Desk", R)
    b.box("Wall Cupboards", -900, 1300, Y1 - 60, Y1 - 20, 220, 330, "White", R, collide=False); b.prop("Fridge", "Fridge", X0 + 60, 2390, 0, 0, R); b.box("Stove", 200, 320, Y1 - 92, Y1 - 22, 96, 100, "Chalkboard", R, collide=False)
    b.box("Kitchen Island", 0, 500, 1500, 1750, 0, 95, "White", R); b.box("Island Top", -15, 515, 1485, 1765, 95, 101, "Desk", R)
    for x in (80, 250, 420): b.cyl("Stool", x, 1400, 0, 65, 38, "Metal", R)
    b.table("Dining Table", 1200, 1150, 420, 140, folder=R)
    for x in (1050, 1200, 1350): b.chair("Dining Chair", x, 1040, "-y", folder=R); b.chair("Dining Chair", x, 1260, "+y", folder=R)
    b.box("Kitchen Window", -500, 500, Y1 - 22, Y1 - 16, 130, 210, "Glass", R, collide=False); b.plant("Kitchen Plant", 1650, 2450)
    # --- home cinema (ground floor, south-east; the floor here is one solid piece, so no basement)
    R = "Cinema"
    b.box("Cinema Screen", 2220, 3420, Y0 + 18, Y0 + 26, 110, 390, "White", R, collide=False); b.box("Screen Frame", 2190, 3450, Y0 + 16, Y0 + 20, 90, 410, "Chalkboard", R, collide=False)
    for k, y in enumerate((-1850, -1450, -1050)):
        if k: b.box("Seat Riser", 2100, 3540, y - 200, y + 200 if k < 2 else -720, 0, k * 25, "Chalkboard", R)
        for x in range(2250, 3451, 300): b.sofa("Cinema Seat", x, y, 110, 100, "+y", folder=R, z0=k * 25)
    b.at("Projector", 2820, -800, 330, 60, 80, 40, "Metal", R, collide=False); b.at("Popcorn Cart", 1950, -900, 0, 90, 70, 150, "Yellow", R)
    for x in (XE + 18, X1 - 18): b.box("Cinema Curtain", x - 4, x + 4, -2500, -900, 0, H, "Curtain", R, collide=False)
    # --- sunroom full of plants (north-east, ground floor)
    R = "Sunroom"
    for x in (2300, 2900, 3500): b.box("Glass Wall", x - 220, x + 220, Y1 - 22, Y1 - 16, 60, 380, "Glass", R, collide=False)
    for x, y in ((2100, 2350), (3300, 2350), (3650, 1700), (3650, 1100)):
        b.at("Planter", x, y, 0, 300, 120, 60, "Bark", R)
        for d in (-90, 0, 90): b.ball("Planter Shrub", x + d, y, 100, 100, ("Leaves", "Green")[(int(x) + d) % 2 == 0], R, collide=False)
    tree = eal.load_asset("/Game/Environment/Trees/SM_Tree_Round")
    for x, y in ((2200, 1000), (3100, 1500)):
        b.cyl("Tree Tub", x, y, 0, 60, 130, "Brick", R); tb = tree.get_bounds(); s = 0.42
        t = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, b.fz + 55 + (tb.box_extent.z - tb.origin.z) * s), unreal.Rotator(0, 0, 0)); t.static_mesh_component.set_static_mesh(tree); t.set_actor_scale3d(unreal.Vector(s, s, s)); t.set_actor_label(b._label("Indoor Tree")); t.set_folder_path("Blockout/" + R); b.n += 1
    b.sofa("Garden Bench", 2700, 900, 300, 70, "-y", "Desk", R); b.table("Potting Table", 2300, 1650, 200, 80, folder=R)
    # --- upstairs: Sam's room (dark colours) over the cinema
    R = "Sams Room"
    b.at("Bed Frame", 3400, -2250, U, 220, 320, 40, "Chalkboard", R); b.at("Blanket", 3400, -2200, U + 40, 215, 230, 12, "Curtain", R); b.at("Pillows", 3400, -2360, U + 40, 190, 60, 20, "White", R); b.at("Headboard", 3400, -2420, U, 230, 20, 150, "Chalkboard", R)
    for dx in (-110, 110):
        for dy in (-160, 160): b.cyl("Bed Post", 3400 + dx, -2250 + dy, U, U + 300, 10, "Metal", R)
    b.box("Bed Canopy", 3285, 3515, -2415, -2085, U + 300, U + 306, "Curtain", R, collide=False)
    b.table("Desk", 2200, -2480, 260, 90, folder=R, z0=U); b.chair("Desk Chair", 2200, -2390, "+y", "Chalkboard", R, z0=U); b.prop("Computer", "Computer", 2200, -2470, U + 74, 90, R)
    b.box("Wardrobe", XE + 20, XE + 90, -1700, -1300, U, U + 250, "Chalkboard", R); b.shelf("Sams Bookcase", XE + 20, XE + 70, -2400, -1900, 240, z0=U, folder=R)
    b.box("Rug", 2500, 3300, -1800, -1200, U, U + 2, "Chalkboard", R, collide=False); b.ball("Beanbag", 2700, -1100, U + 35, 110, "Curtain", R)
    for i, x in enumerate((2500, 2800, 3100)): b.box("Poster", x - 60, x + 60, -722, -718, U + 130, U + 300, ("Green", "Chalkboard", "Curtain")[i], R, collide=False)
    b.box("Window", 2700, 3100, Y0 + 18, Y0 + 24, U + 100, U + 300, "Glass", R, collide=False); b.plant("Sams Plant", 3700, -900, z0=U, s=1.2); b.plant("Sams Plant", 3700, -1150, z0=U); b.at("Bedside Table", 3600, -2400, U, 60, 60, 60, "Chalkboard", R)
    # --- upstairs: her parents' bright room over the sunroom, and the landing
    R = "Parents Room"
    b.at("Big Bed", 3350, 2250, U, 260, 340, 50, "White", R); b.at("Bedspread", 3350, 2200, U + 50, 255, 240, 12, "Yellow", R); b.at("Headboard", 3350, 2430, U, 280, 20, 170, "Desk", R)
    for x in (3140, 3560): b.at("Bedside Table", x, 2400, U, 60, 60, 60, "Desk", R)
    b.box("Dresser", XE + 20, XE + 90, 1300, 1800, U, U + 110, "Desk", R); b.box("Vanity Mirror", XE + 16, XE + 20, 1400, 1700, U + 120, U + 280, "Glass", R, collide=False)
    b.box("Wardrobe", 2100, 2700, Y1 - 90, Y1 - 20, U, U + 250, "White", R); b.box("Rug", 2400, 3200, 1100, 1700, U, U + 2, "Yellow", R, collide=False); b.sofa("Chaise", 2300, 900, 220, 80, "-y", "White", R, z0=U)
    b.at("Landing Table", 3700, 0, U, 70, 240, 85, "Desk", "Stair Hall"); b.plant("Landing Plant", 1900, -550, z0=U); b.plant("Landing Plant", 1900, 550, z0=U)
    # --- Dec 14: a wing on the south side (game room, home gym, garage) through a door in the living room
    YS = -5850.0
    b.wall_y("Annex Wall", YS, X0 - 20, X1 + 20, H); b.wall_x("Annex Wall", X0, YS, Y0, H); b.wall_x("Annex Wall", X1, YS, Y0, H)
    b.wall_x("Annex Wall", XE, YS, Y0, H, doors=((-3400, 200),), door_h=250); b.wall_y("Annex Wall", -4200, XE, X1, H, doors=((2800, 220),), door_h=250)
    b.box("Annex Ceiling", X0 - 20, X1 + 20, YS - 20, Y0, H, H + 20, "White", "Walls", shadow=False)
    R = "Game Room"
    b.box("Game Room Floor", X0 + 15, XE - 15, YS + 15, Y0 - 15, 0, 2, "GymWood", R, collide=False)
    b.at("Pool Table", 300, -4300, 70, 280, 150, 10, "Green", R); b.at("Pool Table Rim", 300, -4300, 65, 300, 170, 8, "Desk", R)
    for dx in (-120, 120):
        for dy in (-60, 60): b.at("Pool Table Leg", 300 + dx, -4300 + dy, 0, 16, 16, 65, "Desk", R)
    b.prop("Game Room TV", "TV", X0 + 60, -3300, 60, 0, R); b.box("Game TV Unit", X0 + 20, X0 + 100, -3700, -2900, 0, 60, "Chalkboard", R)
    b.prop("Game Room Sofa", "Sofa", -200, -3300, 0, 180, R); b.ball("Beanbag", -500, -3800, 35, 110, "Curtain", R); b.ball("Beanbag", -500, -2900, 35, 110, "Chalkboard", R)
    for k, x in enumerate((900, 1200, 1500)): b.at("Arcade Cabinet", x, YS + 70, 0, 90, 90, 190, "Chalkboard", R); b.box("Arcade Screen", x - 30, x + 30, YS + 114, YS + 118, 120, 170, ("Green", "Curtain", "Yellow")[k], R, collide=False)
    b.at("Bar Counter", -500, YS + 300, 0, 600, 80, 110, "Chalkboard", R); b.at("Bar Top", -500, YS + 300, 110, 620, 90, 6, "Desk", R)
    for x in (-700, -500, -300): b.cyl("Bar Stool", x, YS + 420, 0, 75, 38, "Metal", R)
    b.box("Dartboard", X0 + 18, X0 + 24, -5025, -4975, 150, 200, "Curtain", R, collide=False)
    R = "Home Gym"
    b.box("Gym Floor", XE + 15, X1 - 15, -4185, Y0 - 15, 0, 2, "Chalkboard", R, collide=False); b.box("Gym Mirror", 2000, 3700, Y0 - 22, Y0 - 16, 30, 330, "Glass", R, collide=False)
    for x in (2200, 2700): b.at("Treadmill", x, -2900, 0, 90, 200, 40, "Chalkboard", R); b.at("Treadmill Rail", x, -2820, 40, 90, 20, 100, "Metal", R)
    b.at("Weight Bench", 3300, -3300, 0, 60, 180, 45, "Curtain", R); b.at("Weight Rack", 3650, -3300, 0, 80, 300, 120, "Metal", R); b.at("Yoga Mat", 2400, -3700, 0, 200, 80, 2, "Green", R, collide=False)
    b.at("Punching Bag", 2000, -3800, 0, 50, 50, 60, "Metal", R); b.cyl("Punching Bag", 2000, -3800, 80, 200, 50, "Curtain", R)
    R = "Garage"
    b.box("Garage Floor", XE + 15, X1 - 15, YS + 15, -4215, 0, 2, "Concrete", R, collide=False)
    b.prop("Car", "Car", 2600, -5300, 0, 0, R); b.prop("Car", "Car", 2600, -4750, 0, 0, R)
    b.box("Garage Door", X1 - 25, X1 - 15, -5700, -4400, 0, 300, "Metal", R, collide=False); b.shelf("Garage Shelves", XE + 20, XE + 70, -5700, -4900, 240, folder=R)
    b.at("Tool Chest", 2100, -4350, 0, 150, 70, 110, "Curtain", R)
    # --- Dec 14: the back garden through the sunroom (pool, gazebo, fountain), with the neighbours' houses beyond the hedge
    import dec14_houses as dh; importlib.reload(dh)
    dh.garden(b, "Curtain", door_x=2600.0, x1=X1)
    R = "Garden"
    b.box("Pool Edge", -400, 1600, 3600, 3660, 0, 90, "White", R); b.box("Pool Edge", -400, 1600, 4840, 4900, 0, 90, "White", R)
    b.box("Pool Edge", -400, -340, 3600, 4900, 0, 90, "White", R); b.box("Pool Edge", 1540, 1600, 3600, 4900, 0, 90, "White", R)
    b.box("Pool Water", -340, 1540, 3660, 4840, 0, 75, "Glass", R)
    for x in (-300, 300, 900): b.at("Sun Lounger", x, 5250, 0, 90, 200, 35, "Chalkboard", R); b.at("Lounger Back", x, 5360, 35, 90, 20, 50, "Chalkboard", R)
    for dx in (-250, 250):
        for dy in (-250, 250): b.cyl("Gazebo Post", 2900 + dx, 4600 + dy, 0, 300, 20, "White", R)
    b.box("Gazebo Roof", 2600, 3200, 4300, 4900, 300, 330, "Chalkboard", R, collide=False); b.at("Gazebo Table", 2900, 4600, 0, 140, 140, 75, "Desk", R)
    b.cyl("Fountain Basin", 2900, 3500, 0, 60, 300, "Concrete", R); b.cyl("Fountain Water", 2900, 3500, 50, 58, 270, "Glass", R, collide=False); b.cyl("Fountain Column", 2900, 3500, 0, 180, 40, "Concrete", R); b.ball("Fountain Top", 2900, 3500, 200, 70, "Concrete", R, collide=False)
    save("/Game/ThirdPerson/Maps/SamsHouse/SamsHouse")

# =====================================================================================================================
elif name == "Beach":
    b = blockout.Build("Blockout", 0.0); rnd = random.Random(31)
    cols = ("Curtain", "Yellow", "White", "Green")
    # changing huts in a row behind the boardwalk palms
    for i, x in enumerate(range(-3300, -1199, 420)):
        b.at("Changing Hut", x, -2950, 0, 220, 220, 240, cols[i % 4], "Huts"); b.at("Hut Roof", x, -2950, 240, 260, 260, 16, "White", "Huts"); b.box("Hut Door", x - 45, x + 45, -2842, -2836, 0, 200, "Door", "Huts", collide=False)
    # sun loungers beside the umbrellas that are already here
    for i, (x, y) in enumerate(((-6200, -600), (-5200, 900), (-3600, -1400), (-3000, 1500), (-500, -900), (300, 1300), (2600, -1200), (3600, 700), (4300, -400), (6300, 600), (6700, -1500), (-6900, 1700))):
        b.at("Sun Lounger", x - 150, y + 30, 18, 60, 150, 8, cols[(i + 2) % 4], "Loungers"); b.at("Lounger Back", x - 150, y - 70, 24, 60, 60, 8, cols[(i + 2) % 4], "Loungers", roll=-35.0); b.at("Lounger Legs", x - 150, y + 20, 0, 50, 130, 18, "Desk", "Loungers")
    # rocky cove at the west end, with a tide pool
    for x, y, d in ((-7450, 1900, 900), (-6900, 2500, 700), (-7500, 2900, 1100), (-6700, 3500, 800), (-7300, 3900, 900), (-6400, 2000, 500)):
        b.ball("Cove Rock", x, y, d * 0.18, d, "Concrete", "Cove")
    b.cyl("Tide Pool", -6500, 2900, 0, 3, 420, "Glass", "Cove", collide=False); b.ball("Starfish Rock", -6400, 2750, 5, 60, "Curtain", "Cove", collide=False)
    # boats by the pier, and one out at sea
    for x, y, m in ((4680, 3300, "White"), (5320, 4000, "Curtain")):
        b.at("Rowing Boat", x, y, -40, 130, 340, 55, m, "Boats"); b.at("Boat Bench", x, y - 60, 15, 120, 30, 6, "Desk", "Boats"); b.at("Boat Bench", x, y + 70, 15, 120, 30, 6, "Desk", "Boats")
    b.at("Sailing Boat", -2500, 9500, -40, 260, 800, 90, "White", "Boats", collide=False); b.cyl("Mast", -2500, 9500, 50, 900, 16, "Desk", "Boats", collide=False)
    b.box("Sail", -2504, -2496, 9150, 9480, 120, 850, "White", "Boats", collide=False)
    for x, y in ((-5000, 6000), (0, 6600), (4500, 6200)): b.ball("Buoy", x, y, -5, 90, "Curtain", "Boats", collide=False)
    # surfboards, showers, snack-bar stools, a sandcastle
    b.box("Surfboard Rack", 2000, 2400, -2630, -2610, 0, 140, "Desk", "Surf")
    for i, x in enumerate((2060, 2150, 2240, 2330)): b.at("Surfboard", x, -2590, 0, 55, 10, 230, cols[i], "Surf", roll=8.0)
    for x in (-800, 3600): b.cyl("Shower Post", x, -3300, 0, 230, 10, "Metal", "Showers"); b.at("Shower Head", x, -3270, 215, 20, 60, 8, "Metal", "Showers", collide=False); b.at("Shower Base", x, -3260, 0, 110, 110, 4, "Concrete", "Showers", collide=False)
    for x in (-4720, -4580, -4440, -4300): b.cyl("Snack Bar Stool", x, -3540, 24, 90, 36, "Metal", "Shack")
    b.at("Sandcastle", 1000, 2300, 0, 120, 120, 40, "Yellow", "Sandcastle")
    for dx, dy in ((-50, -50), (50, -50), (-50, 50), (50, 50)): b.cyl("Sandcastle Tower", 1000 + dx, 2300 + dy, 0, 75, 36, "Yellow", "Sandcastle"); b.box("Sandcastle Roof", 1000 + dx - 20, 1000 + dx + 20, 2300 + dy - 20, 2300 + dy + 20, 75, 110, "Yellow", "Sandcastle", shape="Cone", collide=False)
    b.at("Bucket", 1130, 2380, 0, 26, 26, 28, "Curtain", "Sandcastle", collide=False)
    # a kiosk that rents boards, and deck chairs on the boardwalk
    b.at("Rental Kiosk", 2200, -3050, 0, 300, 240, 260, "Green", "Kiosk"); b.at("Kiosk Roof", 2200, -3050, 260, 360, 300, 16, "Yellow", "Kiosk"); b.at("Kiosk Counter", 2200, -2915, 95, 260, 40, 8, "Desk", "Kiosk")
    # people: strolling the boardwalk, watching the volleyball, standing by the water
    b.point("Volleyball Net (people face this)", "Beach_Net", -1800, 300); b.point("The Sea (people face this)", "Beach_Sea", 0, 6000)
    b.people("Boardwalk Walkers", (-7200, -3800), (7200, -3800), 8, "None", walking=True)
    b.people("Volleyball Watchers", (-2500, -300), (-2500, 900), 4, "Beach_Net"); b.people("Paddlers", (-1200, 3150), (1800, 3150), 5, "Beach_Sea"); b.people("Snack Queue", (-4650, -3380), (-4350, -3380), 3, "Beach_Sea")
    save("/Game/ThirdPerson/Maps/Beach/Beach")
else:
    print("nothing to build for", name)
