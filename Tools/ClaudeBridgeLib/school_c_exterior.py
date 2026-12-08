import sys, importlib, unreal
sys.path.insert(0, unreal.Paths.project_saved_dir() + "ClaudeBridge/lib")
import school_common as S; importlib.reload(S)
from school_common import box, box_cm, cyl, text, UX, UY
S.world()
X = "Exterior"

# ground, street, sidewalk
box_cm(X, -20000, 22000, -24000, 20000, -40, -2, "Grass", "Ground (grass)")
box_cm(X + "/Street", -18000, 21000, -8000, -7000, -10, -1, "Asphalt", "Street")
for sx in range(-17800, 21000, 600):
    box_cm(X + "/Street", sx, sx + 300, -7510, -7490, -1, 0, "Yellow", "Road Line")
box_cm(X + "/Street", -18000, 21000, -7000, -6800, -6, 0, "Concrete", "Sidewalk")
for x0, x1, lab in ((2, 6, "Bus Loop Entry"), (50, 54, "Bus Loop Exit"), (-27, -21, "Parking Entry")):
    box(X + "/Street", x0, x1, -30, -24, -8, -1, "Asphalt", lab)

# bus loop, front walk, plaza, portico
box(X + "/Front", 0, 56, -24, -12, -8, -1, "Asphalt", "Bus Loop")
box(X + "/Front", 0, 56, -12.1, -11.9, -1, 10, "White", "Curb")
box(X + "/Front", 14, 18, -12, 0, -6, 0, "Concrete", "Front Walk")
box(X + "/Front", 10, 22, -4, 0, -6, 0, "Concrete", "Entrance Plaza")
box(X + "/Front", 11, 21, -3.8, 0, 600, 640, "Trim", "Portico Roof")
for cx in (11.5, 13.5, 18.5, 20.5):
    cyl(X + "/Front", cx, -3.4, 0, 600, 0.6, "Trim", "Portico Column")
box(X + "/Front", -8, 14, -8, -6, -6, 0, "Concrete", "Path to Parking")
text(X + "/Front", "CASPER HIGH sign", UX(16), UY(0) - 30, 700, -90, "CASPER HIGH", 110, unreal.Color(240, 240, 240, 255))
box(X + "/Front", 30, 38, -7.0, -6.6, 0, 180, "Trim", "Lawn Sign")
text(X + "/Front", "Lawn sign text", UX(34), UY(-7.0) - 5, 115, -90, "CASPER HIGH SCHOOL", 42, unreal.Color(200, 20, 30, 255))
text(X + "/Front", "Lawn sign text 2", UX(34), UY(-7.0) - 5, 55, -90, "HOME OF THE RAVENS", 30, unreal.Color(15, 15, 15, 255))
cyl(X + "/Front", 4, -6, 0, 1200, 0.14, "Metal", "Flagpole")
box(X + "/Front", 4.07, 4.11, -6, -3.8, 1000, 1140, "Curtain", "Flag")

# facade trim and windows
FW = X + "/Facade"
for z0, z1 in ((420, 450), (880, 920)):
    box(FW, -0.2, 56.2, -0.25, -0.15, z0, z1, "Trim", "Front Trim Band")
for wx in (3, 29, 33, 39, 45, 52):
    box(FW, wx - 1.2, wx + 1.2, -0.22, -0.16, 120, 320, "Glass", "Front Window")
for wx in (3, 7, 11, 21, 25, 29, 33, 39, 45, 52):
    box(FW, wx - 1.2, wx + 1.2, -0.22, -0.16, 560, 760, "Glass", "Front Window (upper)")
for wy in (24, 36, 48, 60, 76):
    box(FW, -0.22, -0.16, wy - 1.5, wy + 1.5, 120, 320, "Glass", "West Window")
    box(FW, -0.22, -0.16, wy - 1.5, wy + 1.5, 560, 760, "Glass", "West Window (upper)")
for wy in (55, 63, 71):
    box(FW, 56.16, 56.22, wy - 2, wy + 2, 600, 800, "Glass", "Gym Window")
for wx in (5, 15, 25, 35, 45):
    box(FW, wx - 1.2, wx + 1.2, 96.16, 96.22, 560, 760, "Glass", "Back Window (upper)")

# parking
P = X + "/Parking"
box(P, -40, -8, -24, 60, -8, -1, "Asphalt", "Student Parking")
for py in range(-22, 59, 3):
    box(P, -38, -33, py, py + 0.1, -1, 0, "White", "Parking Line")
    box(P, -15, -10, py, py + 0.1, -1, 0, "White", "Parking Line")

# loading dock
D = X + "/Dock"
box(D, 56, 66, 8, 24, 0, 100, "Concrete", "Loading Dock")
box(D, 62, 64, 2, 4, 0, 150, "Metal", "Dumpster")
box(D, 64.5, 66.5, 2, 4, 0, 150, "Metal", "Dumpster")

# football field and bleachers
FF = X + "/Field"
box(FF, 56, 68, 41, 45, -6, 0, "Concrete", "Path to Field")
for i in range(5):
    for y0, y1 in ((30, 40), (46, 80)):
        box(FF, 58, 66 - 1.6 * i, y0, y1, 0, (i + 1) * 60, "Metal", "Field Bleachers")
box(FF, 68, 116, 0, 100, -3, -0.5, "Green", "Football Field")
for ly in range(0, 101, 10):
    box(FF, 68, 116, ly - 0.1, ly + 0.1, -0.5, 0, "White", "Yard Line")
box(FF, 68, 68.2, 0, 100, -0.5, 0, "White", "Sideline")
box(FF, 115.8, 116, 0, 100, -0.5, 0, "White", "Sideline")
for gy in (1, 99):
    cyl(FF, 92, gy, 0, 300, 0.2, "Yellow", "Goal Post")
    box(FF, 89.2, 94.8, gy - 0.08, gy + 0.08, 300, 315, "Yellow", "Goal Crossbar")
    for ux in (89.2, 94.8):
        cyl(FF, ux, gy, 300, 900, 0.12, "Yellow", "Goal Upright")

# trees
for tx, ty in [(-14, -27), (10, -27), (25, -27), (40, -27), (62, -27), (-45, 10), (-45, 30), (-45, 50), (10, 104),
               (30, 104), (50, 104), (122, 20), (122, 60), (-5, 70), (-5, 90), (48, -8)]:
    cyl(X + "/Trees", tx, ty, 0, 450, 0.5, "Bark", "Tree Trunk")
    box(X + "/Trees", tx - 2.6, tx + 2.6, ty - 2.6, ty + 2.6, 350, 870, "Leaves", "Tree Canopy", "Sphere")

# navigation bounds and player start
nav = S.eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(2800, -1000, S.FZ + 200), unreal.Rotator(0, 0, 0))
nav.set_actor_scale3d(unreal.Vector(85, 80, 4)); nav.set_actor_label("School NavMesh Bounds"); nav.set_folder_path("School")
for a in S.eas.get_all_level_actors():
    if a.get_class().get_name() == "PlayerStart":
        a.set_actor_location(unreal.Vector(UX(16), UY(-16), S.FZ + 100), False, False)
        a.set_actor_rotation(unreal.Rotator(0, 0, 90), False)
print("pieces placed:", S.count[0])
