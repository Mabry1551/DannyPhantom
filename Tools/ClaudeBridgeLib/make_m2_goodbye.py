"""Builds /Game/Cinematics/Act1/LS_M2_Goodbye: in the lab, after Danny has turned back into Fenton (the player's own
transformation plays just before this scene), Sam and Tucker say goodbye (dialogue scene M2_Goodbye, 0.5 s in) and
head for the stairs; fade to black. Line lengths (1.5 s + 0.055 s per letter, 2.5 s minimum) set the cut times."""
import math, unreal, cine
from cine import Scene, look, MESH_YAW
assert cine.world().get_name() == "FentonWorks"
LAB_Z = -317.0
T_L1, T_L2, T_L3, T_L4, T_L5, T_FADE, T_END = 0.5, 4.9, 10.1, 12.6, 17.5, 19.7, 21.6
S = Scene("LS_M2_Goodbye", T_END)
DANNY = (10420.0, -1852.0); SAM = (10300.0, -1730.0); TUCKER = (10300.0, -1990.0)
eye = LAB_Z + 105.0
danny_cam = (10120.0, -1900.0, eye + 10.0)                 # well back from Danny: waist-up, not a face close-up
friends_cam = (10545.0, -1857.0, LAB_Z + 190.0)          # over Danny's head, wide enough for both friends
friends_at = (10300.0, -1860.0, LAB_Z + 90.0)
shots = [
    S.shot("Cam 1 Danny", danny_cam, (DANNY[0], DANNY[1], eye - 25), 0.0, T_L2, 28.0),
    S.shot("Cam 2 Friends", friends_cam, friends_at, T_L2, T_L3, 20.0),
    S.shot("Cam 3 Danny", danny_cam, (DANNY[0], DANNY[1], eye - 25), T_L3, T_L4, 28.0),
    S.shot("Cam 4 Friends", friends_cam, friends_at, T_L4, T_L5, 20.0),
    S.shot("Cam 5 Leaving", (10560.0, -1852.0, LAB_Z + 205.0), (9900.0, -1860.0, LAB_Z + 60.0), T_L5, T_END, 22.0),
]
print("camera cuts:", S.cuts(shots))
z = LAB_Z + 7.0
fe = S.person("Danny", "/Game/Characters/danny/DannyFenton/DannyFenton1", 0.7212)
S.transform(fe, [(0.0, *DANNY, z, 180 + MESH_YAW, 0), (T_END, *DANNY, z, 180 + MESH_YAW, 0)], scale=0.7212)
S.anim(fe, "/Game/Characters/danny/DannyFenton/Animations/Breathing_Idle", 0.0, T_END)
for label, mesh, idle, walk, pos, dz in (("Sam", "/Game/Characters/Sam/Basic/SamManson", "/Game/Characters/Sam/Basic/Animations/Neutral_Idle", "/Game/Characters/Sam/Basic/Animations/Walking", SAM, 7.7),
                                         ("Tucker", "/Game/Characters/Tucker/TuckerFoley/TuckerFoley1", "/Game/Characters/Tucker/TuckerFoley/Animations/Idle", "/Game/Characters/Tucker/TuckerFoley/Animations/Walking_While_Texting", TUCKER, 9.3)):
    b = S.person(label, mesh, 0.012)
    f = math.degrees(math.atan2(DANNY[1] - pos[1], DANNY[0] - pos[0])) + MESH_YAW
    zz = LAB_Z + dz
    t_go = T_L5 + (0.6 if label == "Sam" else 0.1)
    S.transform(b, [(0.0, *pos, zz, f, 0), (t_go - 0.5, *pos, zz, f, 0), (t_go, *pos, zz, 180 + MESH_YAW, 0), (T_END, pos[0] - 115.0 * (T_END - t_go), pos[1], zz, 180 + MESH_YAW, 0)], scale=0.012)
    S.anim(b, idle, 0.0, t_go); S.anim(b, walk, t_go, T_END)
S.fade([(0.0, 0.0), (T_FADE, 0.0), (T_END - 0.1, 1.0), (T_END, 1.0)])
S.save()
