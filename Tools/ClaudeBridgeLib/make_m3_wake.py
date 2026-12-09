"""Builds /Game/Cinematics/Act1/LS_M3_Wake: fade in on Danny asleep in bed the next morning; he sinks through the
mattress and the floor and drops into the kitchen in front of the fridge. Dialogue scene M3_Fall starts 5 s in.
His bed is the 1 m high block upstairs at about (7875, 1400), with the chest and TV at its foot."""
import math, unreal, cine
from cine import Scene, look, MESH_YAW, AWAY
w = cine.world(); assert w.get_name() == "FentonWorks"
UP_Z, DOWN_Z = 359.0, -27.0
T_CLOSE, T_SINK, T_DROP, T_LAND, T_UP, T_END = 3.5, 5.0, 7.5, 8.1, 9.7, 12.2
def top(x, y, z0, z1):
    h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, z0), unreal.Vector(x, y, z1), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)
    return h.to_tuple()[4].z if h else None
# find Danny's bed: the 1 m high block upstairs beside his old start point (x 7700..8050, y 1200..1600).
# (The lower bed at about (8700, 190) is Jazz's.)
cells = [(x, y, top(x, y, UP_Z + 200, UP_Z - 30)) for x in range(7650, 8401, 25) for y in range(1200, 1651, 25)]
bed = [(x, y, z) for x, y, z in cells if z is not None and 85 <= z - UP_Z <= 112]
assert bed, "no bed-height surface found"
bx0, bx1 = min(c[0] for c in bed), max(c[0] for c in bed); by0, by1 = min(c[1] for c in bed), max(c[1] for c in bed)
BED = ((bx0 + bx1) / 2.0, (by0 + by1) / 2.0); BED_Z = sum(c[2] for c in bed) / len(bed)
print("bed: x %.0f..%.0f  y %.0f..%.0f  top z %.0f" % (bx0, bx1, by0, by1, BED_Z))
along_y = (by1 - by0) >= (bx1 - bx0)
S = Scene("LS_M3_Wake", T_END)
# Danny lying down: the end of his Dying animation, frozen. In that pose his body runs at 130.6 degrees from the mesh's
# forward axis and its middle is 19 cm left and 13 cm ahead of the actor (at scale 0.7212).
body_dir = 90.0 if along_y else 0.0
yaw_lie = body_dir - 130.6
c, s = math.cos(math.radians(yaw_lie)), math.sin(math.radians(yaw_lie))
off = (-19.0 * c - 12.6 * s, -19.0 * s + 12.6 * c)
LIE = (BED[0] - off[0], BED[1] - off[1])
LAND = (8712.5, -112.5)        # the kitchen, in front of the fridge (his room is not directly above it)
print("landing spot:", LAND, "floor there:", top(LAND[0], LAND[1], DOWN_Z + 200, DOWN_Z - 30))
cam_k = (LAND[0] - 350.0, LAND[1] - 270.0, DOWN_Z + 115.0)
# cameras have to be inside the bedroom walls: take the first spot with the floor under it and a clear view of the bed
bed_target = (BED[0], BED[1], BED_Z + 15.0)
def spot(offsets, height):
    for dx, dy in offsets:
        cand = (BED[0] + dx, BED[1] + dy, UP_Z + height)
        f = top(cand[0], cand[1], UP_Z + 200, UP_Z - 30)
        if f is not None and abs(f - UP_Z) < 15 and cine.blocked(cand, bed_target) is None:
            return cand
    raise RuntimeError("no clear camera spot in the bedroom")
wide = spot(((380, -420), (420, -250), (300, -520), (450, 0), (-380, -420), (-420, -250), (0, -560), (520, 150), (-520, -80)), 175.0)
close = spot(((230, -60), (250, 80), (220, -200), (-230, -60), (-250, 80), (0, -330)), 150.0)
print("wide camera:", wide, " close camera:", close)
toward = (wide[0] + (BED[0] - wide[0]) * 0.12, wide[1] + (BED[1] - wide[1]) * 0.12, wide[2] - 5.0)
shots = [
    S.shot("Cam 1 Bedroom", wide, bed_target, 0.0, T_CLOSE, 24.0, pos2=toward),
    S.shot("Cam 2 Sinking", close, (BED[0], BED[1], BED_Z), T_CLOSE, T_DROP, 32.0),
    S.shot("Cam 3 Kitchen", cam_k, (LAND[0], LAND[1], DOWN_Z + 95.0), T_DROP, T_END, 24.0),
]
print("camera cuts:", S.cuts(shots))
d = S.person("Danny", "/Game/Characters/danny/DannyFenton/DannyFenton1", 0.7212)
face_cam = math.degrees(math.atan2(cam_k[1] - LAND[1], cam_k[0] - LAND[0])) + MESH_YAW
ceiling = UP_Z - 60.0
S.transform(d, [(0.0, *LIE, BED_Z, yaw_lie, 0), (T_SINK, *LIE, BED_Z, yaw_lie, 0), (T_DROP - 1.0 / 30, *LIE, BED_Z - 190.0, yaw_lie, 0),
                (T_DROP, *LAND, ceiling - 110.0, face_cam, 0), (T_LAND, *LAND, DOWN_Z + 7.0, face_cam, 0), (T_END, *LAND, DOWN_Z + 7.0, face_cam, 0)], scale=0.7212)
A = "/Game/Characters/danny/DannyFenton/Animations/"
S.anim(d, A + "Dying", 0.0, T_DROP - 1.0 / 30, start_at=4.3)
S.anim(d, A + "Fall_A_Loop", T_DROP - 1.0 / 30, T_LAND)
S.anim(d, A + "Hit_Reaction", T_LAND, T_UP)
S.anim(d, A + "Breathing_Idle", T_UP, T_END)
S.fade([(0.0, 1.0), (0.4, 1.0), (2.2, 0.0), (T_END, 0.0)])
S.save()
RESULT = {"land": LAND, "face": face_cam - MESH_YAW, "bed": BED}
