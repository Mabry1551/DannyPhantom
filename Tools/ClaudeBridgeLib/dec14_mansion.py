"""Dec 14: Vlad's mansion made huge. The old house stays as it is; new wings are built onto it:
 - East wing (two floors) behind the house, reached from the entrance hall, the dining room and the library:
   ground: long portrait corridor, banquet hall, Vlad's study, a rotunda with a double staircase, kitchen,
   billiards room, wine cellar, indoor pool, private cinema; upstairs: Vlad's bedroom suite, a football
   memorabilia room, an observatory, an armoury, two guest suites, an art gallery.
 - A glass conservatory (open to the sky) at the far end of the corridor.
 - North wing off the ballroom: music room and hall of portraits.
Doorways through the old outer walls are cut with subtractive brushes (folder Dec14/Doorways): nothing of the old
walls is deleted, and deleting those cut brushes (then Build > Build Geometry) closes the walls again.
Everything new is in folder Wings (rebuilt on a re-run)."""
import unreal, importlib
import blockout; importlib.reload(blockout)
eal = unreal.EditorAssetLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
XW0, XW1, YS, YN = 3930.0, 13930.0, -6000.0, 6000.0       # east wing
RX0, RX1, RY = 8000.0, 10200.0, 1600.0                     # rotunda
H, UF, H2 = 900.0, 920.0, 1620.0                           # ground ceiling, upstairs floor, upstairs ceiling
CUTS = {  # label: (centre x, y, size x, size y, height)
    "Doorway Cut - Hall to East Wing": (3906, -100, 300, 500, 650),
    "Doorway Cut - Dining Room to Banquet Hall": (3906, 2000, 300, 320, 420),
    "Doorway Cut - Library to Study": (3906, -2900, 300, 260, 340),
    "Doorway Cut - Ballroom to North Wing": (-600, 6046, 400, 300, 600),
}

def cut_doorways(w):
    src = next(a for a in eas.get_all_level_actors() if a.get_actor_label() == "Box Brush2")
    have = {a.get_actor_label(): a for a in eas.get_all_level_actors() if str(a.get_folder_path()) == "Dec14/Doorways"}
    for lab, (x, y, sx, sy, h) in CUTS.items():
        c = have.get(lab) or eas.duplicate_actor(src, w, unreal.Vector(0, 0, 0))
        c.set_actor_label(lab); c.set_folder_path("Dec14/Doorways"); c.set_editor_property("brush_type", unreal.BrushType.BRUSH_SUBTRACT)
        c.set_actor_rotation(unreal.Rotator(0, 0, 0), False); c.set_actor_scale3d(unreal.Vector(sx / 200.0, sy / 200.0, h / 200.0))
        c.set_actor_location(unreal.Vector(x, y, -174 + h / 2.0), False, False)
    unreal.SystemLibrary.execute_console_command(w, "MAP REBUILD")

def frame(b, name, x, y, width, h, along_y=True, folder="Doorways"):
    """A dark wood frame round a doorway on the east/north side of an old wall."""
    if along_y:   # doorway in a wall running along y (faces x)
        b.box(name, x, x + 30, y - width / 2 - 40, y - width / 2, 0, h + 40, "Desk", folder); b.box(name, x, x + 30, y + width / 2, y + width / 2 + 40, 0, h + 40, "Desk", folder)
        b.box(name, x, x + 30, y - width / 2 - 40, y + width / 2 + 40, h, h + 40, "Desk", folder)
    else:
        b.box(name, x - width / 2 - 40, x - width / 2, y, y + 30, 0, h + 40, "Desk", folder); b.box(name, x + width / 2, x + width / 2 + 40, y, y + 30, 0, h + 40, "Desk", folder)
        b.box(name, x - width / 2 - 40, x + width / 2 + 40, y, y + 30, h, h + 40, "Desk", folder)

def chandelier(b, x, y, z_top, folder, d=240):
    b.cyl("Chandelier Chain", x, y, z_top - 200, z_top, 8, "Metal", folder, collide=False); b.ball("Chandelier", x, y, z_top - 260, d, "Yellow", folder, collide=False)

def east_wing(b):
    # --- floors, roof, outer walls
    b.box("Wing Floor", XW0 - 40, XW1 + 30, YS - 30, YN + 30, -25, 0, "GymWood", "Structure")
    b.box("Wing Roof", XW0 - 40, XW1 + 30, YS - 30, YN + 30, H2, H2 + 25, "White", "Structure", shadow=False)
    b.wall_y("Wing Outer Wall", YS, XW0 - 20, XW1 + 20, H2); b.wall_y("Wing Outer Wall", YN, XW0 - 20, XW1 + 20, H2)
    b.wall_x("Wing Outer Wall", XW1, YS, YN, H2, doors=((0, 600),), door_h=600)
    b.wall_x("Wing Upper West Wall", XW0 + 15, YS, YN, H2 - UF, z0=UF)
    # upstairs floor everywhere except the rotunda's middle (open to both floors) - with a bridge and a landing
    for x0, x1, y0, y1 in ((XW0, RX0, YS, YN), (RX1, XW1, YS, YN), (RX0, RX1, RY, YN), (RX0, RX1, YS, -RY), (RX1 - 200, RX1, -RY, RY), (RX0, RX1 - 200, -300, 300)):
        b.box("Upper Floor", x0, x1, y0, y1, H, UF, "GymWood", "Structure", shadow=False)
    for y0, y1 in ((-RY + 350, -300), (300, RY - 350)): b.box("Landing Rail", RX1 - 206, RX1 - 198, y0, y1, UF, UF + 100, "Trim", "Rotunda")
    for y in (-306, 300): b.box("Bridge Rail", RX0, RX1 - 200, y, y + 6, UF, UF + 100, "Trim", "Rotunda")
    # --- ground floor walls
    up = H2 - UF
    b.wall_y("Corridor Wall", -600, XW0, RX0, H, doors=((6000, 300),), door_h=320); b.wall_y("Corridor Wall", 600, XW0, RX0, H, doors=((6000, 400),), door_h=360)
    b.wall_y("Corridor Wall", -600, RX1, XW1, H, doors=((12000, 300),), door_h=320); b.wall_y("Corridor Wall", 600, RX1, XW1, H, doors=((12000, 400),), door_h=360)
    for x in (RX0, RX1):
        b.wall_x("Rotunda Wall", x, -RY, -600, H2); b.wall_x("Rotunda Wall", x, 600, RY, H2)
        b.wall_x("Room Wall", x, RY, YN, H, doors=((4000, 200),) if x == RX0 else ((3000, 240),), door_h=260); b.wall_x("Room Wall", x, YS, -RY, H, doors=((-4800, 200),) if x == RX1 else (), door_h=260)
    # ground doors to the kitchen and billiards room sit past the foot of the stairs, under the landing
    b.wall_y("Rotunda Wall", RY, RX0, RX1, H, doors=((10100, 160),), door_h=260); b.wall_y("Rotunda Wall", -RY, RX0, RX1, H, doors=((10100, 160),), door_h=260)
    b.wall_y("Rotunda Upper Wall", RY, RX0, RX1, up, doors=((10050, 160),), z0=UF); b.wall_y("Rotunda Upper Wall", -RY, RX0, RX1, up, doors=((10050, 160),), z0=UF)
    b.wall_y("Room Wall", -3800, RX0, RX1, H, doors=((9100, 200),), door_h=250)
    # --- upstairs walls
    b.wall_y("Upper Corridor Wall", -600, XW0, RX0, up, doors=((6000, 200),), z0=UF); b.wall_y("Upper Corridor Wall", 600, XW0, RX0, up, doors=((6000, 200),), z0=UF)
    b.wall_y("Upper Corridor Wall", -600, RX1, XW1, up, doors=((12000, 200),), z0=UF); b.wall_y("Upper Corridor Wall", 600, RX1, XW1, up, doors=((11100, 180), (13000, 180)), z0=UF)
    for x in (RX0, RX1): b.wall_x("Upper Room Wall", x, RY, YN, up, z0=UF); b.wall_x("Upper Room Wall", x, YS, -RY, up, z0=UF)
    b.wall_x("Upper Room Wall", 12000, 600, YN, up, z0=UF)
    # --- the old house's doorways, framed on this side
    frame(b, "Doorway Frame", XW0 - 6, -100, 500, 650); frame(b, "Doorway Frame", XW0 - 6, 2000, 320, 420); frame(b, "Doorway Frame", XW0 - 6, -2900, 260, 340)

    # ===== ground floor rooms
    R = "Portrait Corridor"
    b.box("Corridor Carpet", XW0 + 50, XW1 - 50, -220, 220, 0, 2, "Curtain", R, collide=False)
    for k, x in enumerate((4700, 5400, 6800, 7500, 10800, 11400, 12700, 13400)):     # clear of the doors at 6000 and 12000
        for y, sgn in ((-585, 1), (585, -1)):
            b.box("Portrait", x - 120, x + 120, y + sgn * 2, y + sgn * 8, 250, 560, ("Chalkboard", "Green", "Curtain")[k % 3], R, collide=False)
            b.box("Portrait Frame", x - 140, x + 140, y, y + sgn * 4, 230, 580, "Yellow", R, collide=False)
    for x in (5000, 7000, 11000, 13000): chandelier(b, x, 0, H, R, 180)
    for x in (5200, 7200, 11200, 13200):
        for y in (-470, 470): b.at("Suit of Armour", x, y, 0, 60, 60, 190, "Metal", R); b.ball("Armour Helmet", x, y, 210, 45, "Metal", R, collide=False)
    R = "Banquet Hall"                                                   # N1
    b.box("Banquet Table", 5000, 7400, 2700, 3200, 75, 85, "Desk", R)
    for x in range(5100, 7400, 400): b.at("Table Leg", x, 2950, 0, 20, 300, 75, "Desk", R)
    for x in range(5200, 7300, 300): b.chair("Banquet Chair", x, 2550, "-y", "Curtain", R); b.chair("Banquet Chair", x, 3350, "+y", "Curtain", R)
    b.chair("Head Chair", 4850, 2950, "-x", "Yellow", R); b.chair("Head Chair", 7550, 2950, "+x", "Yellow", R)
    for x in (5500, 6200, 6900): b.cyl("Candelabra", x, 2950, 85, 170, 20, "Yellow", R, collide=False); chandelier(b, x, 2950, H, R, 300)
    b.box("Banquet Fireplace", 5800, 6600, YN - 140, YN - 20, 0, 400, "Brick", R); b.box("Fireplace Opening", 5950, 6450, YN - 150, YN - 138, 0, 220, "Chalkboard", R, collide=False)
    b.box("Banquet Rug", 4700, 7700, 2200, 3700, 0, 2, "Green", R, collide=False); b.box("Serving Table", 7700, 7950, 1000, 2000, 0, 90, "Desk", R)
    for y in (1300, 4500): b.box("Tapestry", XW0 + 30, XW0 + 36, y - 400, y + 400, 150, 750, "Green", R, collide=False)
    R = "Vlad's Study"                                                   # S1
    b.table("Study Desk", 6000, -4800, 320, 140, folder=R); b.chair("Study Chair", 6000, -4950, "-y", "Curtain", R); b.prop("Study Computer", "Computer", 6050, -4790, 74, 90, R)
    for x in (4600, 5100, 6900, 7400): b.shelf("Study Bookcase", x - 220, x + 220, YS + 20, YS + 80, 500, folder=R)
    b.box("Study Fireplace", XW0 + 40, XW0 + 160, -2200, -1400, 0, 320, "Brick", R); b.sofa("Leather Chair", 4600, -1800, 110, 110, "-x", "Curtain", R); b.sofa("Leather Chair", 4600, -2500, 110, 110, "-x", "Curtain", R)
    b.cyl("Globe Stand", 7400, -1500, 0, 90, 24, "Desk", R); b.ball("Globe", 7400, -1500, 135, 100, "Green", R)
    b.box("Vlad's Portrait", 5800, 6200, -612, -606, 280, 720, "Chalkboard", R, collide=False); b.box("Portrait Frame", 5770, 6230, -616, -612, 250, 750, "Yellow", R, collide=False)
    b.box("Study Rug", 5300, 6700, -5200, -3800, 0, 2, "Green", R, collide=False); chandelier(b, 6000, -3200, H, R)
    R = "Rotunda"
    b.box("Rotunda Floor", RX0 + 20, RX1 - 20, -RY + 20, RY - 20, 0, 3, "White", R, collide=False)
    for sgn in (-1, 1): b.stairs("Grand Stair", RX0 + 200, (1250 if sgn > 0 else -1550), "x", 1, 300, 36, rise=25.0, run=50.0, mat="Desk", folder="Rotunda/Stairs")
    for y in (-RY + 100, RY - 100): b.cyl("Rotunda Column", RX0 + 100, y, 0, H2, 90, "White", R)
    chandelier(b, 9100, 0, H2, R, 400); b.box("Rotunda Rug", RX0 + 300, RX1 - 300, -500, 500, 3, 5, "Curtain", R, collide=False)
    R = "Kitchen"                                                        # N2
    b.box("Kitchen Counter", RX0 + 30, RX1 - 30, YN - 100, YN - 20, 0, 90, "White", R); b.box("Counter Top", RX0 + 20, RX1 - 20, YN - 105, YN - 20, 90, 96, "Desk", R)
    b.box("Range Hood", 8800, 9400, YN - 90, YN - 20, 250, 360, "Metal", R, collide=False); b.box("Stove", 8800, 9400, YN - 100, YN - 20, 96, 100, "Chalkboard", R, collide=False)
    b.prop("Kitchen Fridge", "Fridge", RX1 - 70, 4800, 0, 180, R); b.prop("Kitchen Fridge", "Fridge", RX1 - 70, 5300, 0, 180, R)
    b.box("Kitchen Island", 8500, 9700, 3300, 3700, 0, 95, "White", R); b.box("Island Top", 8480, 9720, 3280, 3720, 95, 101, "Desk", R)
    b.box("Pot Rack", 8700, 9500, 3450, 3550, 330, 340, "Metal", R, collide=False); b.at("Prep Table", 9100, 2300, 0, 600, 150, 90, "Metal", R)
    R = "Billiards Room"                                                 # S2 north
    b.at("Billiard Table", 9100, -2700, 70, 300, 160, 10, "Green", R); b.at("Billiard Table Rim", 9100, -2700, 65, 320, 180, 8, "Desk", R)
    for dx in (-130, 130):
        for dy in (-65, 65): b.at("Billiard Table Leg", 9100 + dx, -2700 + dy, 0, 18, 18, 65, "Desk", R)
    b.box("Cue Rack", RX0 + 20, RX0 + 30, -3000, -2400, 120, 260, "Desk", R, collide=False); b.sofa("Club Chair", RX1 - 200, -2000, 110, 110, "+x", "Curtain", R)
    b.at("Bar", 8500, -3600, 0, 600, 80, 110, "Desk", R); chandelier(b, 9100, -2700, H, R, 160)
    R = "Wine Cellar"                                                    # S2 south
    b.box("Cellar Floor", RX0 + 20, RX1 - 20, YS + 20, -3820, 0, 2, "Brick", R, collide=False)
    for x in (8300, 8800, 9400, 9900):
        b.at("Wine Rack", x, -4900, 0, 300, 120, 280, "Bark", R)
        for z in (40, 110, 180, 250): b.box("Bottles", x - 140, x + 140, -4964, -4958, z, z + 30, "Green", R, collide=False)
    for y in (-5700,): b.cyl("Barrel", 8400, y, 0, 140, 140, "Bark", R); b.cyl("Barrel", 8800, y, 0, 140, 140, "Bark", R); b.cyl("Barrel", 9200, y, 0, 140, 140, "Bark", R)
    b.at("Tasting Table", 9600, -4200, 0, 200, 100, 90, "Desk", R)
    R = "Indoor Pool"                                                    # N3
    b.box("Pool Deck", RX1 + 20, XW1 - 20, 620, YN - 20, 0, 3, "White", R, collide=False)
    b.box("Pool Edge", 10800, 13300, 1800, 1860, 0, 60, "White", R); b.box("Pool Edge", 10800, 13300, 4740, 4800, 0, 60, "White", R)
    b.box("Pool Edge", 10800, 10860, 1800, 4800, 0, 60, "White", R); b.box("Pool Edge", 13240, 13300, 1800, 4800, 0, 60, "White", R)
    b.box("Pool Water", 10860, 13240, 1860, 4740, 0, 50, "Glass", R)
    for x in (10900, 11600, 12300, 13000):
        for y in (900, 5600): b.cyl("Pool Column", x, y, 0, H, 70, "White", R)
    for x in (11000, 11800, 12600): b.at("Pool Lounger", x, 5300, 0, 90, 200, 35, "Chalkboard", R); b.at("Lounger Back", x, 5410, 35, 90, 20, 50, "Chalkboard", R)
    b.at("Towel Stand", 13700, 1200, 0, 120, 60, 150, "Desk", R); b.plant("Pool Plant", 10500, 5700, s=1.5); b.plant("Pool Plant", 13700, 5700, s=1.5)
    R = "Cinema"                                                         # S3
    b.box("Cinema Screen", 10700, 13400, YS + 24, YS + 30, 150, 750, "White", R, collide=False); b.box("Screen Frame", 10650, 13450, YS + 20, YS + 24, 120, 780, "Chalkboard", R, collide=False)
    for k, y in enumerate((-4300, -3600, -2900, -2200)):
        if k: b.box("Seat Riser", RX1 + 30, XW1 - 30, y - 300, (y + 350) if k < 3 else -640, 0, k * 30, "Curtain", R)
        for x in range(10800, 13400, 350): b.sofa("Cinema Seat", x, y, 120, 110, "+y", "Curtain", R, z0=k * 30)
    for x in (RX1 + 25, XW1 - 25): b.box("Cinema Curtain", x - 4, x + 4, YS + 30, -700, 0, H, "Curtain", R, collide=False)
    b.at("Popcorn Machine", 13700, -1000, 0, 90, 70, 160, "Yellow", R)

    # ===== upstairs rooms
    R = "Vlad's Bedroom"                                                 # N1 up
    z = UF
    b.at("Four-Poster Bed", 6000, YN - 250, z, 320, 380, 60, "Curtain", R); b.at("Bedspread", 6000, YN - 300, z + 60, 315, 300, 14, "Green", R); b.at("Headboard", 6000, YN - 440, z, 340, 20, 220, "Desk", R)
    for dx in (-150, 150):
        for dy in (-180, 180): b.cyl("Bed Post", 6000 + dx, YN - 250 + dy, z, z + 400, 14, "Desk", R)
    b.box("Bed Canopy", 5830, 6170, YN - 450, YN - 50, z + 400, z + 408, "Green", R, collide=False)
    for x in (5600, 6400): b.at("Nightstand", x, YN - 100, z, 80, 70, 70, "Desk", R)
    b.at("Cat Bed", 7300, YN - 300, z, 120, 120, 30, "Curtain", R); b.ball("Cat Bed Cushion", 7300, YN - 300, z + 40, 90, "White", R, collide=False)
    b.box("Bedroom Fireplace", XW0 + 40, XW0 + 160, 2800, 3600, z, z + 300, "Brick", R); b.sofa("Fireside Chair", 4600, 3200, 110, 110, "-x", "Green", R)
    b.box("Wardrobe", 7700, 7970, 1200, 2600, z, z + 300, "Desk", R); b.prop("Bedroom TV", "TV", 6000, 700, z + 80, 90, R); b.at("TV Cabinet", 6000, 700, z, 300, 80, 80, "Desk", R)
    b.box("Bedroom Rug", 5000, 7000, 2500, 4800, z, z + 2, "Green", R, collide=False); chandelier(b, 6000, 3500, H2, R)
    R = "Football Room"                                                  # S1 up: green-and-gold sports memorabilia
    for k, x in enumerate(range(4400, 7800, 500)):
        b.box("Framed Jersey", x - 120, x + 120, YS + 24, YS + 30, z + 150, z + 450, ("Green", "Yellow")[k % 2], R, collide=False)
    for x in (4800, 5800, 6800): b.at("Display Case", x, -3000, z, 160, 160, 100, "Desk", R); b.at("Display Glass", x, -3000, z + 100, 150, 150, 120, "Glass", R); b.ball("Signed Ball", x, -3000, z + 150, 50, "Bark", R, collide=False)
    for x in (4600, 7400): b.box("Pennant", x - 200, x + 200, -615, -609, z + 300, z + 420, ("Green", "Yellow")[x > 6000], R, collide=False)
    b.prop("Game TV", "TV", XW0 + 70, -3000, z + 70, 0, R); b.at("TV Stand", XW0 + 70, -3000, z, 80, 300, 70, "Desk", R)
    b.prop("Game Sofa", "Sofa", 4900, -3000, z, 180, R); b.box("Team Rug", 4400, 5600, -3800, -2200, z, z + 2, "Green", R, collide=False)
    R = "Observatory"                                                    # N2 up
    b.cyl("Telescope Stand", 9100, 4000, z, z + 120, 60, "Metal", R); b.box("Telescope", 9000, 9500, 3950, 4050, z + 140, z + 200, "Metal", R, pitch=-25.0)
    b.box("Star Chart", RX0 + 24, RX0 + 30, 2500, 5000, z + 150, z + 550, "Chalkboard", R, collide=False); b.table("Chart Table", 9100, 2600, 300, 140, folder=R, z0=z)
    b.box("Skylight Glass", RX0 + 300, RX1 - 300, 3000, 5200, H2 - 6, H2 - 1, "Glass", R, collide=False)
    R = "Armoury"                                                        # S2 up
    for x in range(8300, 10000, 400): b.at("Suit of Armour", x, YS + 120, z, 60, 60, 190, "Metal", R); b.ball("Armour Helmet", x, YS + 120, z + 210, 45, "Metal", R, collide=False)
    for y in (-4200, -3000): b.box("Crossed Swords", RX0 + 22, RX0 + 28, y - 150, y + 150, z + 250, z + 280, "Metal", R, collide=False, roll=35.0); b.box("Shield", RX0 + 24, RX0 + 30, y - 80, y + 80, z + 200, z + 360, "Yellow", R, collide=False)
    b.at("Weapon Rack", 9100, -2000, z, 500, 60, 200, "Desk", R)
    R = "Guest Suite A"                                                  # N3 up, west half
    b.prop("Guest Bed A", "Bed", 11100, YN - 130, z, -90, R); b.box("Guest Wardrobe", RX1 + 30, RX1 + 100, 2500, 3500, z, z + 260, "Desk", R)
    b.prop("Guest Sofa A", "Sofa", 11100, 2500, z, 90, R); b.prop("Guest TV A", "TV", 11100, 3300, z + 60, -90, R); b.at("TV Table", 11100, 3300, z, 200, 60, 60, "Desk", R)
    R = "Guest Suite B"                                                  # N3 up, east half
    b.prop("Guest Bed B", "Bed", 13000, YN - 130, z, -90, R); b.box("Guest Dresser", XW1 - 100, XW1 - 30, 2500, 3500, z, z + 120, "Desk", R)
    b.at("Writing Desk", 12500, 1200, z, 200, 80, 75, "Desk", R); b.prop("Guest Computer", "Computer", 12500, 1220, z + 75, -90, R)
    R = "Art Gallery"                                                    # S3 up
    for k, x in enumerate(range(10600, 13700, 600)):
        b.box("Painting", x - 180, x + 180, YS + 24, YS + 30, z + 150, z + 450, ("Curtain", "Green", "Yellow", "Chalkboard", "Glass")[k % 5], R, collide=False)
        b.box("Painting Frame", x - 200, x + 200, YS + 20, YS + 24, z + 130, z + 470, "Yellow", R, collide=False)
    for x in (11000, 12000, 13000): b.at("Sculpture Plinth", x, -3200, z, 120, 120, 110, "White", R); b.ball("Sculpture", x, -3200, z + 180, 110, ("White", "Metal", "Yellow")[(x // 1000) % 3], R)
    b.sofa("Gallery Bench", 12000, -1700, 400, 80, "-y", "Curtain", R, z0=z)

def conservatory(b):
    X0, X1, Y0, Y1 = XW1, XW1 + 5000, -4000.0, 4000.0
    R = "Conservatory"
    b.box("Conservatory Floor", X0 - 20, X1 + 20, Y0 - 20, Y1 + 20, -25, 0, "Concrete", R)
    b.box("Conservatory Path", X0, X1 - 300, -250, 250, 0, 3, "Brick", R, collide=False)
    for x0, x1, y0, y1 in ((X0, X1, Y0 - 15, Y0 + 15), (X0, X1, Y1 - 15, Y1 + 15), (X1 - 15, X1 + 15, Y0, Y1)):
        b.box("Glass Wall", x0, x1, y0, y1, 50, 800, "Glass", R); b.box("Glass Wall Base", x0, x1, y0, y1, 0, 50, "White", R)
    for x in range(int(X0) + 500, int(X1), 500):
        for y in (Y0, Y1): b.cyl("Glass Frame Post", x, y, 0, 820, 20, "White", R, collide=False)
    for y in range(int(Y0) + 500, int(Y1), 500): b.cyl("Glass Frame Post", X1, y, 0, 820, 20, "White", R, collide=False)
    for y in (Y0, Y1): b.box("Glass Frame Top", X0, X1, y - 15, y + 15, 800, 830, "White", R, collide=False)
    b.box("Glass Frame Top", X1 - 15, X1 + 15, Y0, Y1, 800, 830, "White", R, collide=False)
    b.cyl("Fountain Basin", X0 + 2500, 0, 0, 70, 500, "White", R); b.cyl("Fountain Water", X0 + 2500, 0, 60, 68, 460, "Glass", R, collide=False)
    b.cyl("Fountain Column", X0 + 2500, 0, 0, 220, 50, "White", R); b.ball("Fountain Bowl", X0 + 2500, 0, 230, 120, "White", R, collide=False)
    kinds = ("Round", "Palm", "Bushy", "Tall", "Pine")
    for k, (x, y) in enumerate(((X0 + 800, -2500), (X0 + 800, 2500), (X0 + 2000, -3000), (X0 + 2000, 3000), (X0 + 3500, -2600), (X0 + 3500, 2600), (X1 - 600, -1500), (X1 - 600, 1500))):
        b.cyl("Planter", x, y, 0, 60, 300, "Brick", R); b.tree("Conservatory Tree", x, y, 1.1, kinds[k % 5], R)
    for x in range(int(X0) + 600, int(X1) - 500, 700):
        for y in (-900, 900): b.at("Flower Bed", x, y, 0, 400, 200, 40, "Bark", R); b.ball("Flowers", x, y, 70, 160, ("Curtain", "Yellow", "Green")[(x // 700) % 3], R, collide=False)
    for y in (-1800, 1800): b.sofa("Garden Bench", X0 + 2500, y, 300, 80, "+y" if y > 0 else "-y", "White", R)
    b.cyl("Koi Pond", X1 - 1200, -2800, 0, 25, 700, "Glass", R)

def north_wing(b):
    X0, X1, Y0, Y1 = -1000.0, 3900.0, 6065.0, 10065.0
    b.box("North Wing Floor", X0 - 20, X1 + 20, Y0 - 25, Y1 + 20, -25, 0, "GymWood", "North Wing")
    b.box("North Wing Ceiling", X0 - 20, X1 + 20, Y0 - 25, Y1 + 20, H, H + 20, "White", "North Wing", shadow=False)
    b.wall_y("North Wing Wall", Y1, X0 - 15, X1 + 15, H); b.wall_x("North Wing Wall", X0, Y0, Y1, H); b.wall_x("North Wing Wall", X1, Y0, Y1, H)
    b.wall_x("North Wing Wall", 1400, Y0, Y1, H, doors=((8000, 300),), door_h=320)
    frame(b, "Doorway Frame", -600, Y0 - 1, 400, 600, along_y=False, folder="North Wing")
    R = "Music Room"
    b.at("Grand Piano", 200, 8300, 0, 320, 160, 100, "Chalkboard", R); b.at("Piano Lid", 200, 8300, 100, 320, 160, 8, "Chalkboard", R, pitch=-12.0); b.at("Piano Bench", 200, 8100, 0, 120, 45, 50, "Curtain", R)
    b.cyl("Harp", -500, 9300, 0, 200, 60, "Yellow", R); b.at("Cello Case", 900, 9700, 0, 60, 40, 170, "Bark", R)
    for x in (-400, 0, 400, 800): b.cyl("Music Stand", x, 7300, 0, 130, 8, "Metal", R, collide=False); b.chair("Music Chair", x, 7150, "-y", "Curtain", R)
    b.box("Music Rug", -600, 1100, 7800, 9000, 0, 2, "Curtain", R, collide=False); chandelier(b, 200, 8000, H, R, 260)
    R = "Hall of Portraits"
    for k, x in enumerate(range(1800, 3800, 500)):
        for y, sgn in ((Y1 - 16, -1),): b.box("Portrait", x - 150, x + 150, y, y + sgn * 6, 200, 600, ("Chalkboard", "Green", "Curtain")[k % 3], R, collide=False); b.box("Portrait Frame", x - 170, x + 170, y + 2, y + sgn * 2, 180, 620, "Yellow", R, collide=False)
    for x in (2000, 2900, 3600): b.at("Bust Plinth", x, 7000, 0, 80, 80, 120, "White", R); b.ball("Bust", x, 7000, 160, 70, "White", R)
    b.box("Portrait Hall Carpet", 1500, 3800, 7700, 8300, 0, 2, "Green", R, collide=False); b.sofa("Viewing Bench", 2650, 8800, 400, 80, "-y", "Curtain", R)
    chandelier(b, 2650, 8000, H, R, 220)

def run():
    if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(); assert w.get_name() == "VladsMansion", w.get_name()
    b = blockout.Build("Wings", -174.0)
    east_wing(b); conservatory(b); north_wing(b)
    cut_doorways(w)
    ok = unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/VladsMansion/VladsMansion")
    return "pieces %d, doorways %d, saved %s" % (b.n, len(CUTS), ok)
