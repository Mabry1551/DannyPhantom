"""The town NPC designs (original characters in the show's cartoon style)."""
import math, random
import numpy as np
from kit import nrm, lerp, keyed, se, bez, chain, smooth
from body import (Body, VShape, head, neck, hands, limb, wrinkles, sneaker, dress_shoe, hair_cap, clump, ribbon,
                  garment, vneck, button, pleats, foot_frame, bump, adiff, TAU, HALF)

TEEN_HEAD = [(0.0, 0.016, 0.014, 0.076, 2.0), (0.05, 0.034, 0.03, 0.066, 2.2), (0.15, 0.057, 0.055, 0.046, 2.4),
             (0.28, 0.073, 0.077, 0.026, 2.5), (0.42, 0.083, 0.091, 0.013, 2.4), (0.56, 0.087, 0.099, 0.006, 2.3),
             (0.70, 0.089, 0.103, 0.0, 2.2), (0.84, 0.083, 0.097, -0.006, 2.1), (0.94, 0.062, 0.075, -0.01, 2.0), (1.0, 0.03, 0.04, -0.012, 2.0)]


def torso_keys(b, look):
    zN, zS, zP, SW = b.zN, b.zS, b.zP, b.SW
    dp = look[5] if len(look) > 5 else 1.0
    return [(zN + 0.018, 0.058, 0.052, 0.0, 2.2), (zN - 0.004, SW * 0.44, 0.072 * dp, 0.0, 2.4), (zS + 0.052, SW * 0.74, 0.09 * dp, 0.0, 2.7),
            (zS + 0.012, SW * look[0], 0.105 * dp, 0.006, 2.9), (zS - 0.07, SW * look[1], 0.118 * dp, 0.014, 2.8), (zS - 0.19, SW * look[2], 0.114 * dp, 0.012, 2.7),
            (zP + 0.02, SW * look[3], 0.11 * dp, 0.006, 2.7), (zP - 0.1, SW * look[4], 0.11 * dp, 0.0, 2.7)]


def arm_path(b, x, inset=0.03, end=0.0):
    J = b.J; sh = J[f'upperarm_{x}'] + nrm(J[f'clavicle_{x}'] - J[f'upperarm_{x}']) * inset
    wr = J[f'hand_{x}'] + nrm(J[f'hand_{x}'] - J[f'lowerarm_{x}']) * end
    return [sh, J[f'lowerarm_{x}'], wr]


# =========================================================================================================== student A
def student_a(k, seed=3):
    """Hoodie kid: hoodie with the hood down, drawstrings and a kangaroo pocket, cuffed jeans, high-top sneakers,
    a backpack, and messy swept hair."""
    rnd = random.Random(seed); b = Body(k); J = b.J; F, L, U = b.F, b.L, b.U
    slots = ["Skin", "Hair", "Top", "Bottom", "Detail"]
    # ---------------- head, neck, hands
    hs = head(b, dict(H=0.29, chin=-0.07, keys=[(v, w * 1.06, d * 1.06, f, P) for (v, w, d, f, P) in TEEN_HEAD], jaw_square=0.02,
                      eyes=dict(v=0.53, a=0.30, rx=0.021, ry=0.027, depth=0.011, iris=(0.18, 0.42, 0.2), lash=0.003, look=(0.05, 0.0)),
                      brows=dict(lift=0.015, th=0.006, angle=-0.12, arch=0.003, vc=(0.6, 0.6, 0.6)),
                      nose=dict(top=0.5, tip=0.41, base=0.37, out=0.022, w=0.0105),
                      mouth=dict(v=0.27, w=0.19, smile=0.011, tilt=0.004), ears=dict(v=0.5, h=0.034, w=0.021)))
    neck(b, r=0.04)
    hands(b)
    # ---------------- hoodie
    def folds(z, a):
        r = 1.0; s = math.sin(a)
        dr = smooth((b.zS - 0.12 - z) / 0.2)
        r += 0.014 * dr * math.sin(a * 7 + z * 25) + 0.01 * dr * math.sin(a * 13 + 1.3)
        r += 0.02 * bump(z, b.zP - 0.06, 0.03) * (0.5 + 0.5 * math.sin(a * 9))          # blousing over the hem band
        return r
    tk = torso_keys(b, (0.97, 0.97, 0.93, 0.92, 0.93))
    torso = VShape(b, tk, radial=folds)
    hem = b.zP - 0.09
    torso.build("Hoodie", "Top", list(np.linspace(hem, b.zN + 0.015, 40)), S=40, caps=(True, False), dome=(0.2, 0.0),
                bones=['pelvis', 'spine_01', 'spine_02', 'spine_03', 'neck_01', 'clavicle_l', 'clavicle_r'])
    rib = VShape(b, tk, radial=lambda z, a: 1.0 + 0.006 * math.sin(a * 40))
    rib.build("HemBand", "Top", list(np.linspace(hem - 0.012, hem + 0.045, 5)), S=80, caps=(False, False), grow=0.006,
              bones=['pelvis', 'spine_01'], vc=(0.8, 0.8, 0.8))
    # hood lying down round the back of the neck
    nc = b.axis_at(b.zN + 0.015); pts, W, D, offs = [], [], [], []
    n = 22
    for i in range(n):
        ph = (HALF - 0.72) - (TAU - 1.44) * i / (n - 1)
        bf = ((1 - math.sin(ph)) / 2) ** 1.6
        R = 0.072 + 0.03 * bf
        pts.append(nc + L * math.cos(ph) * R + F * math.sin(ph) * R - U * (0.012 + 0.05 * bf))
        W.append(0.02 + 0.06 * bf); D.append(0.016 + 0.024 * bf); offs.append((-0.02 * bf, 0.012 * bf))
    k.loft("Hood", "Top", pts, W, D, P=2.4, S=18, ref=U, front=F, offs=offs, dome=(0.6, 0.6), bones=['spine_03', 'neck_01', 'clavicle_l', 'clavicle_r'], subdiv=1)
    # hood lining showing along the top edge
    lin = [p + U * (w * 0.8) + (p - nc) * 0.0 for p, w in zip(pts, W)]
    k.tube("HoodLining", "Top", chain(lin[2:-2], 18), 0.008, S=8, bones=['spine_03', 'neck_01'], vc=(0.55, 0.55, 0.55))
    # drawstrings with metal tips
    for sd in (1, -1):
        top = torso.surf(b.zN + 0.0, HALF + sd * 0.42) + F * 0.012
        pts = bez([top, top - U * 0.06 + F * 0.012 + L * sd * 0.004, top - U * 0.13 + F * 0.006 + L * sd * 0.01], 8)
        k.tube(f"String_{sd}", "Detail", pts, 0.0034, S=6, bones=['spine_03', 'spine_02'], vc=(0.92, 0.9, 0.86))
        k.tube(f"Aglet_{sd}", "Detail", [pts[-1] + (pts[-1] - pts[-2]) * 0.2, pts[-1] + (pts[-1] - pts[-2]) * 1.6], 0.0042, S=6, bones=['spine_02'], vc=(0.6, 0.6, 0.62))
    # kangaroo pocket (wider at the bottom), with the slanted openings
    zb = b.zP - 0.03; pts, Wp, offs = [], [], []
    for a in np.linspace(HALF - 0.68, HALF + 0.68, 15):
        u = abs(adiff(a, HALF)) / 0.68; hh = 0.06 - 0.022 * smooth((u - 0.55) / 0.45)
        pts.append(torso.surf(zb + hh, a, grow=0.004)); Wp.append(hh)
    k.loft("Pocket", "Top", pts, Wp, 0.0065, P=6, S=16, ref=U, front=F, dome=(0.3, 0.3), bones=['pelvis', 'spine_01'], vc=(0.92, 0.92, 0.92))
    for sd in (1, -1):
        a0, a1 = HALF + sd * 0.68 * 0.55, HALF + sd * 0.68
        sl = [torso.surf(zb + 0.12 - 0.088 * t, a0 + (a1 - a0) * t, grow=0.012) for t in np.linspace(0, 1, 6)]
        k.tube(f"PocketSlit_{sd}", "Top", sl, 0.0025, S=6, bones=['spine_01'], vc=(0.35, 0.35, 0.35))
    # sleeves and ribbed cuffs
    for x in 'lr':
        ap = arm_path(b, x, inset=0.075, end=-0.03)
        limb(b, f"Sleeve_{x}", "Top", ap, [(0, 0.07), (0.1, 0.068), (0.2, 0.062), (0.55, 0.054), (0.85, 0.051), (1, 0.047)], n=30, S=24,
             folds=wrinkles([0.52, 0.56, 0.82, 0.89, 0.95], amp=0.05, width=0.03, freq=3), caps=(True, False),
             bones=[f'clavicle_{x}', f'upperarm_{x}', f'lowerarm_{x}', f'hand_{x}'])
        wr = J[f'hand_{x}']; fa = nrm(J[f'hand_{x}'] - J[f'lowerarm_{x}'])
        k.loft(f"Cuff_{x}", "Top", [wr - fa * 0.05 + fa * t for t in np.linspace(0, 0.045, 5)], [0.043, 0.042, 0.041, 0.04, 0.039], [0.04, 0.039, 0.038, 0.037, 0.036],
               P=2.2, S=40, ref=F, radial=lambda i, a, u: 1 + 0.03 * math.sin(a * 20), bones=[f'lowerarm_{x}', f'hand_{x}'], vc=(0.8, 0.8, 0.8))
    # ---------------- jeans
    zP, zT, SW = b.zP, b.zT, b.SW
    wk = [(zP + 0.06, SW * 0.76, 0.095, 0.0, 2.6), (zP - 0.02, SW * 0.79, 0.1, -0.004, 2.6), (zT - 0.04, SW * 0.78, 0.1, -0.008, 2.5), (zT - 0.1, SW * 0.5, 0.078, 0.0, 2.3)]
    waist = VShape(b, wk)
    waist.build("JeansSeat", "Bottom", list(np.linspace(zT - 0.1, zP + 0.06, 14)), S=36, caps=(True, True), dome=(0.5, 0.1),
                bones=['pelvis', 'spine_01', 'thigh_l', 'thigh_r'])
    for x in 'lr':
        sd = b.side(x)
        top = b.leg_top(x, 0.09, SW * 0.86)
        ank = J[f'foot_{x}']; kn = J[f'calf_{x}']
        end = lerp(kn, ank, 0.7)
        limb(b, f"Leg_{x}", "Bottom", [top, kn, end], [(0, 0.09), (0.12, 0.084), (0.48, 0.067), (0.75, 0.064), (1, 0.066)], n=34, S=26,
             folds=wrinkles([0.47, 0.52, 0.83, 0.9, 0.96], amp=0.045, width=0.03, freq=3, phase=sd), caps=(False, False),
             bones=['pelvis', f'thigh_{x}', f'calf_{x}', f'foot_{x}'], ref=L)
        dn = nrm(end - kn)
        k.loft(f"JeansCuff_{x}", "Detail", [end - dn * 0.035 + dn * t for t in np.linspace(0, 0.045, 5)], [0.072, 0.075, 0.075, 0.075, 0.072], [0.072, 0.075, 0.075, 0.075, 0.072],
               P=2.2, S=30, ref=L, bones=[f'calf_{x}', f'foot_{x}'], vc=(0.36, 0.47, 0.66))
        # outer seam
        seam = [p + L * sd * 0.0 for p in chain([top, kn, end], 16)]
        sn = []
        for i, p in enumerate(seam):
            u = i / 15; r = keyed([(0, 0.09), (0.12, 0.084), (0.48, 0.067), (0.75, 0.064), (1, 0.066)], u)[0]
            sn.append(p + L * sd * (r + 0.0015))
        k.tube(f"Seam_{x}", "Bottom", sn, 0.0016, S=5, bones=['pelvis', f'thigh_{x}', f'calf_{x}'], vc=(0.7, 0.7, 0.7))
    # back pockets
    for sd in (1, -1):
        c = waist.surf(zT - 0.035, -HALF + sd * 0.45, grow=0.003)
        k.box(f"BackPocket_{sd}", "Bottom", c, (0.085, 0.008, 0.09), axes=(nrm(L * math.cos(0.45 * sd) + F * 0.0), -F, U), bevel=0.3, bones=['pelvis', 'thigh_l' if sd > 0 else 'thigh_r'], vc=(0.85, 0.85, 0.85), P=5)
    # ---------------- shoes
    for x in 'lr':
        sneaker(b, x, high=True, vc_upper=(0.85, 0.85, 0.82), vc_sole=(0.95, 0.95, 0.92), vc_lace=(0.95, 0.95, 0.95), vc_accent=(0.85, 0.16, 0.14))
    # ---------------- backpack
    zc = b.zS - 0.17; back = torso.surf(zc, -HALF); dep = 0.13
    pc = back - F * (dep / 2 - 0.01)
    k.box("Pack", "Detail", pc, (0.28, dep, 0.36), axes=(L, F, U), bevel=0.35, P=3.0, S=24, rigid='spine_02', vc=(0.16, 0.36, 0.62), subdiv=1)
    k.box("PackPocket", "Detail", pc - F * (dep / 2 + 0.018) - U * 0.07, (0.21, 0.05, 0.15), axes=(L, F, U), bevel=0.4, P=3.0, S=20, rigid='spine_02', vc=(0.1, 0.24, 0.45), subdiv=1)
    # zipper along the top seam of the main part (over the top from side to side)
    zt = [pc + L * 0.13 * math.cos(t) + U * (0.175 * math.sin(t)) * 1.0 for t in np.linspace(0.25, math.pi - 0.25, 16)]
    k.tube("PackZip", "Detail", [p - F * 0.0 for p in zt], 0.004, S=6, rigid='spine_02', vc=(0.08, 0.08, 0.09))
    pz = [pc - F * (dep / 2 + 0.043) - U * 0.07 + L * 0.1 * math.cos(t) + U * 0.07 * math.sin(t) for t in np.linspace(0.3, math.pi - 0.3, 12)]
    k.tube("PocketZip", "Detail", pz, 0.0035, S=6, rigid='spine_02', vc=(0.08, 0.08, 0.09))
    k.box("ZipPull", "Detail", pz[2] - U * 0.018, (0.012, 0.004, 0.026), axes=(L, F, U), bevel=0.3, rigid='spine_02', vc=(0.7, 0.7, 0.72))
    k.tube("Handle", "Detail", bez([pc + U * 0.17 + L * 0.04, pc + U * 0.215, pc + U * 0.17 - L * 0.04], 8), 0.006, S=6, rigid='spine_02', vc=(0.08, 0.08, 0.09))
    for x in 'lr':
        sd = b.side(x)
        q = [pc + U * 0.15 + L * sd * 0.075 + F * dep * 0.5,
             torso.on(b.axis_at(b.zS + 0.05) + L * sd * b.SW * 0.45, 0.014),
             torso.on(b.axis_at(b.zS - 0.06) + L * sd * b.SW * 0.6 + F * 0.3, 0.012),
             torso.on(b.axis_at(b.zS - 0.19) + L * sd * b.SW * 0.74 + F * 0.3, 0.012),
             torso.on(b.axis_at(b.zS - 0.25) + L * sd * b.SW * 1.0, 0.012),
             pc - U * 0.16 + L * sd * 0.115 + F * dep * 0.3]
        pts = chain(q, 34)
        # keep the middle of the strap lying on the hoodie (the ends run to the pack)
        pts = [torso.on(p, 0.011) if 7 <= i <= 27 else p for i, p in enumerate(pts)]
        pts = chain(pts, 34)
        ns = []
        for p in pts:
            qq = p - b.axis_at(p[2]); qq[2] = 0; nn = nrm(qq)
            if p[2] > b.zS - 0.02: nn = nrm(nn + U * 1.2)
            ns.append(nn)
        ribbon(b, f"Strap_{x}", "Detail", pts, ns, 0.025, 0.007, P=3.0, bones=['spine_02', 'spine_03', f'clavicle_{x}'], vc=(0.13, 0.25, 0.42))
        bk = pts[12]
        k.box(f"Buckle_{x}", "Detail", bk + ns[12] * 0.006, (0.034, 0.006, 0.022), axes=(nrm(np.cross(ns[12], nrm(pts[13] - pts[11]))), ns[12], nrm(pts[13] - pts[11])),
              bevel=0.3, rigid='spine_03', vc=(0.55, 0.55, 0.58))
    # ---------------- hair: a shell over the scalp plus chunky locks
    hl = lambda a: 0.64 + 0.16 * max(0, math.sin(a)) ** 1.5 - 0.27 * max(0, -math.sin(a)) ** 1.2
    th = lambda v, a: 0.012 + 0.02 * smooth((v - 0.6) / 0.35)
    hair_cap(b, hs, hl, th)
    jit = lambda s: (rnd.random() - 0.5) * 2 * s
    for i, a in enumerate(np.linspace(HALF - 0.6, HALF + 0.5, 6)):        # fringe swept to his right
        flow = F * 0.55 - U * 1.0 - L * 0.45 + U * jit(0.15)
        clump(b, hs, f"Fringe{i}", 0.93 + jit(0.02), a + jit(0.05), flow, 0.13 + jit(0.02), 0.036, lift=0.016, curl=0.12, shell=0.02)
    for i in range(7):                                                       # spikes on top
        a = HALF - 0.2 - i * 0.55 + jit(0.15)
        flow = U * 0.45 - F * 0.9 + (L * math.cos(a) + F * math.sin(a)) * 0.35 + U * jit(0.15)
        clump(b, hs, f"Top{i}", 0.96 + jit(0.02), a, flow, 0.085 + jit(0.015), 0.045, lift=0.018, curl=0.12, shell=0.02)
    for i, a in enumerate(np.linspace(-HALF - 1.25, -HALF + 1.25, 8)):      # back of the head, falling
        out = L * math.cos(a) + F * math.sin(a)
        flow = -U * 1.0 + out * 0.35 + U * jit(0.1)
        clump(b, hs, f"Back{i}", 0.8 + jit(0.04), a + jit(0.05), flow, 0.12 + jit(0.02), 0.046, lift=0.016, curl=0.14, shell=0.02)
    for x, a0 in (('l', 0.0), ('r', math.pi)):                              # over the ears
        for i in range(2):
            a = a0 + (0.15 - 0.3 * i) * (1 if x == 'l' else -1)
            out = L * math.cos(a) + F * math.sin(a)
            clump(b, hs, f"Side{x}{i}", 0.76, a, -U + out * 0.25 - F * 0.35, 0.085, 0.034, lift=0.012, curl=0.1, shell=0.018)
    for i, a in enumerate((HALF + 0.15, HALF - 0.35)):                     # two flicked-up bits at the front
        clump(b, hs, f"Flick{i}", 0.985, a, U * 0.6 + F * 0.8 - L * 0.25, 0.07, 0.036, lift=0.012, curl=0.05, shell=0.02)
    return slots



GIRL_HEAD = [(0.0, 0.014, 0.012, 0.074, 2.0), (0.05, 0.03, 0.028, 0.064, 2.1), (0.15, 0.053, 0.052, 0.045, 2.2),
             (0.28, 0.07, 0.075, 0.026, 2.3), (0.42, 0.081, 0.09, 0.013, 2.3), (0.56, 0.086, 0.099, 0.006, 2.2),
             (0.70, 0.088, 0.103, 0.0, 2.2), (0.84, 0.082, 0.097, -0.006, 2.1), (0.94, 0.061, 0.075, -0.01, 2.0), (1.0, 0.03, 0.04, -0.012, 2.0)]


def strap_over(b, vs, name, mat, pts_ctrl, n=40, lift=0.011, W=0.02, D=0.005, on=None, bones=None, vc=(1, 1, 1)):
    """a strap through control points, its middle pressed onto the shape vs"""
    pts = chain(pts_ctrl, n)
    on = on or (lambda i: True)
    pts = [vs.on(p, lift) if on(i) else p for i, p in enumerate(pts)]
    pts = chain(pts, n); ns = []
    for p in pts:
        q = p - b.axis_at(p[2]); q[2] = 0; nn = nrm(q)
        if p[2] > b.zS - 0.02: nn = nrm(nn + b.U * 1.2)
        ns.append(nn)
    return ribbon(b, name, mat, pts, ns, W, D, P=3.0, bones=bones, vc=vc), pts, ns


# =========================================================================================================== student B
def student_b(k, seed=11):
    """Preppy student: sweater vest over a white shirt with the sleeves rolled, pleated skirt, knee socks, Mary Janes,
    a messenger bag across the chest, and a high ponytail with a scrunchie, side-swept bangs and a headband."""
    rnd = random.Random(seed); b = Body(k); J = b.J; F, L, U = b.F, b.L, b.U
    zP, zT, zS, zN, SW = b.zP, b.zT, b.zS, b.zN, b.SW
    slots = ["Skin", "Hair", "Top", "Bottom", "Detail"]
    hs = head(b, dict(H=0.285, chin=-0.068, keys=[(v, w * 1.04, d * 1.04, f, P) for (v, w, d, f, P) in GIRL_HEAD],
                      eyes=dict(v=0.52, a=0.335, rx=0.021, ry=0.028, depth=0.011, iris=(0.45, 0.28, 0.12), lash=0.0034, flick=0.009, look=(0.05, 0.02)),
                      brows=dict(lift=0.018, th=0.0042, angle=0.03, arch=0.007, vc=(0.6, 0.6, 0.6)),
                      nose=dict(top=0.47, tip=0.415, base=0.39, out=0.013, w=0.0082),
                      mouth=dict(v=0.285, w=0.16, smile=0.013, vc=(0.66, 0.2, 0.26), lip=0.6), ears=dict(v=0.49, h=0.03, w=0.018)))
    neck(b, r=0.036)
    hands(b, scale=1.12)
    # ---------------- shirt, collar
    tk = torso_keys(b, (0.88, 0.86, 0.76, 0.8, 0.86, 0.92))
    shirt = VShape(b, tk)
    WHITE = (0.96, 0.96, 0.94)
    shirt.build("Shirt", "Detail", list(np.linspace(zP - 0.02, zN + 0.018, 30)), S=40, caps=(True, False),
                bones=['pelvis', 'spine_01', 'spine_02', 'spine_03', 'neck_01', 'clavicle_l', 'clavicle_r'], vc=WHITE)
    nc = b.axis_at(zN + 0.02)
    k.loft("CollarBand", "Detail", [nc - U * 0.005, nc + U * 0.03], [0.05, 0.047], [0.047, 0.044], P=2.2, S=32, ref=L, caps=(False, False),
           bones=['neck_01', 'spine_03'], vc=WHITE)
    for sd in (1, -1):
        p0 = nc + U * 0.025 + L * sd * 0.045 + F * 0.01
        tip = shirt.on(b.axis_at(zN - 0.045) + L * sd * 0.03 + F * 0.3, 0.004)
        p1 = shirt.on(b.axis_at(zN - 0.01) + L * sd * 0.065 + F * 0.3, 0.004)
        pts = [p0, lerp(p0, p1, 0.5) + F * 0.004, p1, tip]
        ns = [nrm(F * 0.8 + U * 0.5), nrm(F + U * 0.3), F, F]
        ribbon(b, f"CollarPt_{sd}", "Detail", chain(pts, 8), [nrm(lerp(ns[min(3, int(i / 2.4))], F, 0.3)) for i in range(8)],
               [0.016, 0.018, 0.019, 0.018, 0.016, 0.012, 0.007, 0.002], 0.0028, P=4, bones=['neck_01', 'spine_03'], vc=WHITE)
    # ---------------- sweater vest with a V neck
    TOPC = (1, 1, 1)
    top_v = vneck(zN + 0.012, zS - 0.12, 0.7)
    garment(b, shirt, "Vest", "Top", zP - 0.045, top_v, S=48, R=16, grow=0.009, thick=0.007,
            bones=['pelvis', 'spine_01', 'spine_02', 'spine_03', 'neck_01', 'clavicle_l', 'clavicle_r'],
            flare=lambda t, a: 0.006 * bump(t, 0.12, 0.12))
    vline = [shirt.surf(top_v(a), a, 0.013) for a in np.linspace(HALF - 0.7, HALF + 0.7, 23)]
    k.tube("VTrim", "Top", vline, 0.0055, S=8, bones=['spine_03', 'spine_02'], vc=(0.72, 0.72, 0.72))
    rib = VShape(b, tk, radial=lambda z, a: 1.0 + 0.006 * math.sin(a * 40))
    rib.build("VestHem", "Top", list(np.linspace(zP - 0.052, zP - 0.01, 4)), S=80, caps=(False, False), grow=0.012,
              bones=['pelvis', 'spine_01'], vc=(0.72, 0.72, 0.72))
    # cable-knit pattern down the front: two braided ridges
    for sd in (1, -1):
        for i in range(7):
            z0_ = zS - 0.15 - i * 0.045
            if z0_ < zP: break
            a0 = HALF + sd * 0.42
            pts = [shirt.surf(z0_ - 0.04 * t, a0 + 0.06 * math.sin(math.pi * t) * (1 if i % 2 else -1), 0.012) for t in np.linspace(0, 1, 6)]
            k.tube(f"Cable_{sd}{i}", "Top", pts, 0.006, S=8, bones=['spine_01', 'spine_02'], vc=(0.9, 0.9, 0.9))
    # ---------------- shirt sleeves rolled to the elbow, bare forearms
    for x in 'lr':
        ap = arm_path(b, x, inset=0.07)
        el, wr = J[f'lowerarm_{x}'], J[f'hand_{x}']
        end = lerp(el, wr, 0.22)
        limb(b, f"Sleeve_{x}", "Detail", [ap[0], el, end], [(0, 0.064), (0.12, 0.06), (0.6, 0.05), (1, 0.047)], n=24, S=22,
             folds=wrinkles([0.55, 0.62, 0.85, 0.93], amp=0.05, width=0.03), caps=(True, False), bones=[f'clavicle_{x}', f'upperarm_{x}', f'lowerarm_{x}'], vc=WHITE)
        da = nrm(wr - el)
        k.loft(f"Roll_{x}", "Detail", [end - da * 0.035 + da * t for t in np.linspace(0, 0.04, 5)], [0.05, 0.054, 0.055, 0.054, 0.05], [0.048, 0.052, 0.053, 0.052, 0.048],
               P=2.2, S=24, ref=F, bones=[f'lowerarm_{x}'], vc=(0.9, 0.9, 0.88))
        limb(b, f"Forearm_{x}", "Skin", [lerp(el, wr, 0.05), wr], [(0, 0.04), (0.3, 0.038), (1, 0.03)], n=12, S=18, caps=(False, False),
             bones=[f'lowerarm_{x}', f'hand_{x}'])
        # vest armhole trim round the top of the sleeve
        sh = ap[0]; da2 = nrm(el - sh); c = sh + da2 * 0.045
        k.loft(f"Armhole_{x}", "Top", [c - da2 * 0.008, c + da2 * 0.008], [0.069] * 2, [0.069] * 2, P=2.1, S=28, ref=U, bones=[f'clavicle_{x}', f'upperarm_{x}'], vc=(0.72, 0.72, 0.72))
    # ---------------- pleated skirt
    kn = 0.5 * (J['calf_l'][2] + J['calf_r'][2]); zW = zP + 0.045; zhem = zT + (kn - zT) * 0.5
    sk = VShape(b, [(zW, SW * 0.73, 0.088, 0.0, 2.4), (zT + 0.02, SW * 0.86, 0.105, -0.006, 2.4), (zhem, SW * 1.04, 0.135, -0.012, 2.2)])
    pl = pleats(18, 0.035)
    sk.radial = lambda z, a: pl(z, a, zW, zhem)
    garment(b, sk, "Skirt", "Bottom", zhem, zW - 0.01, S=72, R=14, thick=0.005, sharp=True,
            bones=['pelvis', 'spine_01']).hem = (zT + 0.06, zT - 0.12, 0.96)
    wb = VShape(b, [(zW + 0.03, SW * 0.73, 0.088, 0.0, 2.4), (zW - 0.02, SW * 0.74, 0.089, 0.0, 2.4)])
    wb.build("Waistband", "Bottom", [zW - 0.015, zW + 0.012], S=40, caps=(False, False), grow=0.006, bones=['pelvis', 'spine_01'], vc=(0.8, 0.8, 0.8))
    # ---------------- legs, knee socks, Mary Janes
    for x in 'lr':
        sd = b.side(x); th_, kn_, an_ = J[f'thigh_{x}'], J[f'calf_{x}'], J[f'foot_{x}']
        limb(b, f"Leg_{x}", "Skin", [b.leg_top(x, 0.074, SW * 0.76, -0.01), kn_, an_ + U * 0.02], [(0, 0.066), (0.2, 0.063), (0.47, 0.047), (0.6, 0.052), (0.8, 0.045), (1, 0.034)], n=30, S=22,
             caps=(True, False), bones=['pelvis', f'thigh_{x}', f'calf_{x}', f'foot_{x}'], ref=L)
        st = lerp(kn_, an_, 0.1)
        limb(b, f"Sock_{x}", "Detail", [st, an_ + U * 0.01], [(0, 0.054), (0.25, 0.058), (0.6, 0.048), (1, 0.039)], n=14, S=22, caps=(False, False),
             bones=[f'calf_{x}', f'foot_{x}'], vc=(0.12, 0.14, 0.26), ref=L)
        dn = nrm(an_ - kn_)
        for j, o in enumerate((0.012, 0.03)):
            c = st + dn * o
            k.loft(f"SockBand_{x}{j}", "Detail", [c - dn * 0.004, c + dn * 0.004], [0.0565, 0.0565], [0.0565, 0.0565], P=2.1, S=24, ref=L, bones=[f'calf_{x}'], vc=(0.95, 0.95, 0.95))
        heel, d, s_, length = dress_shoe(b, x, vc=(0.08, 0.06, 0.06), vc_sole=(0.05, 0.04, 0.04), heel_h=0.02, size=0.95)
        u = 0.42; mid = heel + d * length * u + U * 0.064
        strap = [mid + s_ * 0.046 - U * 0.032, mid + s_ * 0.03 + U * 0.004, mid + U * 0.012, mid - s_ * 0.03 + U * 0.004, mid - s_ * 0.046 - U * 0.032]
        sp = chain(strap, 12)
        ribbon(b, f"MJStrap_{x}", "Detail", sp, [nrm(p - (mid - U * 0.03)) for p in sp], 0.009, 0.0025, bones=[f'foot_{x}'], vc=(0.08, 0.06, 0.06))
        button(b, f"MJButton_{x}", "Detail", sp[1], nrm(sp[1] - (mid - U * 0.03)), r=0.006, vc=(0.85, 0.75, 0.4), rigid=f'foot_{x}')
    # ---------------- messenger bag
    bagc = sk.surf(zT - 0.0, -HALF - 0.55, 0.05); bn = nrm(sk.normal(zT, -HALF - 0.55)); bt = nrm(np.cross(U, bn))
    k.box("Bag", "Detail", bagc, (0.23, 0.065, 0.18), axes=(bt, bn, U), bevel=0.3, P=3.2, S=20, rigid='pelvis', vc=(0.55, 0.33, 0.18), subdiv=1)
    k.box("BagFlap", "Detail", bagc + bn * 0.034 + U * 0.03, (0.235, 0.012, 0.125), axes=(bt, bn, U), bevel=0.35, P=4, S=20, rigid='pelvis', vc=(0.42, 0.24, 0.12))
    k.box("BagClasp", "Detail", bagc + bn * 0.042 - U * 0.012, (0.03, 0.006, 0.02), axes=(bt, bn, U), bevel=0.3, rigid='pelvis', vc=(0.85, 0.75, 0.4))
    top_l = b.axis_at(zS + 0.05) + L * SW * 0.42
    front = [bagc + bt * 0.1 + U * 0.08, sk.surf(zT + 0.05, math.pi + 0.15, 0.03), b.axis_at(zP + 0.12) + (-L) * SW * 0.75 + F * 0.4,
             b.axis_at(zS - 0.12) + F * 0.4 + L * 0.02, b.axis_at(zS - 0.02) + L * SW * 0.36 + F * 0.4, top_l + U * 0.05]
    strap_over(b, shirt, "BagStrapF", "Detail", front, n=40, lift=0.018, W=0.019, D=0.004, on=lambda i: 4 <= i <= 39,
               bones=['pelvis', 'spine_01', 'spine_02', 'spine_03', 'clavicle_l'], vc=(0.42, 0.24, 0.12))
    back = [top_l + U * 0.05, b.axis_at(zS - 0.08) - F * 0.4 + L * 0.03, b.axis_at(zP + 0.1) - F * 0.4 - L * SW * 0.4, bagc - bt * 0.1 + U * 0.08]
    strap_over(b, shirt, "BagStrapB", "Detail", back, n=30, lift=0.018, W=0.019, D=0.004, on=lambda i: i <= 25,
               bones=['pelvis', 'spine_01', 'spine_02', 'spine_03', 'clavicle_l'], vc=(0.42, 0.24, 0.12))
    # ---------------- hair: pulled back into a high ponytail
    hl = lambda a: 0.62 + 0.2 * max(0, math.sin(a)) ** 1.4 - 0.25 * max(0, -math.sin(a)) ** 1.2
    th = lambda v, a: 0.009 + 0.013 * smooth((v - 0.6) / 0.35)
    hair_cap(b, hs, hl, th)
    jit = lambda s: (rnd.random() - 0.5) * 2 * s
    zr = hs.z0 + hs.H * 0.8; root = hs.surf(zr, -HALF) + hs.normal(zr, -HALF) * 0.028
    # combed-back locks from the hairline to the ponytail
    for i, a in enumerate(np.linspace(HALF - 1.5, HALF + 1.5, 9)):
        v = 0.86 + jit(0.02); z = hs.z0 + hs.H * v; p = hs.surf(z, a)
        clump(b, hs, f"Comb{i}", v, a, nrm(root - p), np.linalg.norm(root - p) * 0.9, 0.05, lift=0.02, curl=0.08, shell=0.012, thick=0.35)
    # ponytail: a main lock and five thinner ones round it, curling at the tips
    pt = [root, root - F * 0.08 + U * 0.03, root - F * 0.13 - U * 0.16, root - F * 0.07 - U * 0.33]
    for i in range(6):
        ang = TAU * i / 5; off = (L * math.cos(ang) + U * math.sin(ang) * 0.6) * (0.0 if i == 5 else 0.018)
        pp = [pt[0] + off * 0.3, pt[1] + off, pt[2] + off * 1.4 + F * jit(0.01), pt[3] + off * 0.8 + L * jit(0.03) + U * jit(0.03)]
        path = bez(pp, 14); us = np.linspace(0, 1, 14)
        w0 = 0.045 if i == 5 else 0.026
        Wd = [w0 * (0.6 + 0.6 * math.sin(math.pi * min(1, u * 1.4) * 0.5 + 0.4)) * (1 - u) ** 0.85 + 0.002 for u in us]
        k.loft(f"Pony{i}", "Hair", path, Wd, [w * 0.8 for w in Wd], P=2.2, S=12, ref=L, front=-F, dome=(0.3, 0.6), rigid='head',
               twist=0.8 * (1 if i % 2 else -1))
    ring = [root - F * 0.012 + (L * math.cos(t) + U * math.sin(t)) * 0.03 for t in np.linspace(0, TAU, 25)[:-1]]
    k.loft("Scrunchie", "Detail", ring, 0.013, 0.012, P=2.0, S=10, ref=-F, loop=True, rigid='head',
           radial=lambda i, a, u: 1 + 0.18 * math.sin(u * TAU * 7), vc=(0.9, 0.3, 0.45))
    # side-swept bangs and face-framing locks
    for i, a in enumerate(np.linspace(HALF - 0.55, HALF + 0.45, 5)):
        clump(b, hs, f"Bang{i}", 0.95 + jit(0.015), a, F * 0.35 - U * 0.9 - L * 0.75, 0.12 + jit(0.015), 0.036, lift=0.014, curl=0.2, shell=0.016)
    for x, a in (('l', HALF - 1.05), ('r', HALF + 1.05)):
        for j in range(2):
            clump(b, hs, f"Frame{x}{j}", 0.8 - 0.03 * j, a + (0.12 * j) * (1 if x == 'l' else -1), -U + F * 0.25, 0.17 - 0.03 * j, 0.03, lift=0.01, curl=0.12, shell=0.012)
    # headband over the top
    pts = []
    for sd, a in ((1, 0.32), (-1, math.pi - 0.32)):
        seq = np.linspace(0.6, 0.985, 8)
        for v in (seq if sd > 0 else seq[::-1]):
            z = hs.z0 + hs.H * v; pts.append(hs.surf(z, a) + hs.normal(z, a) * (th(v, a) + 0.008))
    hb = chain(pts, 24)
    k.loft("Headband", "Detail", hb, 0.012, 0.005, P=3.5, S=10, ref=F, rigid='head', vc=(0.9, 0.3, 0.45))
    return slots



MAN_HEAD = [(0.0, 0.03, 0.022, 0.07, 2.5), (0.05, 0.05, 0.038, 0.062, 2.8), (0.15, 0.07, 0.062, 0.044, 3.0), (0.28, 0.082, 0.082, 0.027, 2.8),
            (0.42, 0.087, 0.093, 0.014, 2.5), (0.56, 0.088, 0.098, 0.006, 2.3), (0.70, 0.088, 0.1, 0.0, 2.2), (0.84, 0.082, 0.094, -0.006, 2.1),
            (0.94, 0.061, 0.073, -0.01, 2.0), (1.0, 0.03, 0.04, -0.012, 2.0)]


def glasses(b, hs, vc=(0.1, 0.07, 0.05), w=1.55, h=1.45, r=0.0024):
    k = b.k; inner = {}
    for x, (ctr, side, up, n, rx, ry) in hs.eyes.items():
        c = ctr + n * 0.014
        ring = [c + side * se(t, 3.2)[0] * rx * w + up * se(t, 3.2)[1] * ry * h for t in np.linspace(0, TAU, 33)[:-1]]
        k.loft(f"Rim_{x}", "Detail", ring, r, r, S=6, loop=True, ref=n, rigid='head', vc=vc)
        inner[x] = c - side * rx * w; outer = c + side * rx * w + up * ry * 0.4
        ear = hs.surf(hs.z0 + hs.H * 0.56, 0.0 if np.dot(side, b.L) > 0 else math.pi) + side * 0.012
        k.tube(f"Temple_{x}", "Detail", bez([outer, outer + side * 0.01 - n * 0.02, ear - b.F * 0.015 + b.U * 0.004], 8), r * 0.9, S=6, rigid='head', vc=vc)
    a, c = inner['l'], inner['r']
    k.tube("Bridge", "Detail", bez([a, (a + c) / 2 + b.U * 0.006 + b.F * 0.004, c], 6), r, S=6, rigid='head', vc=vc)


def lapel_coat(b, vs, name, mat, top_fn, a_lo, a_hi, widths, zof, lift=0.012, bones=None, vc=(1, 1, 1), sd=1):
    """a lapel lying on the coat along the V edge between angles a_lo..a_hi (one side), folded back toward the side"""
    pts, ns = [], []
    for t in np.linspace(0, 1, len(widths)):
        a = a_lo + (a_hi - a_lo) * t; z = top_fn(a)
        p = vs.surf(z - 0.002, a, lift); n_ = vs.normal(z, a); pts.append(p); ns.append(n_)
    # widths spread toward the outside: shift each point sideways by half its width
    out = []
    for i, p in enumerate(pts):
        t_ = nrm(pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]); s_ = nrm(np.cross(t_, ns[i]))
        if np.dot(s_, b.L) * sd < 0: s_ = -s_
        out.append(p + s_ * widths[i] * 0.9)
    return ribbon(b, name, mat, out, ns, widths, 0.004, P=5, bones=bones, vc=vc)


# =========================================================================================================== citizen A
def citizen_a(k, seed=21):
    """Office worker: suit jacket with notch lapels, pocket flaps and a pocket square, shirt and striped tie,
    pressed slacks, brown brogues, glasses, a neat moustache and a side-parted haircut."""
    rnd = random.Random(seed); b = Body(k); J = b.J; F, L, U = b.F, b.L, b.U
    zP, zT, zS, zN, SW = b.zP, b.zT, b.zS, b.zN, b.SW
    slots = ["Skin", "Hair", "Top", "Bottom", "Detail"]
    hs = head(b, dict(H=0.275, chin=-0.062, keys=[(v, w * 1.05, d * 1.04, f, P) for (v, w, d, f, P) in MAN_HEAD], jaw_square=0.03, flat=0.05,
                      eyes=dict(v=0.545, a=0.34, rx=0.017, ry=0.019, depth=0.009, iris=(0.32, 0.45, 0.62), lash=0.0028, lid=0.38, lower=1, look=(0.0, -0.05)),
                      brows=dict(lift=0.013, th=0.0075, angle=-0.06, arch=0.002, w=1.3, vc=(0.55, 0.55, 0.55)),
                      nose=dict(top=0.52, tip=0.4, base=0.355, out=0.03, w=0.0135),
                      mouth=dict(v=0.255, w=0.2, smile=0.004, lip=0.8), ears=dict(v=0.5, h=0.036, w=0.022)))
    glasses(b, hs)
    # moustache: two thick tapered locks under the nose
    for sd in (1, -1):
        pts = []
        for t in np.linspace(0, 1, 9):
            a = HALF + sd * (0.02 + 0.3 * t); z = hs.z0 + hs.H * (0.33 - 0.045 * t ** 1.5)
            pts.append(hs.surf(z, a) + hs.normal(z, a) * 0.006)
        Wm = [0.011 * (1 - 0.75 * t ** 1.4) + 0.002 for t in np.linspace(0, 1, 9)]
        k.loft(f"Moustache_{sd}", "Hair", pts, Wm, [w * 0.6 for w in Wm], P=2.2, S=10, ref=U, front=F, rigid='head', vc=(0.85, 0.85, 0.85))
    neck(b, r=0.05)
    hands(b, scale=1.22)
    # ---------------- shirt, collar, tie
    def belly(z, a):
        s = math.sin(a)
        return 1 + 0.07 * max(0, s) ** 2 * bump(z, zP + 0.1, 0.11) + 0.02 * bump(z, zS - 0.08, 0.08)
    tk = torso_keys(b, (0.98, 0.98, 0.95, 0.98, 0.99, 1.08))
    shirt = VShape(b, tk, radial=belly)
    WHITE = (0.93, 0.95, 0.98)
    shirt.build("Shirt", "Detail", list(np.linspace(zP - 0.05, zN + 0.02, 30)), S=40, caps=(True, False),
                bones=['pelvis', 'spine_01', 'spine_02', 'spine_03', 'neck_01', 'clavicle_l', 'clavicle_r'], vc=WHITE)
    nc = b.axis_at(zN + 0.02)
    k.loft("CollarBand", "Detail", [nc - U * 0.005, nc + U * 0.035], [0.058, 0.055], [0.055, 0.052], P=2.2, S=32, ref=L, caps=(False, False),
           bones=['neck_01', 'spine_03'], vc=WHITE)
    for sd in (1, -1):
        p0 = nc + U * 0.03 + L * sd * 0.05 + F * 0.012
        p1 = shirt.on(b.axis_at(zN - 0.008) + L * sd * 0.07 + F * 0.3, 0.004)
        tip = shirt.on(b.axis_at(zN - 0.05) + L * sd * 0.035 + F * 0.3, 0.004)
        ribbon(b, f"CollarPt_{sd}", "Detail", chain([p0, lerp(p0, p1, 0.5) + F * 0.004, p1, tip], 8), [nrm(F + U * 0.4)] * 3 + [F] * 5,
               [0.017, 0.019, 0.02, 0.019, 0.016, 0.012, 0.007, 0.002], 0.003, P=4, bones=['neck_01', 'spine_03'], vc=WHITE)
    knot = shirt.on(b.axis_at(zN - 0.0) + F * 0.3, 0.014)
    TIE = (0.68, 0.12, 0.16)
    k.blob("TieKnot", "Detail", knot, 0.014, 0.012, 0.018, axis=nrm(U - F * 0.3), side=L, S=12, N=8, bones=['spine_03', 'neck_01'], vc=TIE)
    blade = [shirt.on(b.axis_at(z) + F * 0.3, 0.011 + 0.004 * (z < zP + 0.15)) for z in np.linspace(zN - 0.015, zP + 0.035, 16)]
    Wt = [0.012 + 0.022 * smooth(t / 0.85) - 0.03 * max(0, t - 0.88) / 0.12 for t in np.linspace(0, 1, 16)]
    k.loft("TieBlade", "Detail", blade, Wt, 0.003, P=5, S=12, ref=L, front=F, bones=['spine_01', 'spine_02', 'spine_03'], vc=TIE)
    for i in range(6):                                             # diagonal stripes on the tie
        t = 0.15 + i * 0.12; j = int(t * 15); p = blade[j]; w_ = Wt[j]
        k.tube(f"TieStripe{i}", "Detail", [p + L * w_ * 0.95 + U * 0.008 + F * 0.0035, p - L * w_ * 0.95 - U * 0.008 + F * 0.0035], 0.0022, S=5,
               bones=['spine_01', 'spine_02'], vc=(0.9, 0.78, 0.35))
    # ---------------- jacket
    zb = zP + 0.06; top_v = vneck(zN + 0.015, zb, 0.62)
    jk = VShape(b, tk, radial=belly)
    hem = zP - 0.15
    garment(b, jk, "Jacket", "Top", hem, top_v, S=52, R=18, grow=0.014, thick=0.008,
            bones=['pelvis', 'spine_01', 'spine_02', 'spine_03', 'neck_01', 'clavicle_l', 'clavicle_r'],
            flare=lambda t, a: 0.012 * (1 - t) ** 2 + 0.004 * bump(t, 0.75, 0.1))
    for sd in (1, -1):
        a_lo = HALF + sd * 0.62; a_hi = HALF + sd * 0.012
        wl = [0.018, 0.024, 0.032, 0.038, 0.04, 0.036, 0.028, 0.02, 0.012, 0.006, 0.002]
        lapel_coat(b, jk, f"Lapel_{sd}", "Top", top_v, a_lo, a_hi, wl, 0, lift=0.02, sd=sd, bones=['spine_02', 'spine_03', 'clavicle_l' if sd > 0 else 'clavicle_r'], vc=(0.9, 0.9, 0.9))
    # collar round the back of the neck
    pts = [b.axis_at(zN + 0.012) + (L * math.cos(ph) + F * math.sin(ph)) * (0.068 + 0.004 * math.sin(ph) ** 2) for ph in np.linspace(HALF - 0.6, -TAU + HALF + 0.6, 20)]
    k.loft("JacketCollar", "Top", pts, 0.022, 0.007, P=4, S=12, ref=U, front=F, bones=['neck_01', 'spine_03'], vc=(0.9, 0.9, 0.9))
    for i, z in enumerate((zb - 0.012, zb - 0.1)):
        p = jk.surf(z, HALF, 0.022); button(b, f"Button{i}", "Detail", p, jk.normal(z, HALF), r=0.009, vc=(0.15, 0.12, 0.1), bones=['spine_01', 'pelvis'])
    for sd in (1, -1):                                              # hip pocket flaps
        a = HALF + sd * 0.72; z = zP - 0.07; p = jk.surf(z, a, 0.024); n_ = jk.normal(z, a)
        k.box(f"Flap_{sd}", "Top", p, (0.13, 0.008, 0.045), axes=(nrm(np.cross(U, n_)), n_, U), bevel=0.25, bones=['pelvis', 'spine_01'], vc=(0.9, 0.9, 0.9), P=5)
    a = HALF + 0.5; z = zS - 0.09; p = jk.surf(z, a, 0.02); n_ = jk.normal(z, a); t_ = nrm(np.cross(U, n_))
    k.box("BreastWelt", "Top", p, (0.095, 0.006, 0.014), axes=(t_, n_, U), bevel=0.3, rigid='spine_03', vc=(0.85, 0.85, 0.85), P=5)
    for i, o in enumerate((-0.025, 0.0, 0.022)):                    # pocket square points
        q = p + t_ * o + U * 0.01
        if i == 2: continue
        k.loft(f"Square{i}", "Detail", [q - U * 0.012, q + U * (0.008 + 0.004 * (i == 1))], [0.016, 0.002], [0.004, 0.001], P=3, S=8, ref=t_, front=n_, rigid='spine_03', vc=(0.95, 0.95, 0.97))
    # sleeves with shirt cuffs and buttons
    for x in 'lr':
        ap = arm_path(b, x, inset=0.075, end=-0.035)
        limb(b, f"Sleeve_{x}", "Top", ap, [(0, 0.07), (0.12, 0.066), (0.55, 0.055), (1, 0.05)], n=28, S=24,
             folds=wrinkles([0.5, 0.56, 0.9], amp=0.035, width=0.03), caps=(True, False), bones=[f'clavicle_{x}', f'upperarm_{x}', f'lowerarm_{x}', f'hand_{x}'])
        wr = J[f'hand_{x}']; da = nrm(wr - J[f'lowerarm_{x}'])
        k.loft(f"ShirtCuff_{x}", "Detail", [wr - da * 0.05, wr - da * 0.015], [0.043, 0.042], [0.04, 0.039], P=2.4, S=20, ref=F, bones=[f'lowerarm_{x}', f'hand_{x}'], vc=WHITE)
        sl = limb(b, f"SleeveEnd_{x}", "Top", [wr - da * 0.06, wr - da * 0.034], [(0, 0.051), (1, 0.051)], n=2, S=24, caps=(False, False), bones=[f'lowerarm_{x}'], vc=(0.85, 0.85, 0.85))
        for j in range(3):
            q = wr - da * (0.048 + 0.012 * j); out_ = nrm(np.cross(da, U)); out_ = out_ if np.dot(out_, -F) > 0 else -out_
            button(b, f"CuffBtn_{x}{j}", "Detail", q + out_ * 0.05, out_, r=0.004, vc=(0.15, 0.12, 0.1), bones=[f'lowerarm_{x}'])
    # ---------------- slacks
    wk = [(zP + 0.07, SW * 0.82, 0.11, 0.008, 2.6), (zP - 0.02, SW * 0.86, 0.11, 0.0, 2.6), (zT - 0.04, SW * 0.84, 0.105, -0.008, 2.5), (zT - 0.1, SW * 0.52, 0.08, 0.0, 2.3)]
    VShape(b, wk).build("Seat", "Bottom", list(np.linspace(zT - 0.1, zP + 0.07, 14)), S=36, caps=(True, True), dome=(0.3, 0.1), bones=['pelvis', 'spine_01', 'thigh_l', 'thigh_r'])
    crease = lambda u, a: 1 + 0.03 * (bump(adiff(a, HALF), 0, 0.1) + bump(adiff(a, -HALF), 0, 0.1)) + 0.04 * bump(u, 0.95, 0.03) * math.sin(a * 3)
    for x in 'lr':
        sd = b.side(x); top = b.leg_top(x, 0.092, SW * 0.92)
        limb(b, f"Leg_{x}", "Bottom", [top, J[f'calf_{x}'], J[f'foot_{x}'] + U * 0.012 - F * 0.01], [(0, 0.092), (0.15, 0.085), (0.5, 0.068), (1, 0.064)], n=34, S=28,
             folds=crease, caps=(False, False), bones=['pelvis', f'thigh_{x}', f'calf_{x}', f'foot_{x}'], ref=L)
        heel, d, s_, length = dress_shoe(b, x, vc=(0.36, 0.2, 0.1), vc_sole=(0.12, 0.08, 0.05), heel_h=0.022, size=1.02)
        for j, u in enumerate((0.42, 0.5, 0.58)):                    # laces
            p = heel + d * length * u + U * (0.012 + (0.06 * (1 - u) ** 1.1 + 0.026) * 1.02 + 0.002)
            k.tube(f"DLace_{x}{j}", "Detail", [p + s_ * 0.016, p - s_ * 0.016], 0.0022, S=5, bones=[f'foot_{x}'], vc=(0.15, 0.08, 0.04))
    # ---------------- hair: short, side parted
    hl = lambda a: 0.62 + 0.22 * max(0, math.sin(a)) ** 1.3 + 0.03 * bump(abs(adiff(a, HALF)), 0.55, 0.15) - 0.24 * max(0, -math.sin(a)) ** 1.2
    th = lambda v, a: 0.008 + 0.012 * smooth((v - 0.6) / 0.3)
    hair_cap(b, hs, hl, th)
    jit = lambda s: (rnd.random() - 0.5) * 2 * s
    part = HALF - 0.62
    for i in range(8):                                               # swept over from the part
        a = part + 0.1 + i * 0.3 + jit(0.05)
        clump(b, hs, f"Sweep{i}", 0.9 + jit(0.03), a, nrm(-L * 1.0 + F * 0.25 * (i < 4) - F * 0.3 * (i >= 4) - U * 0.2), 0.11 + jit(0.015), 0.05, lift=0.013, curl=0.3, shell=0.01, thick=0.4)
    for i in range(4):                                               # short side below the part
        a = part - 0.15 - i * 0.28
        clump(b, hs, f"Side{i}", 0.86, a, nrm(-U + (L * math.cos(a) + F * math.sin(a)) * 0.2 - F * 0.2), 0.07, 0.045, lift=0.01, curl=0.3, shell=0.008, thick=0.4)
    for i in range(7):
        a = -HALF + (i - 3) * 0.4
        clump(b, hs, f"Back{i}", 0.72 + jit(0.03), a, nrm(-U + (L * math.cos(a) + F * math.sin(a)) * 0.15), 0.07, 0.05, lift=0.01, curl=0.3, shell=0.008, thick=0.4)
    for x, a in (('l', HALF - 1.2), ('r', HALF + 1.2)):              # sideburns
        clump(b, hs, f"Burn_{x}", 0.62, a, -U, 0.05, 0.016, lift=0.002, curl=0.05, shell=0.002, thick=0.4)
    return slots


# =========================================================================================================== citizen B
def citizen_b(k, seed=31):
    """Townswoman in a belted, double-breasted coat with a wide collar and a knitted scarf, trousers, heeled ankle
    boots, a shoulder bag, earrings, and a full curled bob."""
    rnd = random.Random(seed); b = Body(k); J = b.J; F, L, U = b.F, b.L, b.U
    zP, zT, zS, zN, SW = b.zP, b.zT, b.zS, b.zN, b.SW
    slots = ["Skin", "Hair", "Top", "Bottom", "Detail"]
    hs = head(b, dict(H=0.275, chin=-0.064, keys=[(v, w * 1.03, d * 1.02, f, P) for (v, w, d, f, P) in GIRL_HEAD],
                      eyes=dict(v=0.53, a=0.34, rx=0.019, ry=0.023, depth=0.01, iris=(0.25, 0.5, 0.32), lash=0.0034, flick=0.009, lid=0.22, look=(-0.05, 0.0)),
                      brows=dict(lift=0.016, th=0.0045, angle=0.05, arch=0.006, vc=(0.55, 0.55, 0.55)),
                      nose=dict(top=0.48, tip=0.41, base=0.38, out=0.016, w=0.009),
                      mouth=dict(v=0.275, w=0.17, smile=0.009, vc=(0.72, 0.1, 0.16), lip=0.9), ears=dict(v=0.5, h=0.031, w=0.019)))
    for x in 'lr':                                                   # earrings: a gold drop on each lobe
        a = 0.12 if x == 'l' else math.pi - 0.12; z = hs.z0 + hs.H * 0.37
        p = hs.surf(z, a) + hs.normal(z, a) * 0.012 - F * 0.006
        k.blob(f"Earring_{x}", "Detail", p - U * 0.012, 0.007, 0.007, 0.011, axis=U, side=F, S=10, N=8, rigid='head', vc=(0.95, 0.75, 0.3))
    neck(b, r=0.038)
    hands(b, scale=1.12)
    # ---------------- coat (to the knee, A-line), belt, collar, buttons
    kn = 0.5 * (J['calf_l'][2] + J['calf_r'][2])
    tk = torso_keys(b, (0.92, 0.92, 0.84, 0.86, 0.95, 1.0))
    tk += [(zT - 0.06, SW * 1.0, 0.12, -0.01, 2.6), (kn + 0.06, SW * 1.12, 0.14, -0.012, 2.4)]
    def cinch(z, a):
        return 1 - 0.05 * bump(z, zP + 0.07, 0.05) + 0.04 * bump(z, zS - 0.09, 0.07) * max(0, math.sin(a))
    coat = VShape(b, tk, radial=cinch)
    top_v = vneck(zN + 0.012, zS - 0.075, 0.5)
    hem = kn + 0.07
    garment(b, coat, "Coat", "Top", hem, top_v, S=56, R=24, grow=0.012, thick=0.008,
            bones=['pelvis', 'spine_01', 'spine_02', 'spine_03', 'neck_01', 'clavicle_l', 'clavicle_r', 'thigh_l', 'thigh_r'],
            flare=lambda t, a: 0.01 * math.sin(a * 6 + 1) * (1 - t) ** 2).hem = (zT + 0.04, zT - 0.2, 0.9)
    # front edge where the coat panels overlap
    edge = [coat.surf(z, HALF - 0.22, 0.02) for z in np.linspace(hem + 0.005, zS - 0.08, 20)]
    k.tube("CoatEdge", "Top", edge, 0.005, S=6, bones=['pelvis', 'spine_01', 'spine_02', 'thigh_l'], vc=(0.85, 0.85, 0.85))
    for r_, z in enumerate((zS - 0.12, zP + 0.18, zP - 0.04)):
        for sd in (1, -1):
            a = HALF + sd * 0.3 - 0.08; p = coat.surf(z, a, 0.02)
            button(b, f"CoatBtn{r_}{sd}", "Detail", p, coat.normal(z, a), r=0.011, vc=(0.25, 0.17, 0.1), bones=['spine_01', 'spine_02', 'pelvis'])
    belt = VShape(b, tk, radial=cinch)
    belt.build("Belt", "Top", list(np.linspace(zP + 0.045, zP + 0.095, 4)), S=56, caps=(False, False), grow=0.022, bones=['pelvis', 'spine_01'], vc=(0.75, 0.75, 0.75))
    p = coat.surf(zP + 0.07, HALF, 0.03); n_ = coat.normal(zP + 0.07, HALF)
    k.box("Buckle", "Detail", p, (0.06, 0.008, 0.05), axes=(L, n_, U), bevel=0.3, rigid='spine_01', vc=(0.85, 0.7, 0.35))
    k.box("BuckleIn", "Top", p + n_ * 0.003, (0.036, 0.008, 0.026), axes=(L, n_, U), bevel=0.3, rigid='spine_01', vc=(0.75, 0.75, 0.75))
    tail = [coat.surf(zP + 0.07, HALF - 0.05 - 0.05 * t, 0.032) - U * 0.12 * t ** 1.4 for t in np.linspace(0, 1, 8)]
    k.loft("BeltTail", "Top", tail, 0.024, 0.005, P=5, S=10, ref=U, front=F, bones=['pelvis', 'spine_01'], vc=(0.75, 0.75, 0.75))
    for sd in (1, -1):                                              # pocket flaps
        a = HALF + sd * 0.72; z = zP - 0.12; p = coat.surf(z, a, 0.025); n_ = coat.normal(z, a)
        k.box(f"CoatFlap_{sd}", "Top", p, (0.14, 0.01, 0.05), axes=(nrm(np.cross(U, n_)), n_, U), bevel=0.25, bones=['pelvis', f'thigh_{"l" if sd > 0 else "r"}'], vc=(0.88, 0.88, 0.88), P=5)
    for sd in (1, -1):                                              # wide collar lying over the shoulders
        a_lo = HALF + sd * 0.5; a_hi = HALF + sd * 0.02
        lapel_coat(b, coat, f"Revers_{sd}", "Top", top_v, a_lo, a_hi, [0.04, 0.05, 0.055, 0.05, 0.04, 0.026, 0.012], 0, lift=0.022, sd=sd,
                   bones=['spine_02', 'spine_03'], vc=(0.9, 0.9, 0.9))
    # ---------------- scarf: a puffy wrap and two knitted ends with tassels
    nc = b.axis_at(zN + 0.012)
    wrap = [nc + (L * math.cos(t) + F * math.sin(t)) * 0.07 + U * 0.012 * math.sin(2 * t) for t in np.linspace(0, TAU, 33)[:-1]]
    SC = (0.86, 0.36, 0.2)
    k.loft("ScarfWrap", "Detail", wrap, 0.03, 0.026, S=14, loop=True, ref=U, bones=['neck_01', 'spine_03'], vc=SC,
           radial=lambda i, a, u: 1 + 0.06 * math.sin(u * TAU * 12))
    for j, (lat, ln) in enumerate(((0.04, 0.27), (0.075, 0.22))):
        s0 = coat.on(b.axis_at(zN - 0.02) + L * lat + F * 0.3, 0.03)
        pts = [coat.on(b.axis_at(zN - 0.02 - ln * t) + L * (lat + 0.012 * t * (j * 2 - 1)) + F * 0.3, 0.03 + 0.01 * j) for t in np.linspace(0, 1, 12)]
        k.loft(f"ScarfEnd{j}", "Detail", pts, 0.03, 0.007, P=4, S=12, ref=L, front=F, bones=['spine_02', 'spine_03'], vc=tuple(c * (0.92 if j else 1) for c in SC),
               radial=lambda i, a, u: 1 + 0.03 * math.sin(u * 40))
        for m in range(5):
            q = pts[-1] + L * (-0.024 + 0.012 * m)
            k.tube(f"Tassel{j}{m}", "Detail", [q, q - U * 0.03], 0.003, S=5, bones=['spine_02'], vc=SC)
        for m in range(2):                                          # stripes knitted across each end
            q = pts[8 + m * 2]; k.loft(f"ScarfStripe{j}{m}", "Detail", [q - L * 0.031, q + L * 0.031], 0.006, 0.0078, P=4, S=8, ref=U, front=F, bones=['spine_02'], vc=(0.96, 0.9, 0.75))
    # ---------------- sleeves with turned-back cuffs
    for x in 'lr':
        ap = arm_path(b, x, inset=0.07, end=-0.035)
        limb(b, f"Sleeve_{x}", "Top", ap, [(0, 0.066), (0.12, 0.062), (0.55, 0.053), (1, 0.05)], n=28, S=24,
             folds=wrinkles([0.5, 0.55, 0.88], amp=0.04, width=0.03), caps=(True, False), bones=[f'clavicle_{x}', f'upperarm_{x}', f'lowerarm_{x}', f'hand_{x}'])
        wr = J[f'hand_{x}']; da = nrm(wr - J[f'lowerarm_{x}'])
        k.loft(f"CoatCuff_{x}", "Top", [wr - da * 0.085, wr - da * 0.035], [0.056, 0.058], [0.056, 0.058], P=2.3, S=24, ref=F, bones=[f'lowerarm_{x}'], vc=(0.85, 0.85, 0.85))
        out_ = nrm(np.cross(da, U)); out_ = out_ if np.dot(out_, -F) > 0 else -out_
        button(b, f"CuffBtn_{x}", "Detail", wr - da * 0.06 + out_ * 0.059, out_, r=0.007, vc=(0.25, 0.17, 0.1), bones=[f'lowerarm_{x}'])
    # ---------------- trousers below the coat, heeled ankle boots
    for x in 'lr':
        sd = b.side(x); kn_, an_ = J[f'calf_{x}'], J[f'foot_{x}']
        limb(b, f"Leg_{x}", "Bottom", [lerp(J[f'thigh_{x}'], kn_, 0.5), kn_, an_ + U * 0.06], [(0, 0.07), (0.4, 0.06), (1, 0.056)], n=20, S=24,
             caps=(False, False), bones=[f'thigh_{x}', f'calf_{x}', f'foot_{x}'], ref=L, folds=wrinkles([0.88, 0.95], amp=0.04, width=0.03))
        dress_shoe(b, x, vc=(0.16, 0.1, 0.08), vc_sole=(0.08, 0.06, 0.05), heel_h=0.04, size=0.95, boot=0.05)
    # ---------------- shoulder bag
    bc = coat.surf(zP - 0.05, math.pi + 0.45, 0.05); bn = nrm(coat.normal(zP - 0.05, math.pi + 0.45)); bt = nrm(np.cross(U, bn))
    k.box("Handbag", "Detail", bc, (0.2, 0.07, 0.15), axes=(bt, bn, U), bevel=0.35, P=3.0, S=20, rigid='pelvis', vc=(0.5, 0.12, 0.16), subdiv=1)
    k.tube("BagTrim", "Detail", [bc + bn * 0.036 + bt * 0.09 * math.cos(t) + U * 0.065 * math.sin(t) for t in np.linspace(0.2, math.pi - 0.2, 12)], 0.003, S=6, rigid='pelvis', vc=(0.95, 0.8, 0.4))
    top_r = b.axis_at(zS + 0.05) - L * SW * 0.45
    strap_over(b, coat, "BagStrap", "Detail", [bc + bt * 0.07 + U * 0.075, coat.surf(zP + 0.15, math.pi + 0.25, 0.03), b.axis_at(zS - 0.1) - L * SW * 0.75, top_r + U * 0.04,
               b.axis_at(zS - 0.05) - L * SW * 0.5 - F * 0.4, b.axis_at(zP + 0.15) - L * SW * 0.75 - F * 0.3, bc - bt * 0.07 + U * 0.075],
               n=44, lift=0.02, W=0.012, D=0.004, on=lambda i: 4 <= i <= 40, bones=['pelvis', 'spine_02', 'spine_03', 'clavicle_r'], vc=(0.5, 0.12, 0.16))
    # ---------------- hair: a full bob curling under at the jaw, with a side fringe
    hl = lambda a: 0.6 + 0.24 * max(0, math.sin(a)) ** 1.3 - 0.2 * max(0, -math.sin(a)) ** 1.2
    th = lambda v, a: 0.026 + 0.018 * smooth((v - 0.55) / 0.35)
    hair_cap(b, hs, hl, th)
    jit = lambda s: (rnd.random() - 0.5) * 2 * s
    for layer, (v0, n, wd, ln, cu) in enumerate(((0.9, 18, 0.075, 0.2, 0.5), (0.8, 14, 0.07, 0.14, 0.55))):
        for i in range(n):                                           # the bob: broad locks hugging the head, turning under at the jaw
            a = HALF + 1.0 + (TAU - 2.0) * (i + 0.5 * layer) / (n - 1) + jit(0.03)
            out = L * math.cos(a) + F * math.sin(a)
            clump(b, hs, f"Bob{layer}_{i}", v0 + jit(0.02), a, nrm(-U + out * 0.12), ln + jit(0.01), wd, lift=0.03, curl=cu, shell=0.03, thick=0.6)
    for i, a in enumerate(np.linspace(HALF - 0.8, HALF + 0.4, 6)):  # side fringe sweeping across the forehead
        clump(b, hs, f"Fringe{i}", 0.97 + jit(0.008), a, nrm(F * 0.3 - U * 0.75 - L * 0.95), 0.15, 0.05, lift=0.024, curl=0.35, shell=0.035, thick=0.55)
    return slots


CHARACTERS = {"StudentA": student_a, "StudentB": student_b, "CitizenA": citizen_a, "CitizenB": citizen_b}
PREVIEW = {"StudentB": {"Top": (0.16, 0.3, 0.22), "Bottom": (0.3, 0.3, 0.42), "Hair": (0.62, 0.36, 0.16), "Skin": (0.98, 0.8, 0.68)},
           "CitizenA": {"Top": (0.3, 0.33, 0.38), "Bottom": (0.27, 0.29, 0.33), "Hair": (0.35, 0.28, 0.22), "Skin": (0.92, 0.7, 0.55)},
           "CitizenB": {"Top": (0.78, 0.66, 0.45), "Bottom": (0.2, 0.2, 0.24), "Hair": (0.2, 0.12, 0.08), "Skin": (0.72, 0.5, 0.36)}}
