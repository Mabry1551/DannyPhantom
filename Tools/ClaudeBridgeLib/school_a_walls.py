import sys, importlib, unreal
sys.path.insert(0, unreal.Paths.project_saved_dir() + "ClaudeBridge/lib")
import school_common as S; importlib.reload(S)
from school_common import box, wall_x, wall_y, locked_door_x, locked_door_y, H_INT, H_GYM, H_EXT
S.world()
removed = 0
for a in S.eas.get_all_level_actors():
    if str(a.get_folder_path()).startswith("School") or a.get_actor_label() == "School NavMesh Bounds":
        S.eas.destroy_actor(a); removed += 1
print("removed old school pieces:", removed)
WI, BR = "WallInterior", "Brick"

# floors
box("Interior", 0, 56, 0, 96, -20, 0, "FloorTile", "School Floor")
box("Interior/Gym", 28.15, 55.85, 46.15, 79.85, 0, 2, "GymWood", "Gym Floor")

# outer shell
wall_x("Exterior/Shell", 0, 0, 56, H_EXT, BR, gaps=[(16, 3)], label="Front Wall")
wall_x("Exterior/Shell", 96, 0, 56, H_EXT, BR, label="Back Wall")
wall_y("Exterior/Shell", 0, 0, 96, H_EXT, BR, gaps=[(83, 3)], label="West Wall")
wall_y("Exterior/Shell", 56, 0, 96, H_EXT, BR, gaps=[(43, 3), (83, 3)], label="East Wall")
locked_door_y("Exterior/Shell", 56, 18, +1, "Loading Dock Door (locked)", w=3)

# south band: restrooms, lobby, office suite
F = "Interior/Front"
wall_x(F, 12, 0, 12, H_INT, WI, label="Restrooms / Stairs A Wall")
wall_x(F, 12, 20, 56, H_INT, WI, label="Front Band / Cafeteria Wall")
wall_y(F, 8, 0, 12, H_INT, WI, gaps=[(3, 1.2), (9, 1.2)], label="Restrooms / Lobby Wall")
wall_x(F, 6, 0, 8, H_INT, WI, label="Restroom Divider")
wall_y(F, 24, 0, 12, H_INT, WI, gaps=[(3, 1.2)], label="Lobby / Office Wall")
wall_x(F, 6, 24, 36, H_INT, WI, gaps=[(27, 1.2), (33, 1.2)], label="Reception / Offices Wall")
wall_y(F, 30, 6, 12, H_INT, WI, label="Ishiyama / Lancer Wall")
wall_y(F, 36, 0, 12, H_INT, WI, gaps=[(3, 1.2)], label="Reception / Nurse Wall")
wall_y(F, 42, 0, 12, H_INT, WI, gaps=[(6, 1.2)], label="Nurse / Guidance Wall")
wall_y(F, 48, 0, 12, H_INT, WI, label="Guidance / Lounge Wall")
locked_door_y(F, 48, 6, -1, "Teachers' Lounge Door (locked)")

# west row along the main hall
W = "Interior/West"
wall_y(W, 12, 12, 80, H_INT, WI, gaps=[(28, 1.2), (40, 1.2), (46, 1.5), (64, 1.2), (76, 1.2)], label="Main Hall West Wall")
for y in (18, 30, 42, 54, 66, 72):
    wall_x(W, y, 0, 12, H_INT, WI, label="Classroom Divider")
locked_door_y(W, 12, 15, +1, "Stairs A Door (locked)")
locked_door_y(W, 12, 69, +1, "Janitor's Closet Door (locked)")

# east side: cafeteria block, locker rooms, gym
E = "Interior/East"
wall_y(E, 20, 12, 40, H_INT, WI, gaps=[(26, 3)], label="Main Hall East Wall (cafeteria)")
wall_y(E, 20, 46, 80, H_INT, WI, gaps=[(50, 1.2), (66, 1.2), (76, 1.2)], label="Main Hall East Wall (locker rooms)")
wall_x(E, 40, 20, 56, H_INT, WI, gaps=[(31, 3)], label="Cross Hall South Wall")
wall_x(E, 46, 20, 28, H_INT, WI, label="Cross Hall North Wall")
wall_x(E, 46, 28, 56, H_GYM, WI, gaps=[(42, 3)], label="Gym South Wall")
wall_y(E, 42, 12, 40, H_INT, WI, gaps=[(32, 8)], label="Cafeteria / Kitchen Wall")
wall_x(E, 24, 42, 56, H_INT, WI, label="Kitchen / Pantry Wall")
locked_door_x(E, 24, 49, +1, "Pantry Door (locked)")
wall_y(E, 28, 46, 80, H_GYM, WI, gaps=[(52, 1.5), (64, 1.5)], label="Gym West Wall")
wall_x(E, 58, 20, 28, H_INT, WI, label="Locker Room Divider")
wall_x(E, 70, 20, 28, H_INT, WI, label="Locker Room / Office Wall")

# north hall and north rooms
N = "Interior/North"
wall_x(N, 80, 0, 12, H_INT, WI, label="Art Room North Wall")
wall_x(N, 80, 20, 28, H_INT, WI, label="Coach Office North Wall")
wall_x(N, 80, 28, 56, H_GYM, WI, label="Gym North Wall")
wall_x(N, 86, 0, 56, H_INT, WI, gaps=[(10, 3), (25, 1.2), (34, 1.2), (43, 1.2), (52, 1.2)], label="North Hall North Wall")
for x in (20, 30, 38, 48):
    wall_y(N, x, 86, 96, H_INT, WI, label="North Room Divider")
locked_door_y(N, 48, 89.6, +1, "Boiler Room Door (locked)")
print("pieces placed:", S.count[0])
