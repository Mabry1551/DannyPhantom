"""Dec 14: bigger houses for Paulina, Tucker and Star. Each becomes a two-storey house (stairs in the back hall), with
the owner's bedroom upstairs (the clothes wardrobe moves there), more rooms of the owner's own, and a back garden
through a back door. Uses the reusable prop Blueprints (TV, sofa, fridge, bed, computer, car). Rebuilds only its own
folders (Blockout and the exit door/wardrobe). Run once per house: build(owner)."""
import sys, importlib, unreal
import blockout; importlib.reload(blockout)
eal = unreal.EditorAssetLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
OUTFITS = {"Paulina": ["/Game/Characters/Paulina/V2/MI_PaulinaV2_%s" % o for o in ("Normal", "Cheer", "Dance", "AtHome", "PhantomFan", "Base")]}
X0, X1, Y0, Y1, XE = -1000.0, 3800.0, -2600.0, 2600.0, 1800.0
H, U, H2 = 420.0, 440.0, 860.0                 # ground ceiling, upstairs floor, upstairs ceiling
SX0, SX1 = 2000.0, 3320.0                      # the stairs (along +x, in the back hall)
YB = 5850.0                                    # back of the garden

B = blockout.Build

def structure(b, wall="WallInterior", upstairs_doors_xe=False):
    """Outside walls, both floors' inside walls, the upper floor with its stair opening, stairs, ceiling."""
    b.wall_y("Outer Wall", Y0, X0 - 15, X1 + 15, H2); b.wall_y("Outer Wall", Y1, X0 - 15, X1 + 15, H2, doors=((2800, 200),), door_h=250)
    b.wall_x("Outer Wall", X0, Y0, Y1, H2, doors=((0, 220),), door_h=250); b.wall_x("Outer Wall", X1, Y0, Y1, H2)
    b.box("Front Door Panel", X0 - 18, X0 - 8, -110, 110, 0, 250, "Door", "Walls"); b.box("Back Door Frame", 2690, 2910, Y1 - 18, Y1 + 18, 250, 270, "Trim", "Walls")
    for y in (-700, 700): b.wall_y("Hall Wall", y, X0, X1, H, doors=((300, 320), (2600, 200)), door_h=260)
    b.wall_x("Inner Wall", XE, Y0, -700, H, doors=((-1650, 170),)); b.wall_x("Inner Wall", XE, 700, Y1, H, doors=((1650, 170),))
    for x0, x1, y0, y1 in ((X0, X1, Y0, -150), (X0, X1, 150, Y1), (X0, SX0, -150, 150), (SX1, X1, -150, 150)): b.box("Upper Floor", x0, x1, y0, y1, H, U, "GymWood", "Walls", shadow=False)
    b.stairs("Stairs", SX0, -150, "x", 1, 300, 22, rise=20.0, run=60.0, folder="Stairs")
    for y in (-156, 148): b.box("Landing Rail", SX0, SX1, y, y + 8, U, U + 100, "Trim", "Stairs")
    b.box("Landing Rail", SX0 - 6, SX0 + 2, -150, 150, U, U + 100, "Trim", "Stairs")
    for y in (-1500, 1500): b.wall_y("Room Wall", y, XE, X1, H, doors=((2800, 180),), door_h=240)
    up = H2 - U
    for y in (-1500, 1500): b.wall_y("Upstairs Room Wall", y, XE, X1, up, doors=((2800, 160),), z0=U)
    b.wall_y("Upstairs Wall", -700, X0, X1, up, doors=((300, 160), (2600, 160)), z0=U); b.wall_y("Upstairs Wall", 700, X0, X1, up, doors=((450, 160), (1350, 160), (2600, 160)), z0=U)
    b.wall_x("Upstairs Wall", XE, Y0, -700, up, doors=((-1650, 160),) if upstairs_doors_xe else (), z0=U); b.wall_x("Upstairs Wall", XE, 700, Y1, up, z0=U); b.wall_x("Upstairs Wall", 900, 700, Y1, up, z0=U)
    b.box("Ceiling", X0 - 20, X1 + 20, Y0 - 20, Y1 + 20, H2, H2 + 20, "White", "Walls", shadow=False)
    for x in (300, 2600):               # windows (glass panels on the outside walls)
        b.box("Window", x - 200, x + 200, Y0 + 16, Y0 + 22, 120, 300, "Glass", "Walls", collide=False); b.box("Window", x - 200, x + 200, Y0 + 16, Y0 + 22, U + 120, U + 300, "Glass", "Walls", collide=False)

def common_rooms(b, main, light, accent):
    # --- hall
    R = "Hall"; b.box("Hall Rug", -800, 1700, -250, 250, 0, 2, accent, R, collide=False); b.plant("Hall Plant", -880, -560); b.plant("Hall Plant", -880, 560)
    b.at("Hall Table", 1100, 620, 0, 240, 60, 85, "Desk", R); b.at("Coat Stand", -850, 380, 0, 30, 30, 190, "Desk", R); b.at("Shoe Rack", -700, -600, 0, 200, 50, 50, "Desk", R)
    # --- living room (ground, south-west)
    R = "Living Room"
    b.prop("TV", "TV", 450, Y0 + 70, 60, 90, R); b.box("TV Unit", 100, 800, Y0 + 20, Y0 + 100, 0, 60, "Desk", R)
    b.prop("Sofa", "Sofa", 450, -1350, 0, -90, R); b.table("Coffee Table", 450, -1900, 200, 90, h=45, folder=R)
    b.sofa("Armchair", -550, -1900, 100, 100, "-x", main, R); b.box("Fireplace", X0 + 20, X0 + 120, -2300, -1500, 0, 300, "Brick", R); b.box("Fireplace Opening", X0 + 118, X0 + 126, -2050, -1750, 0, 160, "Chalkboard", R, collide=False)
    b.box("Living Rug", -100, 1000, -2300, -1100, 0, 2, accent, R, collide=False); b.shelf("Bookcase", 1300, 1760, -760, -730, 280, folder=R); b.plant("Living Plant", 1650, -2450, s=1.3); b.at("Floor Lamp", 1000, -2450, 0, 30, 30, 190, "Metal", R)
    # --- kitchen and dining (ground, north-west)
    R = "Kitchen"
    b.box("Counter", -900, 900, Y1 - 90, Y1 - 20, 0, 90, light, R); b.box("Counter Top", -910, 910, Y1 - 95, Y1 - 20, 90, 96, "Desk", R)
    b.box("Wall Cupboards", -900, 900, Y1 - 60, Y1 - 20, 220, 330, light, R, collide=False); b.box("Stove", 200, 320, Y1 - 92, Y1 - 22, 96, 100, "Chalkboard", R, collide=False)
    b.box("Sink", -300, -150, Y1 - 85, Y1 - 30, 92, 97, "Metal", R, collide=False); b.prop("Fridge", "Fridge", 1200, Y1 - 60, 0, -90, R)
    b.box("Kitchen Island", -200, 400, 1500, 1750, 0, 95, light, R); b.box("Island Top", -215, 415, 1485, 1765, 95, 101, "Desk", R)
    for x in (-100, 100, 300): b.cyl("Stool", x, 1400, 0, 65, 38, "Metal", R)
    b.table("Dining Table", 1100, 1150, 380, 140, folder=R)
    for x in (970, 1230): b.chair("Dining Chair", x, 1040, "-y", folder=R); b.chair("Dining Chair", x, 1260, "+y", folder=R)
    b.box("Kitchen Window", -500, 500, Y1 - 22, Y1 - 16, 130, 210, "Glass", R, collide=False)
    # --- upstairs bathroom (north-west) and study (north, middle)
    R = "Bathroom"
    b.box("Bathroom Floor", X0 + 15, 885, 715, Y1 - 15, U, U + 2, "FloorTile", R, collide=False)
    b.box("Bathtub", -900, -300, Y1 - 220, Y1 - 30, U, U + 60, "White", R); b.box("Bath Water", -880, -320, Y1 - 200, Y1 - 50, U + 55, U + 58, "Glass", R, collide=False)
    b.at("Toilet", 600, Y1 - 80, U, 50, 70, 45, "White", R); b.at("Toilet Tank", 600, Y1 - 35, U + 45, 55, 25, 40, "White", R)
    b.at("Sink Cabinet", 80, 760, U, 160, 60, 85, "White", R); b.box("Bathroom Mirror", 0, 160, 718, 722, U + 120, U + 260, "Glass", R, collide=False)
    R = "Study"
    b.table("Study Desk", 1350, Y1 - 80, 240, 90, folder=R, z0=U); b.prop("Study Computer", "Computer", 1350, Y1 - 110, U + 74, -90, R); b.chair("Study Chair", 1350, Y1 - 180, "-y", folder=R, z0=U)
    b.shelf("Study Shelf", 960, 1000, 900, 1900, 240, z0=U, folder=R); b.plant("Study Plant", 1700, 850, z0=U)
    # --- upstairs: parents' room (north-east)
    R = "Parents Room"
    b.prop("Parents Bed", "Bed", 2800, Y1 - 130, U, -90, R)
    for x in (2560, 3040): b.at("Bedside Table", x, Y1 - 60, U, 60, 60, 60, "Desk", R)
    b.box("Dresser", XE + 20, XE + 90, 1650, 2250, U, U + 110, "Desk", R); b.box("Rug", 2400, 3200, 1650, 2250, U, U + 2, light, R, collide=False); b.plant("Parents Plant", 3650, 1650, z0=U)
    b.box("Wardrobe", 3200, 3700, Y1 - 90, Y1 - 20, U, U + 240, "White", R)
    # --- upstairs hall
    b.at("Landing Table", 3650, 0, U, 70, 240, 85, "Desk", "Stairs"); b.plant("Landing Plant", 1900, -550, z0=U); b.plant("Landing Plant", 1900, 550, z0=U)

def bedroom(b, owner, main, light, accent):
    """The owner's room, upstairs south-west. Returns where the clothes wardrobe goes."""
    R = "%s's Room" % owner
    b.prop("%s's Bed" % owner, "Bed", -400, Y0 + 130, U, 90, R)
    b.box("Bedspread Colour", -470, -330, Y0 + 30, Y0 + 230, U, U + 1, main, R, collide=False)
    b.at("Bedside Table", -600, Y0 + 60, U, 60, 60, 60, "Desk", R)
    b.table("Desk", 1250, Y0 + 70, 260, 90, folder=R, z0=U); b.prop("Computer", "Computer", 1250, Y0 + 100, U + 74, 90, R); b.chair("Desk Chair", 1250, Y0 + 170, "+y", main, R, z0=U)
    b.box("Wardrobe", XE - 90, XE - 20, -1300, -800, U, U + 250, main, R)
    b.box("Mirror", X0 + 16, X0 + 22, -1300, -900, U + 60, U + 260, "Glass", R, collide=False)
    b.box("Rug", -200, 900, -1900, -1000, U, U + 2, accent, R, collide=False); b.plant("Plant", 1650, -800, z0=U)
    b.prop("Bedroom TV", "TV", -880, -1500, U + 60, 0, R); b.at("TV Stand", -880, -1500, U, 60, 200, 60, "Desk", R)
    for i, x in enumerate((-200, 300, 800)): b.box("Poster", x - 70, x + 70, -722, -718, U + 130, U + 320, (main, accent, light)[i], R, collide=False)
    b.shelf("Bookcase", 1700, 1760, -2500, -1900, 240, z0=U, folder=R); b.ball("Beanbag", 300, -1000, U + 35, 110, accent, R); b.at("Dresser", 700, Y0 + 50, U, 200, 60, 100, "Desk", R)
    b.at("Toy Chest", -800, -900, U, 120, 70, 60, light, R); b.at("Laundry Hamper", 1600, -900, U, 50, 50, 70, "Curtain", R)
    return unreal.Vector(XE - 160, -1050, b.fz + U + 100)

def garden(b, main, door_x=2800.0, x1=X1):
    R = "Garden"
    X1 = x1
    b.box("Lawn", X0 + 25, X1 - 25, Y1 + 20, YB, 0, 3, "Grass", R, collide=False)
    b.box("Patio", 1900, X1 - 25, Y1 + 20, Y1 + 620, 0, 6, "Concrete", R)
    b.box("Back Step", door_x - 110, door_x + 110, Y1 + 15, Y1 + 80, 0, 18, "Concrete", R)
    for x0, x1, y0, y1 in ((X0 + 25, X0 + 95, Y1 + 20, YB), (X1 - 95, X1 - 25, Y1 + 20, YB), (X0 + 25, X1 - 25, YB - 70, YB)):
        b.box("Hedge", x0, x1, y0, y1, 0, 380, "Leaves", R)
    for x in (-500, 600, 1700, 2800): b.tree("Garden Tree", x, YB - 400, 1.5, ("Round", "Bushy", "Tall", "Round")[int(x / 1100) % 4])
    for y in (3700, 4900): b.tree("Garden Tree", X0 + 350, y, 1.3, "Pine"); b.tree("Garden Tree", X1 - 350, y, 1.3, "Tall")
    # next-door houses seen over the hedge (they also hide the tall plain walls round the garden)
    for k, (x0, x1) in enumerate(((X0 + 30, 1300), (1500, X1 - 30))):
        mat = ("Brick", "WallInterior")[k]
        b.box("Neighbour House", x0, x1, YB + 5, YB + 25, 0, 1000, mat, "Neighbours", collide=False)
        for x in range(int(x0) + 250, int(x1) - 150, 450):
            for z in (450, 750): b.box("Neighbour Window", x - 90, x + 90, YB - 2, YB + 5, z, z + 150, "Glass", "Neighbours", collide=False)
        b.box("Neighbour Roof", x0 - 40, x1 + 40, YB - 120, YB + 25, 1000, 1060, "Chalkboard", "Neighbours", collide=False)
        b.box("Neighbour Roof Slope", x0 - 40, x1 + 40, YB - 300, YB + 300, 1000, 1080, "Chalkboard", "Neighbours", collide=False, roll=-25.0)
    for k, (y0, y1) in enumerate(((Y1 + 400, 4200), (4400, YB))):
        for x, mat in ((X0 + 40, ("WallInterior", "Brick")[k]), (X1 - 10, ("Brick", "WallInterior")[k])):
            b.box("Neighbour House", x - 10, x + 10, y0, y1, 0, 1000, mat, "Neighbours", collide=False)
            for y in range(int(y0) + 250, int(y1) - 150, 450):
                for z in (450, 750): b.box("Neighbour Window", x - 14 if x > 0 else x + 7, x - 7 if x > 0 else x + 14, y - 90, y + 90, z, z + 150, "Glass", "Neighbours", collide=False)
            b.box("Neighbour Roof", x - 80, x + 80, y0 - 40, y1 + 40, 1000, 1060, "Chalkboard", "Neighbours", collide=False)
    for x in (2100, 3500): b.cyl("Garden Lamp", x, Y1 + 700, 0, 160, 14, "Metal", R); b.ball("Garden Lamp Globe", x, Y1 + 700, 175, 34, "Yellow", R, collide=False)
    for x in (0, 1000): b.at("Flower Bed", x, Y1 + 200, 0, 700, 120, 30, "Bark", R); [b.ball("Flowers", x + d, Y1 + 200, 45, 60, (main, "Yellow", "Leaves")[k % 3], R, collide=False) for k, d in enumerate((-250, -80, 90, 260))]

def extras(b, owner, main, light, accent):
    """The owner's own rooms in the east half: ground floor south (SS: y -2600..-1500, SN: -1500..-700) and north
    (NS: 700..1500, NN: 1500..2600, with the back door), upstairs south (US, UN) and north (UNS; the parents' room is UNN)."""
    if owner == "Paulina":
        R = "Dance Studio"                                                         # SS
        b.box("Studio Floor", XE + 15, X1 - 15, Y0 + 15, -1515, 0, 2, "GymWood", R, collide=False)
        b.box("Mirror Wall", 1950, 3650, Y0 + 16, Y0 + 22, 30, 330, "Glass", R, collide=False); b.box("Barre", 1950, 3650, Y0 + 66, Y0 + 74, 100, 106, "Metal", R, collide=False)
        for x in (2000, 3650): b.at("Speaker", x, -1650, 0, 60, 60, 120, "Chalkboard", R)
        b.at("Yoga Mats", 2800, -2000, 0, 400, 150, 4, main, R, collide=False); b.at("Stereo", 3500, -1600, 0, 120, 50, 80, "Chalkboard", R)
        R = "Changing Room"                                                        # SN
        for x in range(1950, 3700, 110): b.at("Locker", x, -760, 0, 100, 60, 200, "Locker", R)
        b.at("Bench", 2800, -1150, 0, 900, 50, 45, "Desk", R); b.box("Towel Rail", 3700, 3720, -1400, -900, 120, 126, "Metal", R, collide=False)
        R = "Sunroom"                                                              # NS
        b.prop("Sunroom Sofa", "Sofa", 3100, 950, 0, 90, R); b.table("Sunroom Table", 3100, 1250, 160, 80, h=45, folder=R)
        for x, y in ((2000, 900), (3650, 900), (2000, 1350)): b.plant("Sunroom Plant", x, y, s=1.4)
        R = "Pool House"                                                           # NN (back door)
        for x in (2200, 3400): b.box("Glass Wall", x - 300, x + 300, Y1 - 22, Y1 - 16, 60, 380, "Glass", R, collide=False)
        b.at("Towel Shelf", 3650, 2000, 0, 80, 400, 160, "White", R); b.at("Pool Toys", 2000, 2300, 0, 120, 120, 60, "Yellow", R)
        b.at("Cooler", 2100, 1700, 0, 80, 50, 50, "White", R); b.sofa("Wicker Chair", 3300, 1750, 100, 100, "+x", "Desk", R)
        R = "Walk-in Closet"                                                       # US, next to her room
        b.box("Clothes Rail", 1950, 3600, Y0 + 56, Y0 + 64, U + 180, U + 186, "Metal", R, collide=False)
        for k, x in enumerate(range(2000, 3560, 120)): b.at("Clothes", x, Y0 + 60, U + 70, 50, 40, 110, (main, accent, light, "Yellow")[k % 4], R, collide=False)
        b.shelf("Shoe Shelves", X1 - 60, X1 - 20, -2450, -1600, 200, z0=U, folder=R); b.at("Ottoman", 2800, -2000, U, 120, 120, 45, main, R)
        R = "Paulina's Vanity"                                                     # UN
        b.at("Vanity", 2200, -760, U, 260, 60, 80, light, R); b.box("Vanity Mirror", 2100, 2300, -734, -730, U + 90, U + 260, "Glass", R, collide=False)
        b.at("Vanity Stool", 2200, -880, U, 50, 50, 45, main, R); b.at("Hair Station", 3300, -760, U, 200, 60, 90, "White", R); b.plant("Vanity Plant", 3700, -1400, z0=U)
        R = "Trophy Room"                                                          # UNS
        for k, x in enumerate((2100, 2500, 2900, 3300)):
            b.at("Trophy Shelf", x, 1440, U, 300, 50, 200, "Desk", R)
            for d in (-80, 0, 80): b.cyl("Trophy", x + d, 1440, U + 200, U + 250, 22, "Yellow", R, collide=False)
        b.box("Pompoms Display", 1830, 1836, 900, 1300, U + 120, U + 260, main, R, collide=False); b.sofa("Trophy Room Couch", 2800, 850, 300, 80, "-y", main, R, z0=U)
        R = "Garden"                                                               # a pool
        b.box("Pool Edge", 0, 1800, 3700, 3760, 0, 90, "White", R); b.box("Pool Edge", 0, 1800, 4640, 4700, 0, 90, "White", R)
        b.box("Pool Edge", 0, 60, 3700, 4700, 0, 90, "White", R); b.box("Pool Edge", 1740, 1800, 3700, 4700, 0, 90, "White", R)
        b.box("Pool Water", 60, 1740, 3760, 4640, 0, 75, "Glass", R)
        for x in (300, 800, 1300): b.at("Sun Lounger", x, 5050, 0, 90, 200, 35, "White", R); b.at("Lounger Back", x, 5160, 35, 90, 20, 50, "White", R)
        b.cyl("Umbrella Pole", 1600, 5150, 0, 260, 8, "Metal", R); b.box("Umbrella", 1400, 1800, 4950, 5350, 255, 275, main, R, collide=False)
        return "dance studio, changing room, sunroom, pool house, walk-in closet, vanity room, trophy room, pool"
    if owner == "Tucker":
        R = "Garage"                                                               # SS
        b.box("Garage Floor", XE + 15, X1 - 15, Y0 + 15, -1515, 0, 2, "Concrete", R, collide=False)
        b.prop("Family Car", "Car", 2700, -1950, 0, 0, R); b.box("Garage Door", X1 - 20, X1 - 10, -2450, -1650, 0, 300, "Metal", R, collide=False)
        b.shelf("Garage Shelves", 1850, 1900, -2450, -1800, 240, folder=R); b.at("Bikes", 3500, Y0 + 80, 0, 300, 40, 100, "Green", R)
        R = "Workshop"                                                             # SN
        b.at("Workbench", 2400, -1440, 0, 900, 90, 90, "Desk", R); b.box("Tool Wall", 2000, 2800, -1484, -1478, 120, 260, "Chalkboard", R, collide=False)
        b.at("Tool Chest", 3500, -1400, 0, 150, 70, 110, "Yellow", R); b.at("Robot Parts", 2400, -1440, 90, 120, 60, 40, "Metal", R, collide=False); b.cyl("Drill Press", 3100, -800, 0, 150, 40, "Metal", R)
        R = "Game Room"                                                            # NS
        b.prop("Big TV", "TV", 3100, 1440, 60, -90, R); b.box("Console Shelf", 2700, 3500, 1400, 1480, 0, 60, "Chalkboard", R)
        for x in (2900, 3300): b.at("Game Console", x, 1440, 60, 60, 40, 15, "Green", R, collide=False)
        b.prop("Game Room Sofa", "Sofa", 3100, 900, 0, 90, R); b.ball("Beanbag", 2200, 1100, 35, 110, main, R); b.ball("Beanbag", 3650, 1100, 35, 110, accent, R)
        R = "Arcade"                                                               # NN (back door)
        for k, y in enumerate((1700, 2000, 2300)): b.at("Arcade Cabinet", 3650, y, 0, 90, 90, 190, "Chalkboard", R); b.box("Arcade Screen", 3600, 3604, y - 30, y + 30, 120, 170, ("Green", "Yellow", "Curtain")[k], R, collide=False)
        b.at("Pinball", 2000, 2000, 0, 80, 160, 110, main, R); b.at("Snack Fridge", 2100, Y1 - 60, 0, 70, 70, 110, "Metal", R)
        R = "Tech Room"                                                            # US
        for x in (2100, 2700, 3300):
            b.table("Tech Desk", x, Y0 + 70, 240, 90, folder=R, z0=U); b.prop("Tech Computer", "Computer", x, Y0 + 100, U + 74, 90, R); b.chair("Tech Chair", x, Y0 + 170, "+y", "Chalkboard", R, z0=U)
        b.prop("Wall TV", "TV", 1880, -2000, U + 90, 0, R)
        R = "Server Closet"                                                        # UN
        for x in (2100, 2500, 3300, 3700): b.at("Server Rack", x, -800, U, 160, 90, 220, "Chalkboard", R); b.box("Rack Lights", x - 60, x + 60, -848, -844, U + 40, U + 200, "Green", R, collide=False)
        b.box("Cable Tray", 1900, 3780, -800, -760, U + 300, U + 310, "Metal", R, collide=False)
        R = "Storage"                                                              # UNS
        for x in (2100, 2600, 3300): b.at("Boxes", x, 1300, U, 300, 250, 120, "Desk", R)
        b.shelf("Storage Shelf", 1850, 1890, 800, 1400, 240, z0=U, folder=R)
        R = "Garden"                                                               # a grill and picnic table, a shed with a dish on top
        b.at("Grill", 2300, Y1 + 400, 0, 120, 70, 90, "Chalkboard", R); b.at("Grill Lid", 2300, Y1 + 400, 90, 120, 70, 30, "Metal", R)
        b.table("Picnic Table", 3200, Y1 + 380, 300, 120, folder=R); b.at("Picnic Bench", 3200, Y1 + 260, 0, 300, 40, 45, "Desk", R); b.at("Picnic Bench", 3200, Y1 + 500, 0, 300, 40, 45, "Desk", R)
        b.at("Shed", 400, 4600, 0, 700, 600, 280, "Bark", R); b.at("Shed Roof", 400, 4600, 280, 760, 660, 20, "Chalkboard", R); b.box("Shed Door", 300, 500, 4296, 4300, 0, 220, "Door", R, collide=False)
        b.cyl("Dish Pole", 600, 4750, 300, 380, 10, "Metal", R, collide=False); b.ball("Satellite Dish", 600, 4750, 400, 90, "White", R, collide=False)
        return "garage with a car, workshop, game room, arcade, tech room, server closet, storage, grill and shed"
    # Star
    R = "Family Room"                                                              # SS
    b.prop("Family TV", "TV", 2800, Y0 + 70, 60, 90, R); b.box("TV Unit", 2400, 3200, Y0 + 20, Y0 + 100, 0, 60, "Desk", R)
    b.prop("Family Sofa", "Sofa", 2800, -1800, 0, -90, R); b.box("Family Rug", 2300, 3300, -2300, -1600, 0, 2, accent, R, collide=False); b.plant("Family Plant", 3650, -1650)
    R = "Home Office"                                                              # SN
    b.table("Office Desk", 3400, -1000, 240, 90, folder=R); b.prop("Office Computer", "Computer", 3400, -1030, 74, -90, R); b.chair("Office Chair", 3400, -1100, "-y", folder=R)
    b.shelf("Office Bookcase", 1850, 1890, -1400, -800, 260, folder=R); b.at("Filing Cabinet", 2200, -1440, 0, 60, 60, 130, "Metal", R)
    R = "Pantry"                                                                   # NS
    for x in (2100, 2700, 3300): b.shelf("Pantry Shelf", x - 250, x + 250, 1430, 1480, 240, folder=R)
    b.at("Freezer", 3650, 900, 0, 90, 150, 100, "White", R)
    R = "Laundry"                                                                  # NN (back door)
    for x, n in ((2100, "Washer"), (2300, "Dryer")): b.at(n, x, Y1 - 60, 0, 90, 80, 100, "White", R); b.box("Machine Door", x - 25, x + 25, Y1 - 101, Y1 - 99, 30, 80, "Glass", R, collide=False)
    b.box("Laundry Shelf", 3000, 3600, Y1 - 50, Y1 - 20, 150, 160, "Desk", R, collide=False); b.at("Laundry Basket", 2700, 2300, 0, 60, 45, 50, "Curtain", R)
    b.at("Boot Bench", 3500, 1700, 0, 200, 60, 45, "Desk", R)
    R = "Guest Room"                                                               # US
    b.prop("Guest Bed", "Bed", 2800, Y0 + 130, U, 90, R); b.at("Guest Dresser", 3600, -2000, U, 80, 200, 100, "Desk", R); b.plant("Guest Plant", 2000, -1650, z0=U)
    R = "Craft Room"                                                               # UN
    b.table("Craft Table", 2800, -1100, 400, 150, folder=R, z0=U); b.at("Sewing Machine", 2700, -1100, U + 74, 50, 30, 35, "White", R, collide=False)
    b.shelf("Fabric Shelf", 3720, 3760, -1450, -800, 220, z0=U, folder=R); b.at("Dress Form", 2100, -900, U, 50, 50, 170, main, R)
    R = "Playroom"                                                                 # UNS
    b.at("Toy Box", 2200, 1300, U, 150, 80, 70, "Yellow", R); b.ball("Ball", 2800, 1000, U + 30, 60, "Curtain", R); b.at("Dollhouse", 3400, 1350, U, 200, 100, 150, "White", R)
    b.box("Play Mat", 2300, 3300, 800, 1400, U, U + 2, "Green", R, collide=False)
    R = "Garden"                                                                   # trampoline, vegetable beds, swing
    b.cyl("Trampoline", 600, 4300, 70, 80, 500, "Chalkboard", R); b.cyl("Trampoline Frame", 600, 4300, 66, 70, 540, "Metal", R, collide=False)
    for dx, dy in ((-200, -200), (200, -200), (-200, 200), (200, 200)): b.cyl("Trampoline Leg", 600 + dx, 4300 + dy, 0, 66, 10, "Metal", R, collide=False)
    for y in (3600, 4100, 4600):
        b.at("Vegetable Bed", 2600, y, 0, 900, 220, 35, "Bark", R)
        for d in (-300, -100, 100, 300): b.ball("Vegetables", 2600 + d, y, 55, 70, "Leaves", R, collide=False)
    for x in (-300, 300): b.cyl("Swing Post", x, 5300, 0, 300, 12, "Metal", R)
    b.box("Swing Bar", -310, 310, 5294, 5306, 295, 305, "Metal", R); b.at("Swing Seat", 0, 5300, 60, 70, 30, 5, main, R)
    b.box("Swing Rope", -32, -28, 5298, 5302, 65, 295, "Metal", R, collide=False); b.box("Swing Rope", 28, 32, 5298, 5302, 65, 295, "Metal", R, collide=False)
    return "family room, home office, pantry, laundry, guest room, craft room, playroom, trampoline and vegetable beds"

THEMES = {"Paulina": ("Curtain", "White", "Yellow"), "Tucker": ("Green", "Chalkboard", "Yellow"), "Star": ("Yellow", "White", "Curtain")}

def build(owner):
    if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
    assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
    path = "/Game/ThirdPerson/Maps/Houses/%sHouse" % owner
    les.load_level(path); w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    assert w.get_path_name().startswith(path), "not in the map: " + w.get_path_name()
    for a in list(eas.get_all_level_actors()):
        if a.get_actor_label().startswith(("Exit Door", "Wardrobe (")): eas.destroy_actor(a)
    main, light, accent = THEMES[owner]
    b = B("Blockout", -174.0)
    structure(b, upstairs_doors_xe=(owner == "Paulina")); common_rooms(b, main, light, accent)
    ward_at = bedroom(b, owner, main, light, accent); garden(b, main); what = extras(b, owner, main, light, accent)
    door = eas.spawn_actor_from_class(unreal.DPLevelDoor, unreal.Vector(X0 + 90, 0, -174 + 100), unreal.Rotator(0, 0, 0))
    door.set_actor_label("Exit Door (to the street)"); door.set_folder_path("Doors")
    door.set_editor_property("level_name", "OpenWorldMap"); door.set_editor_property("arrival_location", "Spawn_%sHouse" % owner)
    door.get_editor_property("interactable").set_editor_property("prompt_text", unreal.Text("Go outside"))
    ward = eas.spawn_actor_from_class(unreal.DPHostWardrobe, ward_at, unreal.Rotator(0, 0, 0))
    ward.set_actor_label("Wardrobe (%s's clothes)" % owner); ward.set_folder_path("Doors")
    ward.set_editor_property("owner_name", owner)
    ward.set_editor_property("outfits", [eal.load_asset(p) for p in OUTFITS.get(owner, []) if eal.does_asset_exist(p)])
    for a in eas.get_all_level_actors():
        if a.get_class().get_name() == "PlayerStart":
            a.set_actor_location(unreal.Vector(X0 + 300, 0, -174 + 100), False, False); a.set_actor_rotation(unreal.Rotator(0, 0, 0), False)
    ok = unreal.EditorLoadingAndSavingUtils.save_map(w, path)
    return "%s: %d pieces; %s; wardrobe upstairs; saved %s" % (owner, b.n, what, ok)
