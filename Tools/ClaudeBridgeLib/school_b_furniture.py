import sys, importlib, unreal
sys.path.insert(0, unreal.Paths.project_saved_dir() + "ClaudeBridge/lib")
import school_common as S; importlib.reload(S)
from school_common import box, cyl, text, UX, UY
S.world()

# ---- lockers ----
LK = "Interior/Lockers"
def clear(v, spans):
    return all(abs(v - c) > w / 2.0 + 0.4 for c, w in spans)
west_doors = [(28, 1.2), (40, 1.2), (46, 1.5), (64, 1.2), (76, 1.2), (15, 1.2), (69, 1.2)]
east_doors = [(26, 3), (50, 1.2), (66, 1.2), (76, 1.2), (43, 7)]   # (43,7) = cross hall opening
danny = None
y = 12.3
while y < 79.4:
    m = y + 0.28
    if clear(m, west_doors):
        box(LK, 12.15, 12.65, y, y + 0.56, 0, 190, "Locker", "Locker")
    if clear(m, east_doors):
        a = box(LK, 19.35, 19.85, y, y + 0.56, 0, 190, "Locker", "Locker")
        if danny is None and y <= 30 < y + 0.6:
            danny = a; a.set_actor_label("Danny's Locker")
            box(LK, 19.31, 19.35, y + 0.13, y + 0.43, 150, 168, "Yellow", "Danny's Locker Nameplate")
    y += 0.6
x = 20.4
while x < 55.5:
    m = x + 0.28
    if clear(m, [(31, 3)]):
        box(LK, x, x + 0.56, 40.15, 40.65, 0, 190, "Locker", "Locker")
    if clear(m, [(42, 3)]):
        box(LK, x, x + 0.56, 45.35, 45.85, 0, 190, "Locker", "Locker")
    x += 0.6
print("danny's locker:", danny is not None)

# ---- lobby ----
F = "Interior/Lobby"
box(F, 8.15, 8.75, 4.2, 7.8, 0, 200, "Glass", "Trophy Case")
for ty in (4.8, 6.0, 7.2):
    box(F, 8.3, 8.6, ty - 0.15, ty + 0.15, 100, 140, "Yellow", "Trophy")
box(F, 23.79, 23.85, 6.5, 11.0, 190, 390, "Curtain", "Ravens Banner (red)")
box(F, 23.77, 23.79, 6.5, 11.0, 170, 190, "Asphalt", "Ravens Banner Trim (black)")
text(F, "GO RAVENS sign", UX(8.9), UY(6.0), 240, 0, "GO RAVENS!", 45, unreal.Color(200, 20, 30, 255))

# ---- office suite ----
O = "Interior/Office"
box(O, 29, 34, 1.0, 1.7, 0, 110, "Desk", "Reception Counter")
box(O, 26, 28.5, 10.0, 10.8, 0, 78, "Desk", "Principal Ishiyama's Desk")
box(O, 32, 34.5, 10.0, 10.8, 0, 78, "Desk", "Mr. Lancer's Desk")
box(O, 30.2, 30.6, 7, 11.5, 0, 200, "Desk", "Mr. Lancer's Bookshelf")
box(O, 37, 41, 9.0, 10.2, 0, 60, "White", "Nurse's Cot")
box(O, 44, 46.5, 9.5, 10.3, 0, 78, "Desk", "Guidance Desk")
box(O, 43, 47, 1.0, 2.0, 0, 70, "Curtain", "Guidance Couch")
box(O, 50, 54, 4.0, 6.0, 0, 75, "Desk", "Lounge Table")
box(O, 49, 55, 10.5, 11.5, 0, 70, "Curtain", "Lounge Couch")
box(O, 0.2, 0.8, 1.0, 5.0, 0, 85, "White", "Sinks (boys)")
box(O, 0.2, 0.8, 7.0, 11.0, 0, 85, "White", "Sinks (girls)")

# ---- classrooms ----
C = "Interior/Classrooms"
for name, y0, y1 in (("101 Science Lab", 18, 30), ("102 Math", 30, 42), ("103 English", 42, 54), ("104 Social Studies", 54, 66)):
    mid = (y0 + y1) / 2.0
    box(C, 0.15, 0.25, mid - 3.5, mid + 3.5, 90, 230, "Chalkboard", name + " Chalkboard")
    box(C, 1.5, 2.9, mid - 1.0, mid + 1.0, 0, 80, "Desk", name + " Teacher Desk")
    for c in range(4):
        for r in range(4):
            dx, dy = 4.5 + 1.9 * c, y0 + 2.0 + 2.4 * r
            box(C, dx, dx + 0.7, dy, dy + 0.9, 0, 75, "Desk", name + " Student Desk")
    if name.startswith("101"):
        box(C, 3, 11, y1 - 0.9, y1 - 0.15, 0, 95, "Metal", "Lab Counter")
box(C, 4, 10, 74.0, 75.2, 0, 75, "White", "Art Table")
box(C, 4, 10, 76.8, 78.0, 0, 75, "White", "Art Table")
box(C, 0.2, 0.8, 66.5, 71.5, 0, 200, "Metal", "Janitor Shelves")
cyl(C, 6, 68.5, 0, 50, 0.5, "Yellow", "Mop Bucket")
# stairs A and B (lead up to the locked floor 2)
for i in range(8):
    box("Interior/Stairs", 1, 10 - i, 13, 17, 0, (i + 1) * 37.5, "Concrete", "Stairs A Step")
    box("Interior/Stairs", 52, 55.7, 88 + i, 95.85, 0, (i + 1) * 37.5, "Concrete", "Stairs B Step")
S.locked_door_y("Interior/Stairs", 0, 15, +1, "Floor 2 Door A (locked)", z0=300)
S.locked_door_x("Interior/Stairs", 96, 53.8, -1, "Floor 2 Door B (locked)", z0=300)

# ---- cafeteria, kitchen, pantry ----
K = "Interior/Cafeteria"
for tx in (23, 28, 33):
    for ty in (15, 19, 23, 27, 31, 35):
        box(K, tx, tx + 4.5, ty, ty + 1.2, 0, 75, "White", "Lunch Table")
        box(K, tx, tx + 4.5, ty - 0.6, ty - 0.2, 0, 45, "Metal", "Bench")
        box(K, tx, tx + 4.5, ty + 1.4, ty + 1.8, 0, 45, "Metal", "Bench")
box(K, 41.5, 42.5, 28, 36, 0, 100, "Metal", "Serving Counter")
box(K, 54.5, 55.7, 26, 38, 0, 90, "Metal", "Stoves")
box(K, 46, 50, 30, 32, 0, 90, "Metal", "Prep Table")
box(K, 43, 55, 12.3, 13.0, 0, 220, "Metal", "Pantry Shelves")
box(K, 50, 55.5, 18, 23.5, 0, 300, "White", "Walk-in Freezer")

# ---- locker rooms and coach's office ----
G = "Interior/Gym"
box(G, 21, 27.5, 57.35, 57.85, 0, 190, "Locker", "Boys' Locker Bank")
box(G, 22, 26, 55.0, 55.4, 0, 45, "Desk", "Boys' Bench")
box(G, 21, 27.5, 69.35, 69.85, 0, 190, "Locker", "Girls' Locker Bank")
box(G, 22, 26, 60.0, 60.4, 0, 45, "Desk", "Girls' Bench")
box(G, 22, 24.5, 77.0, 77.8, 0, 78, "Desk", "Mrs. Tetslaff's Desk")
box(G, 27.2, 27.7, 71, 79, 0, 200, "Metal", "Equipment Shelf")

# ---- gym: stage, curtain, bleachers, hoops ----
box(G, 34, 50, 74, 79.85, 0, 100, "GymWood", "Stage")
box(G, 40, 44, 73.2, 74, 0, 50, "GymWood", "Stage Step")
box(G, 33.5, 50.5, 79.6, 79.8, 100, 700, "Curtain", "Stage Curtain")
for i in range(4):
    box(G, 50 + 1.5 * i, 55.85, 50, 72, 0, 45 * (i + 1), "GymWood", "Bleachers")
for hx in (29.2, 48.8):
    cyl(G, hx, 60, 0, 300, 0.15, "Metal", "Hoop Pole")
    box(G, hx - 0.05, hx + 0.05, 59.1, 60.9, 280, 400, "White", "Backboard")
box(G, 28.17, 28.23, 54, 60, 450, 750, "Curtain", "Ravens Banner (gym)")

# ---- north rooms ----
Nn = "Interior/North"
for sy in (90, 92.5, 95):
    box(Nn, 1.5, 8.5, sy - 0.25, sy + 0.25, 0, 220, "Desk", "Bookshelf")
    box(Nn, 11.5, 18.5, sy - 0.25, sy + 0.25, 0, 220, "Desk", "Bookshelf")
box(Nn, 2, 5, 87, 87.8, 0, 100, "Desk", "Library Desk")
for ty in (88, 92):
    box(Nn, 21, 29, ty, ty + 0.8, 0, 75, "White", "Computer Table")
    for mx in (22, 24, 26, 28):
        box(Nn, mx - 0.25, mx + 0.25, ty + 0.3, ty + 0.4, 75, 115, "Asphalt", "Monitor")
box(Nn, 31, 37, 90, 91.5, 0, 75, "Desk", "Newspaper Table")
box(Nn, 31, 37, 95.79, 95.84, 120, 220, "Yellow", "Hi-Lites Corkboard")
for r, ry in enumerate((90, 91.5, 93)):
    for c in range(5):
        cx = 39.5 + 1.6 * c
        box(Nn, cx, cx + 0.5, ry, ry + 0.5, 0, 45, "Desk", "Band Chair")
box(Nn, 39, 40.5, 94.2, 95.7, 0, 100, "Asphalt", "Piano")
print("pieces placed:", S.count[0])
