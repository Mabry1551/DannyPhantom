"""Makes the park look like a park: a playground (swings, slide, seesaw, sandbox, monkey bars, roundabout) on the west
side, picnic tables and a fountain on the east side, paths, bins and a low fence. All stand-in shapes.
Open world. Safe to run again (it replaces its own pieces; the stage and concert pieces are not touched)."""
import math, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(); assert w.get_name() == "OpenWorldMap", w.get_name()
F = "ParkExtras"
for a in list(eas.get_all_level_actors()):
    if str(a.get_folder_path()).startswith(F): eas.destroy_actor(a)
PX, G = -39500.0, 0.0
count = [0]
def piece(label, centre, size, mat, shape="Cube", roll=0.0, pitch=0.0, yaw=0.0, folder=""):
    """centre (x, y, z above ground), size (x, y, z) in cm before turning."""
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(centre[0], centre[1], G + centre[2]), unreal.Rotator(roll, pitch, yaw))
    c = a.static_mesh_component; c.set_static_mesh(eal.load_asset("/Engine/BasicShapes/" + shape)); c.set_material(0, eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + mat))
    a.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0)); a.set_actor_label(label); a.set_folder_path(F + ("/" + folder if folder else ""))
    count[0] += 1; return a
def post(label, x, y, h, mat="Metal", d=10.0, folder=""): return piece(label, (x, y, h / 2.0), (d, d, h), mat, "Cylinder", folder=folder)

# ---------------- playground (west side) ----------------
PGX, PGY = PX - 2350.0, -42500.0
P = "Playground"
piece("Playground Mat", (PGX, PGY, 1.5), (1500, 2100, 3), "Brick", folder=P)
# swings: a top bar on two A-frames, three seats
sx, sy = PGX - 350.0, PGY - 650.0
piece("Swing Top Bar", (sx, sy, 270), (12, 12, 640), "Metal", "Cylinder", roll=90.0, folder=P)
for ey in (-320.0, 320.0):
    for lean in (-16.0, 16.0):
        piece("Swing Leg", (sx + math.sin(math.radians(lean)) * 135.0, sy + ey, 135), (10, 10, 285), "Metal", "Cylinder", pitch=lean, folder=P)
for k in (-200.0, 0.0, 200.0):
    piece("Swing Seat", (sx, sy + k, 55), (22, 50, 5), "Curtain", folder=P)
    for c in (-22.0, 22.0): piece("Swing Chain", (sx, sy + k + c, 162), (3, 3, 215), "Metal", "Cylinder", folder=P)
# slide: a tower, a ladder and a chute
tx, ty = PGX + 350.0, PGY - 650.0
piece("Slide Deck", (tx, ty, 180), (130, 130, 8), "GymWood", folder=P)
for dx in (-58.0, 58.0):
    for dy in (-58.0, 58.0): post("Slide Tower Post", tx + dx, ty + dy, 270, folder=P)
piece("Slide Roof", (tx, ty, 275), (150, 150, 8), "Curtain", folder=P)
piece("Slide Ladder", (tx - 105.0, ty, 92), (190, 60, 6), "Metal", pitch=62.0, folder=P)
run = 330.0; ang = 31.0
piece("Slide Chute", (tx + 65.0 + math.cos(math.radians(ang)) * run / 2.0, ty, 180 - math.sin(math.radians(ang)) * run / 2.0), (run, 70, 6), "Yellow", pitch=-ang, folder=P)
for side in (-38.0, 38.0):
    piece("Slide Rail", (tx + 65.0 + math.cos(math.radians(ang)) * run / 2.0, ty + side, 192 - math.sin(math.radians(ang)) * run / 2.0), (run, 5, 26), "Yellow", pitch=-ang, folder=P)
# seesaw
ex, ey = PGX - 380.0, PGY + 100.0
piece("Seesaw Pivot", (ex, ey, 30), (40, 50, 60), "Metal", folder=P)
piece("Seesaw Plank", (ex, ey, 66), (340, 28, 7), "Green", pitch=11.0, folder=P)
for d in (-150.0, 150.0): piece("Seesaw Handle", (ex + d * 0.9, ey, 66 + math.sin(math.radians(11.0)) * d * 0.9 + 18), (5, 30, 22), "Metal", folder=P)
# sandbox
bx, by = PGX + 350.0, PGY + 150.0
piece("Sandbox Sand", (bx, by, 8), (320, 320, 12), "Yellow", folder=P)
for dx, dy, sz in ((0, -165, (350, 20, 28)), (0, 165, (350, 20, 28)), (-165, 0, (20, 350, 28)), (165, 0, (20, 350, 28))): piece("Sandbox Edge", (bx + dx, by + dy, 14), sz, "Bark", folder=P)
# monkey bars
mx, my = PGX - 300.0, PGY + 750.0
for dy in (-45.0, 45.0):
    piece("Monkey Bar Rail", (mx, my + dy, 215), (360, 8, 8), "Metal", folder=P)
    for dx in (-180.0, 180.0): post("Monkey Bar Post", mx + dx, my + dy, 215, folder=P)
for i in range(7): piece("Monkey Bar Rung", (mx - 150.0 + i * 50.0, my, 215), (5, 90, 5), "Metal", folder=P)
# roundabout
rx, ry = PGX + 380.0, PGY + 760.0
piece("Roundabout Deck", (rx, ry, 24), (260, 260, 10), "Curtain", "Cylinder", folder=P)
post("Roundabout Hub", rx, ry, 110, d=14.0, folder=P)
for i in range(6):
    a = i / 6.0 * 2 * math.pi; post("Roundabout Handle", rx + math.cos(a) * 110.0, ry + math.sin(a) * 110.0, 95, d=5.0, folder=P)
# low fence round the playground, with a gap on the side facing the plaza
x0, x1, y0, y1 = PGX - 790.0, PGX + 790.0, PGY - 1090.0, PGY + 1090.0
def fence(ax, ay, bx_, by_):
    n = max(1, int(math.hypot(bx_ - ax, by_ - ay) / 200.0))
    for i in range(n + 1): post("Playground Fence Post", ax + (bx_ - ax) * i / n, ay + (by_ - ay) * i / n, 95, "Trim", 12.0, P + "/Fence")
    L = math.hypot(bx_ - ax, by_ - ay); yaw = math.degrees(math.atan2(by_ - ay, bx_ - ax))
    for h in (40.0, 80.0): piece("Playground Fence Rail", ((ax + bx_) / 2, (ay + by_) / 2, h), (L, 6, 8), "Trim", yaw=yaw, folder=P + "/Fence")
fence(x0, y0, x1, y0); fence(x0, y1, x1, y1); fence(x0, y0, x0, y1); fence(x1, y0, x1, PGY - 180.0); fence(x1, PGY + 180.0, x1, y1)

# ---------------- picnic area and fountain (east side) ----------------
E = "Picnic"
QX = PX + 2350.0
for i, (dx, dy, yaw) in enumerate(((-250, -43650, 0), (250, -43300, 25), (-200, -42850, -15), (300, -42500, 10))):
    cx, cy = QX + dx, float(dy)
    piece("Picnic Table Top", (cx, cy, 76), (190, 80, 6), "Desk", yaw=yaw, folder=E)
    r = math.radians(yaw)
    for s in (-1.0, 1.0):
        piece("Picnic Bench", (cx - math.sin(r) * 70.0 * s, cy + math.cos(r) * 70.0 * s, 44), (190, 28, 5), "Desk", yaw=yaw, folder=E)
        piece("Picnic Table Leg", (cx + math.cos(r) * 70.0 * s, cy + math.sin(r) * 70.0 * s, 38), (8, 150, 76), "Metal", yaw=yaw, folder=E)
fx, fy = QX, -42200.0   # clear of the older park tree
piece("Fountain Basin", (fx, fy, 25), (560, 560, 50), "Concrete", "Cylinder", folder=E)
piece("Fountain Water", (fx, fy, 44), (500, 500, 14), "Glass", "Cylinder", folder=E)
piece("Fountain Column", (fx, fy, 110), (60, 60, 220), "Concrete", "Cylinder", folder=E)
piece("Fountain Bowl", (fx, fy, 215), (190, 190, 22), "Concrete", "Cylinder", folder=E)
piece("Fountain Top", (fx, fy, 250), (60, 60, 60), "Glass", "Sphere", folder=E)

# ---------------- paths, bins, more trees ----------------
W = "Paths"
piece("Park Path West", ((PX - 1500.0 + x1) / 2.0, PGY, 1.0), (abs(x1 - (PX - 1500.0)), 220, 3), "Concrete", folder=W)
piece("Park Path East", ((PX + 1500.0 + QX - 300.0) / 2.0, -43100.0, 1.0), (abs(QX - 300.0 - (PX + 1500.0)), 220, 3), "Concrete", folder=W)
piece("Park Path To Fountain", (QX - 300.0, (-43100.0 + fy) / 2.0, 1.0), (220, abs(fy + 43100.0), 3), "Concrete", folder=W)
piece("Park Entrance Path", (PX, -41300.0, 1.0), (300, 2800, 3), "Concrete", folder=W)
for bx_, by_ in ((PX - 1650.0, -42300.0), (PX + 1650.0, -43000.0), (QX + 420.0, -41250.0), (PGX + 900.0, PGY + 300.0), (PX + 200.0, -40300.0)):
    piece("Park Bin", (bx_, by_, 45), (50, 50, 90), "Green", "Cylinder", folder=W)
import random; rnd = random.Random(21)
for i in range(14):
    tx_, ty_ = rnd.uniform(PX - 3300.0, PX + 3300.0), rnd.uniform(-41000.0, -40100.0) if i % 2 else rnd.uniform(-46300.0, -45800.0)
    if abs(tx_ - PX) < 400 and ty_ > -42000: continue
    h = rnd.uniform(360, 520)
    post("Park Tree Trunk", tx_, ty_, h, "Bark", 60.0, "Trees"); piece("Park Tree Top", (tx_, ty_, h + 140), (460, 460, 440), "Leaves", "Sphere", folder="Trees")
print("park extras placed:", count[0], "pieces (playground west, picnic and fountain east)")
print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
