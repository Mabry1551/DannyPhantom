import unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert world.get_name() == "Casper_High", world.get_name()
FZ = -174.45
CUBE = eal.load_asset("/Engine/BasicShapes/Cube")
CYL = eal.load_asset("/Engine/BasicShapes/Cylinder")
SPHERE = eal.load_asset("/Engine/BasicShapes/Sphere")
M = {n: eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + n) for n in
     ["Brick", "Trim", "Locker", "FloorTile", "WallInterior", "GymWood", "Grass", "Asphalt", "Concrete", "Curtain", "Metal",
      "White", "Leaves", "Bark", "Chalkboard", "Desk", "Glass", "Door", "Yellow"]}

# remove the old blockout and any earlier school build
removed = 0
for a in eas.get_all_level_actors():
    lab = a.get_actor_label(); f = str(a.get_folder_path())
    if f.startswith("School") or lab.startswith("Box Brush") or (a.get_class().get_name() == "StaticMeshActor" and lab == "Cube"):
        eas.destroy_actor(a); removed += 1
print("removed old pieces:", removed)

count = [0]
def box(folder, x0, x1, y0, y1, z0, z1, mat, label="Box", mesh=None):
    """Axis-aligned box from min/max corners (cm, z relative to the floor)."""
    mesh = mesh or CUBE
    cx, cy, cz = (x0 + x1) / 2.0, (y0 + y1) / 2.0, FZ + (z0 + z1) / 2.0
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(cx, cy, cz), unreal.Rotator(0, 0, 0))
    c = a.static_mesh_component
    c.set_static_mesh(mesh)
    c.set_material(0, M[mat])
    a.set_actor_scale3d(unreal.Vector(max(abs(x1 - x0), 1) / 100.0, max(abs(y1 - y0), 1) / 100.0, max(abs(z1 - z0), 1) / 100.0))
    a.set_actor_label(label); a.set_folder_path("School/" + folder)
    count[0] += 1
    return a

def cyl(folder, x, y, z0, z1, dia, mat, label="Column", mesh=None):
    return box(folder, x - dia / 2, x + dia / 2, y - dia / 2, y + dia / 2, z0, z1, mat, label, mesh or CYL)

def wall_y(folder, x, y0, y1, h, mat, gaps=(), t=30, label="Wall"):
    """Wall along Y at X=x from y0 to y1, with door gaps (center, width)."""
    cuts = sorted(gaps)
    start = y0
    for c, w in cuts:
        if c - w / 2 > start:
            box(folder, x - t / 2, x + t / 2, start, c - w / 2, 0, h, mat, label)
        box(folder, x - t / 2, x + t / 2, c - w / 2, c + w / 2, 260, h, mat, label + " (over door)")
        start = c + w / 2
    if y1 > start:
        box(folder, x - t / 2, x + t / 2, start, y1, 0, h, mat, label)

def wall_x(folder, y, x0, x1, h, mat, gaps=(), t=30, label="Wall"):
    cuts = sorted(gaps)
    start = x0
    for c, w in cuts:
        if c - w / 2 > start:
            box(folder, start, c - w / 2, y - t / 2, y + t / 2, 0, h, mat, label)
        box(folder, c - w / 2, c + w / 2, y - t / 2, y + t / 2, 260, h, mat, label + " (over door)")
        start = c + w / 2
    if x1 > start:
        box(folder, start, x1, y - t / 2, y + t / 2, 0, h, mat, label)

X0, X1, Y0, Y1 = -1000, 4000, -4000, 4000
HALL_W, HALL_E = 500, 1500
H_EXT, H_INT = 900, 420

# ---- ground and floors ----
box("Exterior", -18500, 21500, -22000, 18000, -40, -2, "Grass", "Ground (grass)")
box("Interior", X0, X1, Y0, Y1, -20, 0, "FloorTile", "School Floor")
box("Interior/Gym", HALL_E + 15, X1 - 15, -3000 + 15, 1800 - 15, 0, 2, "GymWood", "Gym Floor")

# ---- exterior shell ----
wall_x("Exterior", Y0, X0, X1, H_EXT, "Brick", gaps=[(1000, 600)], label="Front Wall")
wall_x("Exterior", Y1, X0, X1, H_EXT, "Brick", label="Back Wall")
wall_y("Exterior", X0, Y0, Y1, H_EXT, "Brick", label="West Wall")
wall_y("Exterior", X1, Y0, Y1, H_EXT, "Brick", label="East Wall")
box("Exterior", X0 - 20, X1 + 20, Y0 - 25, Y0 - 15, 420, 450, "Trim", "Front Trim Band")
box("Exterior", X0 - 20, X1 + 20, Y0 - 25, Y0 - 15, 880, 920, "Trim", "Front Cornice")
for row_z in (120, 560):
    for wx in (-700, -300, 2000, 2400, 2800, 3200, 3600):
        box("Exterior/Windows", wx - 130, wx + 130, Y0 - 22, Y0 - 16, row_z, row_z + 200, "Glass", "Front Window")
box("Exterior", 700, 1300, Y0 - 5, Y0 + 5, 0, 250, "Door", "Front Doors")
box("Exterior", 700, 1300, Y0 - 5, Y0 + 5, 0, 250, "Door", "Front Doors").set_actor_hidden_in_game(True)

# ---- entrance portico, sign, flag ----
box("Exterior/Entrance", 200, 1800, -5000, Y0, -8, 0, "Concrete", "Entrance Plaza")
box("Exterior/Entrance", 300, 1700, -4800, Y0, 700, 740, "Trim", "Portico Roof")
for cx in (400, 800, 1200, 1600):
    cyl("Exterior/Entrance", cx, -4700, 0, 700, 70, "Trim", "Portico Column")
sign = eas.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(1000, Y0 - 40, FZ + 800), unreal.Rotator(0, 0, -90))
sign.set_actor_label("CASPER HIGH sign"); sign.set_folder_path("School/Exterior/Entrance")
t = sign.text_render
t.set_text(unreal.Text("CASPER HIGH")); t.set_editor_property("world_size", 110)
t.set_editor_property("horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER)
t.set_editor_property("text_render_color", unreal.Color(30, 230, 80, 255))
cyl("Exterior/Entrance", -400, -5300, 0, 1200, 14, "Metal", "Flagpole")
box("Exterior/Entrance", -393, -393 + 4, -5300, -5300 + 220, 1000, 1140, "Curtain", "Flag")

# ---- paths, road, parking ----
box("Exterior/Paths", 700, 1300, -7000, -5000, -6, 0, "Concrete", "Front Walk")
box("Exterior/Paths", -8000, 11000, -7300, -7000, -6, 0, "Concrete", "Sidewalk")
box("Exterior/Paths", -8000, 11000, -8400, -7300, -10, -2, "Asphalt", "Road")
for x in range(-7800, 11000, 600):
    box("Exterior/Paths", x, x + 300, -7860, -7840, -2, -1, "Yellow", "Road Line")
box("Exterior/Parking", 4400, 8400, -6800, -800, -8, -1, "Asphalt", "Parking Lot")
box("Exterior/Paths", 4000, 4400, -5200, -4800, -6, 0, "Concrete", "Path to Parking")
for y in range(-6600, -1000, 300):
    box("Exterior/Parking", 4400, 5400, y, y + 10, -1, 0, "White", "Parking Line")
    box("Exterior/Parking", 7400, 8400, y, y + 10, -1, 0, "White", "Parking Line")

# ---- trees ----
for tx, ty in [(-800, -5600), (-1600, -4800), (2300, -5600), (3000, -5700), (3700, -5600), (-1700, -2000), (-1700, 1000),
               (-1700, 3500), (4300, 2000), (4300, 3600), (9000, -5000), (9000, -2500)]:
    cyl("Exterior/Trees", tx, ty, 0, 450, 50, "Bark", "Tree Trunk")
    box("Exterior/Trees", tx - 260, tx + 260, ty - 260, ty + 260, 350, 870, "Leaves", "Tree Canopy", SPHERE)

# ---- interior walls ----
wall_y("Interior/Walls", HALL_W, -3000, Y1, H_INT, "WallInterior", gaps=[(-2000, 240), (100, 240), (2500, 240)], label="Hall West Wall")
wall_y("Interior/Walls", HALL_E, -3000, Y1, H_INT, "WallInterior", gaps=[(-500, 400), (2900, 300)], label="Hall East Wall")
wall_x("Interior/Walls", -3000, X0, HALL_W, H_INT, "WallInterior", label="Lobby Wall West")
wall_x("Interior/Walls", -3000, HALL_E, X1, H_INT, "WallInterior", label="Lobby Wall East")
wall_x("Interior/Walls", -1000, X0, HALL_W, H_INT, "WallInterior", label="Classroom Divider")
wall_x("Interior/Walls", 1200, X0, HALL_W, H_INT, "WallInterior", label="Classroom Divider")
wall_x("Interior/Walls", 1800, HALL_E, X1, H_INT, "WallInterior", label="Gym / Cafeteria Wall")

# ---- lockers along the hallway ----
door_spans_w = [(-2000, 240), (100, 240), (2500, 240)]
door_spans_e = [(-500, 400), (2900, 300)]
def free(y, spans):
    return all(abs(y - c) > w / 2 + 40 for c, w in spans)
y = -2950
while y < Y1 - 60:
    if free(y, door_spans_w):
        box("Interior/Lockers", HALL_W + 15, HALL_W + 65, y, y + 56, 0, 190, "Locker", "Locker")
    if free(y, door_spans_e):
        box("Interior/Lockers", HALL_E - 65, HALL_E - 15, y, y + 56, 0, 190, "Locker", "Locker")
    y += 60
box("Interior/Lockers", HALL_W + 15, HALL_W + 25, -2000 + 140, -2000 + 400, 200, 260, "Yellow", "Trophy Case Sign")

# ---- classrooms ----
for name, cy0, cy1 in [("Classroom A", -3000, -1000), ("Classroom B", -1000, 1200), ("Lancer's Classroom", 1200, 4000)]:
    folder = "Interior/" + name
    mid = (cy0 + cy1) / 2
    box(folder, X0 + 15, X0 + 25, mid - 350, mid + 350, 90, 230, "Chalkboard", "Chalkboard")
    box(folder, X0 + 150, X0 + 290, mid - 100, mid + 100, 0, 80, "Desk", "Teacher Desk")
    for r in range(3):
        for c in range(4):
            dx = -550 + r * 280 + 200
            dy = mid - 600 + c * 400 + 100 if (cy1 - cy0) > 2000 else mid - 450 + c * 300
            box(folder, dx, dx + 70, dy, dy + 90, 0, 75, "Desk", "Student Desk")

# ---- gym ----
box("Interior/Gym", 3300, X1 - 15, -1700, 700, 0, 100, "GymWood", "Stage")
box("Interior/Gym", X1 - 40, X1 - 15, -1900, 900, 100, 600, "Curtain", "Stage Curtain")
for side, ys in (("North", 1800 - 15), ("South", -3000 + 15)):
    for row in range(4):
        d = 120 * (row + 1)
        y0b, y1b = (ys - d, ys - d + 120) if side == "North" else (ys + d - 120, ys + d)
        box("Interior/Gym", 1900, 3100, y0b, y1b, 0, 45 * (4 - row), "GymWood", "Bleachers " + side)
for hy in (-2700, 1500):
    cyl("Interior/Gym", 2500, hy, 0, 300, 12, "Metal", "Hoop Pole")

# ---- cafeteria ----
for tx in (1900, 2500, 3100):
    for ty in (2300, 3200):
        box("Interior/Cafeteria", tx, tx + 450, ty, ty + 120, 0, 75, "White", "Lunch Table")
        box("Interior/Cafeteria", tx, tx + 450, ty - 60, ty - 20, 0, 45, "Metal", "Bench")
        box("Interior/Cafeteria", tx, tx + 450, ty + 140, ty + 180, 0, 45, "Metal", "Bench")
box("Interior/Cafeteria", X1 - 200, X1 - 15, 2000, 3800, 0, 100, "Metal", "Serving Counter")

# ---- navigation for AI ----
nav = eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(1500, -1500, FZ + 200), unreal.Rotator(0, 0, 0))
nav.set_actor_scale3d(unreal.Vector(60, 70, 4)); nav.set_actor_label("School NavMesh Bounds"); nav.set_folder_path("School")

# ---- player start ----
for a in eas.get_all_level_actors():
    if a.get_class().get_name() == "PlayerStart":
        a.set_actor_location(unreal.Vector(1000, -6500, FZ + 100), False, False)
        a.set_actor_rotation(unreal.Rotator(0, 0, 90), False)
print("school pieces placed:", count[0])
