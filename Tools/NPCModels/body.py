"""Shared character parts in the game's cartoon style: head and face, neck, hands, hair, sneakers and shoes,
vertical garment shapes (torso, skirt, coat) and limb sleeves. Everything is placed from the skeleton joints."""
import math
import numpy as np
from kit import nrm, lerp, keyed, se, bez, chain, smooth

TAU = 2 * math.pi
HALF = math.pi / 2


def bump(x, c, w):
    return math.exp(-((x - c) / w) ** 2)


def adiff(a, b):
    d = (a - b) % TAU
    return d - TAU if d > math.pi else d


def segments(J, F, U):
    S = {}
    def put(a, b):
        if a in J and b in J: S[a] = (J[a], J[b])
    put('pelvis', 'spine_01'); put('spine_01', 'spine_02'); put('spine_02', 'spine_03'); put('spine_03', 'neck_01'); put('neck_01', 'head')
    S['head'] = (J['head'], J['head'] + U * 0.2)
    for x in 'lr':
        put(f'clavicle_{x}', f'upperarm_{x}'); put(f'upperarm_{x}', f'lowerarm_{x}'); put(f'lowerarm_{x}', f'hand_{x}')
        mids = [f'{f}_01_{x}' for f in ('middle', 'ring', 'index') if f'{f}_01_{x}' in J]
        if mids: S[f'hand_{x}'] = (J[f'hand_{x}'], J[mids[0]])
        for f in ('thumb', 'index', 'middle', 'ring', 'pinky'):
            put(f'{f}_01_{x}', f'{f}_02_{x}'); put(f'{f}_02_{x}', f'{f}_03_{x}')
            a, b = f'{f}_02_{x}', f'{f}_03_{x}'
            if a in J and b in J: S[b] = (J[b], J[b] + (J[b] - J[a]) * 0.9)
        put(f'thigh_{x}', f'calf_{x}'); put(f'calf_{x}', f'foot_{x}'); put(f'foot_{x}', f'ball_{x}')
        if f'ball_{x}' in J: S[f'ball_{x}'] = (J[f'ball_{x}'], J[f'ball_{x}'] + F * 0.07)
    return S


class Body:
    """measurements taken from the skeleton"""
    def __init__(self, kit):
        self.k = k = kit; J = k.J; self.J = J
        self.F, self.L, self.U = k.F, k.L, k.U
        z = lambda n: float(J[n][2])
        self.zN, self.zP = z('neck_01'), z('pelvis')
        self.zS = 0.5 * (z('upperarm_l') + z('upperarm_r'))
        self.zT = 0.5 * (z('thigh_l') + z('thigh_r'))
        self.zH = z('head')
        self.SW = abs(np.dot(J['upperarm_l'] - J['upperarm_r'], self.L)) / 2
        self.HW = abs(np.dot(J['thigh_l'] - J['thigh_r'], self.L)) / 2
        sp = [J[n] for n in ('pelvis', 'spine_01', 'spine_02', 'spine_03', 'neck_01', 'head')]
        self.spine = sorted(sp, key=lambda p: p[2])

    def axis_at(self, z):
        """point on the spine line at height z (x, y interpolated between the joints)"""
        P = self.spine
        if z <= P[0][2]: return np.array([P[0][0], P[0][1], z])
        if z >= P[-1][2]: return np.array([P[-1][0], P[-1][1], z])
        for a, b in zip(P, P[1:]):
            if a[2] <= z <= b[2]:
                u = (z - a[2]) / max(1e-9, b[2] - a[2]); p = lerp(a, b, u); p[2] = z; return p

    def leg_top(self, x, r, hip, up=0.02):
        """where a leg tube of radius r starts, moved inward so it stays inside clothes of half width hip"""
        sd = 1.0 if x == 'l' else -1.0; out = abs(np.dot(self.J[f'thigh_{x}'] - self.axis_at(self.zT), self.L))
        return self.J[f'thigh_{x}'] + self.U * up - self.L * sd * max(0.0, out + r - hip)

    def side(self, x):
        return 1.0 if x == 'l' else -1.0


class VShape:
    """a vertical shape made of horizontal superellipse rings: keys [(z, w, d, fwd, P)], radial(z, a) -> scale.
    Angle a: 0 = character's left, pi/2 = front, pi = right, 3pi/2 = back."""
    def __init__(self, body, keys, center=None, radial=None):
        self.b, self.keys, self.radial = body, keys, radial
        self.center = center or body.axis_at

    def surf(self, z, a, grow=0.0):
        w, d, fwd, P = keyed(self.keys, z)
        c = self.center(z) + self.b.F * fwd
        cx, sy = se(a, P); k = self.radial(z, a) if self.radial else 1.0
        return c + self.b.L * cx * (w * k + grow) + self.b.F * sy * (d * k + grow)

    def normal(self, z, a):
        e = 1e-3
        pa = self.surf(z, a + e) - self.surf(z, a - e); pz = self.surf(z + e, a) - self.surf(z - e, a)
        n = nrm(np.cross(pa, pz)); c = self.center(z)
        p = self.surf(z, a)
        q = p - c; q[2] = 0
        return n if np.dot(n, q) >= 0 else -n

    def angle_of(self, p):
        """angle a whose surface point lies in the direction of p (from the axis at p's height)"""
        c = self.center(p[2]); q = p - c; A = np.linspace(-math.pi, math.pi, 181)      # looked up, so boxy shapes stay smooth
        P = np.array([self.surf(p[2], a) - c for a in A]); th = np.unwrap(np.arctan2(P @ self.b.F, P @ self.b.L))
        t = math.atan2(np.dot(q, self.b.F), np.dot(q, self.b.L))
        while t < th[0]: t += TAU
        while t > th[-1]: t -= TAU
        return float(np.interp(t, th, A))

    def on(self, p, lift=0.0):
        """project a point (by height and direction) onto this shape's surface, plus lift along the normal"""
        a = self.angle_of(p)
        return self.surf(p[2], a) + self.normal(p[2], a) * lift

    def build(self, name, mat, zs, S=32, caps=(True, True), dome=(0.3, 0.3), grow=0.0, **kw):
        R = [[self.surf(z, TAU * j / S, grow) for j in range(S)] for z in zs]
        return self.b.k.rings(name, mat, R, caps=caps, dome=dome, **kw)


# ------------------------------------------------------------------------------------------------------- head
def head(b, spec):
    """cartoon head built round the head joint. spec keys: keys [(v, w, d, fwd, P)] with v in 0..1 chin->crown, H (height),
    chin (z of the chin below the head joint), skin vc, eyes/brows/nose/mouth/ears dicts. Returns the head VShape."""
    k = b.k; J = b.J; H = spec['H']; z0 = J['head'][2] + spec['chin']
    org = J['head'] + b.F * spec.get('fwd', 0.0)
    keys = [(z0 + H * v, w, d, f, P) for (v, w, d, f, P) in spec['keys']]
    sq = spec.get('jaw_square', 0.0)

    def radial(z, a):
        v = (z - z0) / H; s = math.sin(a); r = 1.0
        if s < 0: r *= 1 + spec.get('back', 0.05) * (-s) ** 1.5 * bump(v, 0.66, 0.3)          # round back of the skull
        if s > 0: r *= 1 - spec.get('flat', 0.06) * s ** 6 * bump(v, 0.6, 0.22)               # a flatter face
        r *= 1 + 0.035 * bump(adiff(a, HALF + 0.85), 0, 0.3) * bump(v, 0.47, 0.08)           # cheekbones
        r *= 1 + 0.035 * bump(adiff(a, HALF - 0.85), 0, 0.3) * bump(v, 0.47, 0.08)
        r *= 1 + spec.get('brow_ridge', 0.025) * s ** 4 * bump(v, 0.68, 0.05) * (s > 0)
        if sq: r *= 1 + sq * bump(abs(math.cos(a)), 0.75, 0.2) * bump(v, 0.2, 0.1)          # jaw corners
        return r

    hs = VShape(b, keys, center=lambda z: np.array([org[0], org[1], z]), radial=radial)
    hs.z0, hs.H = z0, H
    zs = [z0 + H * v for v in np.concatenate([[0.0, 0.015, 0.04], np.linspace(0.07, 0.95, 30), [0.975, 0.99]])]
    skin = spec.get('skin_vc', (1, 1, 1))
    hs.build("Head", "Skin", zs, S=36, caps=(True, True), dome=(0.5, 0.6), rigid='head', vc=skin)
    V = lambda v: z0 + H * v

    # ---- ears
    e = spec.get('ears', {})
    for x in 'lr':
        a = 0.0 if x == 'l' else math.pi
        a += (-1 if x == 'l' else 1) * e.get('back', 0.12)
        zc = V(e.get('v', 0.5)); c = hs.surf(zc, a); n = hs.normal(zc, a)
        side = nrm(np.cross(n, b.U)); up = b.U
        rz, rx = e.get('h', 0.034), e.get('w', 0.021)
        tilt = e.get('tilt', 0.15) * (1 if x == 'l' else -1)
        upt = nrm(up * math.cos(tilt) + side * math.sin(tilt))
        ctr = c + n * 0.006 - b.F * 0.004
        k.blob(f"Ear_{x}", "Skin", ctr, rx, 0.009, rz, axis=upt, side=nrm(np.cross(upt, n)), S=14, N=10, rigid='head', vc=skin)
        # rim of the ear (helix): a curled tube from the top front, round the back, down to the lobe
        bk = -b.F; rim = [ctr + bk * math.cos(ph) * rx * 0.8 + upt * math.sin(ph) * rz * 0.9 + n * 0.006 for ph in np.linspace(1.9, -1.7, 12)]
        k.tube(f"EarRim_{x}", "Skin", rim, [0.0042 * (0.7 + 0.3 * math.sin(math.pi * t)) for t in np.linspace(0, 1, 12)], S=8, rigid='head', vc=skin)
        k.blob(f"EarIn_{x}", "Skin", ctr + n * 0.004 - b.F * 0.002 - upt * 0.004, rx * 0.45, 0.005, rz * 0.5, axis=upt, side=nrm(np.cross(upt, n)), S=10, N=8, rigid='head', vc=tuple(c_ * 0.8 for c_ in skin))

    # ---- nose
    ns = spec.get('nose', {})
    top, tipv, base = V(ns.get('top', 0.53)), V(ns.get('tip', 0.41)), V(ns.get('base', 0.37))
    out = ns.get('out', 0.024)
    p0 = hs.surf(top, HALF) - hs.normal(top, HALF) * 0.004
    p1 = hs.surf((top + tipv) / 2, HALF) + hs.normal((top + tipv) / 2, HALF) * out * 0.55
    p2 = hs.surf(tipv, HALF) + hs.normal(tipv, HALF) * out
    p3 = hs.surf(base, HALF) + hs.normal(base, HALF) * 0.004
    path = bez([p0, p1, p2, p3], 10)
    nw = ns.get('w', 0.011)
    k.loft("Nose", "Skin", path, [nw * 0.45, nw * 0.55, nw * 0.7, nw * 0.85, nw, nw * 1.1, nw * 1.15, nw * 1.1, nw * 0.9, nw * 0.6],
           [0.006, 0.007, 0.008, 0.009, 0.01, 0.011, 0.012, 0.011, 0.009, 0.006], P=2.2, S=14, ref=b.L, front=b.F, rigid='head', subdiv=1, vc=skin)

    # ---- eyes
    ey = spec['eyes']
    iris = ey.get('iris', (0.25, 0.45, 0.85))
    for x in 'lr':
        a = HALF + (ey['a'] if x == 'l' else -ey['a'])
        zc = V(ey['v']); c = hs.surf(zc, a); n = nrm(hs.normal(zc, a) * 0.6 + b.F * 0.4)
        side = nrm(np.cross(b.U, n))
        if np.dot(side, b.L) * np.dot(c - org, b.L) < 0: side = -side    # points away from the nose
        rot = ey.get('tilt', 0.0) * (1 if x == 'l' else -1)
        up = nrm(np.cross(n, side)) if np.dot(np.cross(n, side), b.U) > 0 else -nrm(np.cross(n, side))
        side, up = nrm(side * math.cos(rot) + up * math.sin(rot)), nrm(up * math.cos(rot) - side * math.sin(rot))
        rx, ry, dp = ey['rx'], ey['ry'], ey.get('depth', 0.011)
        ctr = c - n * dp * 0.25
        k.blob(f"Eye_{x}", "Detail", ctr, rx, ry, dp, axis=n, side=side, S=20, N=10, rigid='head', vc=(0.95, 0.95, 0.93))
        look = ey.get('look', (0.0, 0.0))
        ic = ctr + side * (look[0] * rx - 0.0 * rx) + up * look[1] * ry + n * dp * 0.74
        ir, ih = ey.get('iris_r', 0.55), ey.get('iris_h', 0.6)
        k.blob(f"Iris_{x}", "Detail", ic, rx * ir, ry * ih, 0.0042, axis=n, side=side, S=16, N=8, rigid='head', vc=iris)
        k.blob(f"Pupil_{x}", "Detail", ic + n * 0.0022, rx * ir * 0.5, ry * ih * 0.55, 0.003, axis=n, side=side, S=12, N=6, rigid='head', vc=(0.02, 0.02, 0.03))
        k.blob(f"Glint_{x}", "Detail", ic + n * 0.0045 + up * ry * ih * 0.32 + side * rx * ir * 0.3, 0.0028, 0.0028, 0.0018, axis=n, side=side, S=8, N=5, rigid='head', vc=(1, 1, 1))
        # upper lash line: a thick dark stroke round the top of the eye, flicked at the outer corner
        lash = []
        for t in np.linspace(0.02, math.pi - 0.55, 14):
            q = ctr + side * math.cos(t) * rx * 1.02 + up * math.sin(t) * ry * 1.03 + n * dp * 0.25
            lash.append(q)
        th = ey.get('lash', 0.0032)
        k.tube(f"Lash_{x}", "Detail", lash, [th * (0.35 + 0.85 * math.sin(math.pi * (0.5 + 0.5 * (1 - u)) ** 1.0) ** 0.7) * (1 - 0.65 * u ** 2) for u in np.linspace(0, 1, 14)],
               S=8, rigid='head', vc=(0.03, 0.03, 0.04), P=2.6)
        hs.eyes = getattr(hs, 'eyes', {}); hs.eyes[x] = (ctr, side, up, n, rx, ry)
        if ey.get('flick', 0):
            f0 = lash[0]; fdir = nrm(side * 1.0 + up * 0.6)
            k.tube(f"Flick_{x}", "Detail", bez([f0, f0 + fdir * 0.008 + n * 0.002, f0 + fdir * ey['flick'] + up * 0.004], 6),
                   list(np.linspace(th * 1.1, th * 0.3, 6)), S=6, rigid='head', vc=(0.03, 0.03, 0.04))
        if ey.get('lid', 0):                          # heavy upper lid (skin) covering the top of the eye
            lid = ey['lid']
            k.blob(f"Lid_{x}", "Skin", ctr + up * ry * (1.0 - lid) * 0.9 + n * dp * 0.1, rx * 1.06, ry * lid * 1.0, dp * 1.08, axis=n, side=side, S=18, N=8, rigid='head', vc=skin)
        if ey.get('lower', 0):                        # a soft lower line
            low = [ctr + side * math.cos(t) * rx * 0.95 + up * math.sin(t) * ry * 1.02 + n * dp * 0.3 for t in np.linspace(math.pi + 0.5, TAU - 0.4, 8)]
            k.tube(f"Lower_{x}", "Detail", low, [0.0014] * 8, S=6, rigid='head', vc=(0.25, 0.15, 0.12))
        # brow
        br = spec.get('brows', {})
        bz = br.get('lift', 0.016); bw = br.get('w', 1.15); ang = br.get('angle', 0.0)
        pts = []
        for u in np.linspace(-1, 1, 10):
            q = ctr + side * u * rx * bw + up * (ry + bz + ang * u * rx + br.get('arch', 0.004) * (1 - u * u))
            pts.append(hs.on(q, lift=br.get('raise', 0.004)))
        th = br.get('th', 0.0055)
        k.loft(f"Brow_{x}", br.get('mat', 'Hair'), pts, [th * (1.1 - 0.4 * max(0, u)) for u in np.linspace(-1, 1, 10)],
               [th * 0.55] * 10, P=2.6, S=10, ref=up, front=n, rigid='head', vc=br.get('vc', (0.55, 0.55, 0.55)))

    # ---- mouth: a dark line with a small lower-lip shape
    m = spec.get('mouth', {})
    mz = V(m.get('v', 0.27)); wa = m.get('w', 0.2); smile = m.get('smile', 0.012)
    line = []
    for u in np.linspace(-1, 1, 12):
        a = HALF + u * wa; z = mz + smile * u * u - m.get('tilt', 0.0) * u
        line.append(hs.surf(z, a) + hs.normal(z, a) * 0.0018)
    k.tube("Mouth", "Detail", line, [0.0028 * (0.6 + 0.4 * math.sin(math.pi * (u + 1) / 2)) for u in np.linspace(-1, 1, 12)], S=8, rigid='head', vc=m.get('vc', (0.22, 0.06, 0.07)))
    lip = []
    for u in np.linspace(-0.55, 0.55, 8):
        a = HALF + u * wa; z = mz - 0.011 + smile * u * u * 0.4
        lip.append(hs.surf(z, a) + hs.normal(z, a) * 0.001)
    if m.get('lip', 1.0) > 0:
        lp = m.get('lip', 1.0)
        k.tube("Lip", "Skin", lip, [(0.0028 * math.sin(math.pi * (0.1 + 0.8 * t)) + 0.0012) * lp for t in np.linspace(0, 1, 8)], S=8, rigid='head', vc=tuple(c * 0.94 for c in skin))
    return hs


def neck(b, r=0.042, skin=(1, 1, 1)):
    J = b.J; a = lerp(J['spine_03'], J['neck_01'], 0.5); c = J['head'] + b.U * 0.03
    pts = chain([a, J['neck_01'], J['head'], c], 8)
    b.k.loft("Neck", "Skin", pts, [r * 1.15, r * 1.05, r, r, r, r, r * 1.02, r * 1.05], [r * 1.05, r, r * 0.95, r * 0.95, r * 0.95, r * 0.95, r, r],
             P=2.1, S=20, bones=['spine_03', 'neck_01', 'head'], vc=skin)


# ------------------------------------------------------------------------------------------------------- hands
def hands(b, skin=(1, 1, 1), scale=1.2, mat="Skin"):
    """cartoon four-fingered hands: palm, three fingers and a thumb on the finger bones"""
    k = b.k; J = b.J
    for x in 'lr':
        fingers = [f for f in ('index', 'middle', 'ring', 'pinky') if f'{f}_01_{x}' in J][:3]
        wr = J[f'hand_{x}']; kn = np.mean([J[f'{f}_01_{x}'] for f in fingers], axis=0)
        d = nrm(kn - wr); across = nrm(J[f'{fingers[0]}_01_{x}'] - J[f'{fingers[-1]}_01_{x}'])
        across = nrm(across - d * np.dot(across, d)); pn = nrm(np.cross(d, across))
        L = np.linalg.norm(kn - wr)
        C = [wr + d * L * t for t in np.linspace(-0.15, 1.08, 9)]
        W = [0.026, 0.03, 0.034, 0.037, 0.039, 0.04, 0.04, 0.038, 0.032]; Dd = [0.018, 0.019, 0.019, 0.018, 0.017, 0.016, 0.015, 0.014, 0.012]
        k.loft(f"Palm_{x}", mat, C, [w * scale for w in W], [q * scale for q in Dd], P=2.8, S=18, ref=across, front=pn,
               bones=[f'lowerarm_{x}', f'hand_{x}'] + [f'{f}_01_{x}' for f in fingers], vc=skin, wpower=6)
        spread = [0.012, 0.0, -0.012]
        for i, f in enumerate(fingers):
            base = J[f'{f}_01_{x}']
            pts = [base - d * 0.012]
            for kk in ('02', '03'):
                nm = f'{f}_{kk}_{x}'
                if nm in J: pts.append(J[nm])
            last = pts[-1]; prev = pts[-2]
            pts.append(last + nrm(last - prev) * 0.026 * scale)
            # cartoon fingers are a little fatter and spread from the middle
            pts = [p + across * spread[i] * (j / max(1, len(pts) - 1)) * 0.4 for j, p in enumerate(pts)]
            path = chain(pts, 10)
            r = 0.0098 * scale
            k.loft(f"Finger_{f}_{x}", mat, path, [r * (1.0 - 0.12 * t) for t in np.linspace(0, 1, 10)], [r * 0.9 * (1.0 - 0.12 * t) for t in np.linspace(0, 1, 10)],
                   P=2.1, S=12, ref=across, front=pn, dome=(0.3, 0.9), bones=[f'hand_{x}', f'{f}_01_{x}', f'{f}_02_{x}', f'{f}_03_{x}'], vc=skin, wpower=6)
        if f'thumb_01_{x}' in J:
            pts = [J[f'thumb_01_{x}']] + [J[f'thumb_{kk}_{x}'] for kk in ('02', '03') if f'thumb_{kk}_{x}' in J]
            pts.append(pts[-1] + nrm(pts[-1] - pts[-2]) * 0.024 * scale)
            path = chain(pts, 10); r = 0.0105 * scale
            k.loft(f"Thumb_{x}", mat, path, [r * (1.1 - 0.2 * t) for t in np.linspace(0, 1, 10)], [r * 0.92 * (1.1 - 0.2 * t) for t in np.linspace(0, 1, 10)],
                   P=2.1, S=12, ref=pn, dome=(0.3, 0.9), bones=[f'hand_{x}', f'thumb_01_{x}', f'thumb_02_{x}', f'thumb_03_{x}'], vc=skin, wpower=6)


# ------------------------------------------------------------------------------------------------------- limbs
def limb(b, name, mat, pts, radii, n=26, S=22, P=2.2, folds=None, caps=(False, True), bones=None, vc=(1, 1, 1), ref=None, dradii=None):
    """a sleeve or trouser leg along a joint chain; radii keyed along the length [(u, r)], folds(u, a) extra scale"""
    path = chain(pts, n); us = np.linspace(0, 1, n)
    R = [keyed(radii, u)[0] for u in us]
    Dd = [keyed(dradii, u)[0] for u in us] if dradii else R
    rad = (lambda i, a, u: folds(u, a)) if folds else None
    return b.k.loft(name, mat, path, R, Dd, P=P, S=S, ref=ref if ref is not None else b.F, radial=rad, caps=caps, dome=(0.3, 0.3), bones=bones, vc=vc)


def wrinkles(centers, amp=0.04, width=0.05, freq=3.0, phase=0.0):
    """folds bunched at given lengths along a limb"""
    def f(u, a):
        r = 1.0
        for c in centers: r += amp * bump(u, c, width) * math.sin(a * freq + phase + c * 17)
        return r
    return f


# ------------------------------------------------------------------------------------------------------- feet
def foot_frame(b, x):
    J = b.J; an, ba = J[f'foot_{x}'], J[f'ball_{x}']
    d = ba - an; d[2] = 0; d = nrm(d); s = nrm(np.cross(b.U, d))
    if np.dot(s, b.L) * (1 if x == 'l' else -1) < 0: s = -s           # s points outward
    return an, ba, d, s


def sneaker(b, x, high=False, body='Detail', vc_upper=(0.85, 0.2, 0.2), vc_sole=(0.95, 0.95, 0.93), vc_lace=(0.95, 0.95, 0.95),
            vc_accent=(0.1, 0.1, 0.12), size=1.0):
    k = b.k; an, ba, d, s = foot_frame(b, x)
    floor = 0.0
    heel = np.array([an[0], an[1], floor]) - d * 0.075 * size
    length = (np.dot(ba - heel, d) + 0.115) * size
    n = 18; us = np.linspace(0, 1, n)
    def width(u): return (0.043 + 0.012 * math.sin(math.pi * min(1, u / 0.78)) - 0.02 * max(0, u - 0.8) / 0.2) * size
    side_bias = lambda u: s * (0.006 * math.sin(math.pi * u))                # the outer side bulges a little
    # sole: thick rubber slab with a toe bumper rising at the front
    C = [heel + d * length * u + b.U * (0.016 + 0.008 * max(0, u - 0.82) / 0.18) + side_bias(u) for u in us]
    k.loft(f"Sole_{x}", body, C, [width(u) + 0.005 for u in us], [0.017 + 0.004 * max(0, u - 0.82) / 0.18 for u in us], P=3.4, S=24, ref=s, front=b.U, dome=(0.5, 0.6),
           bones=[f'foot_{x}', f'ball_{x}'], vc=vc_sole, wpower=5)
    # upper: sits down inside the sole so no gap shows along the sides
    def h(u): return (0.07 * (1 - u) ** 0.9 + 0.046) * size
    C = [heel + d * (length * (0.015 + 0.955 * u)) + b.U * (0.018 + h(u) * 0.5) + side_bias(u) for u in us]
    up = k.loft(f"Upper_{x}", body, C, [width(u) - 0.001 for u in us], [h(u) * 0.5 + 0.01 for u in us], P=2.6, S=24, ref=s, front=b.U, dome=(0.45, 0.45),
                bones=[f'foot_{x}', f'ball_{x}'], vc=vc_upper, wpower=5)
    h0 = h; h = lambda u: h0(u) + 0.002
    # toe cap (rubber) over the front of the upper
    tu = np.linspace(0.78, 1.0, 6)
    C = [heel + d * (length * (0.015 + 0.955 * u)) + b.U * (0.016 + h(u) * 0.5 * 0.8) + side_bias(u) for u in tu]
    k.loft(f"ToeCap_{x}", body, C, [width(u) + 0.0015 for u in tu], [h(u) * 0.5 * 0.8 + 0.01 for u in tu], P=2.6, S=24, ref=s, front=b.U, dome=(0.0, 0.45), caps=(False, True),
           bones=[f'ball_{x}'], rigid=f'ball_{x}', vc=vc_sole)
    # side stripe (an original swoosh-free wave)
    for sd in (1, -1):
        pts = []
        for u in np.linspace(0.12, 0.62, 9):
            i = u * (n - 1); hh = h(u)
            p = heel + d * length * (0.015 + 0.955 * u) + b.U * (0.02 + hh * (0.4 + 0.2 * math.sin(math.pi * (u - 0.12) / 0.5))) + side_bias(u)
            p = p + s * sd * (width(u) - 0.0005)
            pts.append(p)
        k.loft(f"Stripe_{x}{sd}", body, pts, [0.0075] * 9, [0.0016] * 9, P=4, S=8, ref=b.U, front=s * sd, bones=[f'foot_{x}', f'ball_{x}'], vc=vc_accent)
    # laces: bars across the instep with small loops on top
    for j, u in enumerate(np.linspace(0.36, 0.62, 5)):
        hh = h(u); p = heel + d * length * (0.015 + 0.955 * u) + b.U * (0.018 + hh + 0.008) + side_bias(u)
        a1 = p + s * width(u) * 0.45 - b.U * 0.004; a2 = p - s * width(u) * 0.45 - b.U * 0.004
        k.tube(f"Lace_{x}{j}", body, bez([a1, p + b.U * 0.006, a2], 6), [0.0032] * 6, S=6, bones=[f'foot_{x}', f'ball_{x}'], vc=vc_lace)
    # bow on top
    p = heel + d * length * 0.36 + b.U * (0.018 + h(0.36) + 0.014)
    for sd in (1, -1):
        k.tube(f"Bow_{x}{sd}", body, bez([p, p + s * sd * 0.02 + d * 0.012 + b.U * 0.008, p + s * sd * 0.012 - d * 0.01 + b.U * 0.004, p], 8), [0.0028] * 8, S=6, bones=[f'foot_{x}'], vc=vc_lace)
    # tongue
    tb = heel + d * length * 0.34 + b.U * (0.018 + h(0.34) + 0.006)
    tt = heel + d * length * 0.22 + b.U * (0.018 + h(0.0) + (0.07 if high else 0.025) * size)
    k.loft(f"Tongue_{x}", body, bez([tb, lerp(tb, tt, 0.5) + d * 0.012, tt + d * 0.01], 6), [0.024, 0.025, 0.025, 0.024, 0.022, 0.018], [0.006] * 6, P=3, S=12, ref=s,
           front=d, bones=[f'calf_{x}', f'foot_{x}'], vc=vc_upper)
    # collar / high-top shaft round the ankle
    top = (0.16 if high else 0.085) * size
    zs = np.linspace(0.04, top, 7)
    C = [heel + d * 0.07 * size + b.U * z for z in zs]
    k.loft(f"Collar_{x}", body, C, [0.045 * size + 0.004 * (i == 6)] * 7, [0.056 * size + 0.004 * (i == 6) for i in range(7)], P=2.3, S=22, ref=s, front=d, caps=(False, False),
           bones=[f'calf_{x}', f'foot_{x}'], vc=vc_upper, wpower=5)
    k.loft(f"CollarPad_{x}", body, [heel + d * 0.07 * size + b.U * (top - 0.004), heel + d * 0.07 * size + b.U * (top + 0.006)], [0.05 * size] * 2, [0.06 * size] * 2,
           P=2.3, S=22, ref=s, front=d, bones=[f'calf_{x}', f'foot_{x}'], vc=vc_sole if high else vc_upper)
    return heel, d, s, length


def dress_shoe(b, x, vc=(0.12, 0.07, 0.04), vc_sole=(0.06, 0.05, 0.05), heel_h=0.025, size=1.0, pointed=0.0, boot=0.0):
    k = b.k; an, ba, d, s = foot_frame(b, x)
    heel = np.array([an[0], an[1], 0.0]) - d * 0.065 * size
    length = (np.dot(ba - heel, d) + 0.1) * size + pointed
    n = 18; us = np.linspace(0, 1, n)
    def width(u): return (0.038 + 0.011 * math.sin(math.pi * min(1, u / 0.75)) - 0.022 * max(0, u - 0.78) / 0.22 * (1 + pointed * 8)) * size
    def h(u): return (0.06 * (1 - u) ** 1.1 + 0.026) * size
    C = [heel + d * length * u + b.U * 0.007 for u in us]
    k.loft(f"Sole_{x}", "Detail", C, [width(u) + 0.003 for u in us], [0.007] * n, P=4, S=22, ref=s, front=b.U, dome=(0.3, 0.3), bones=[f'foot_{x}', f'ball_{x}'], vc=vc_sole, wpower=5)
    k.box(f"Heel_{x}", "Detail", heel + d * 0.035 + b.U * (heel_h / 2 + 0.004), (0.06 * size, 0.055, heel_h), axes=(s, d, b.U), bevel=0.15, rigid=f'foot_{x}', vc=vc_sole)
    C = [heel + d * length * (0.01 + 0.97 * u) + b.U * (0.012 + h(u) * 0.5) for u in us]
    k.loft(f"Shoe_{x}", "Detail", C, [width(u) - 0.0005 for u in us], [h(u) * 0.5 for u in us], P=2.6, S=24, ref=s, front=b.U, dome=(0.4, 0.3),
           bones=[f'foot_{x}', f'ball_{x}'], vc=vc, wpower=5)
    zs = np.linspace(0.03, 0.075 * size + boot, 6)
    k.loft(f"ShoeTop_{x}", "Detail", [heel + d * 0.065 * size + b.U * z for z in zs], [0.041 * size] * 6, [0.05 * size] * 6, P=2.3, S=22, ref=s, front=d, caps=(False, False),
           bones=[f'calf_{x}', f'foot_{x}'], vc=vc, wpower=5)
    k.loft(f"ShoeRim_{x}", "Detail", [heel + d * 0.065 * size + b.U * (0.072 * size + boot), heel + d * 0.065 * size + b.U * (0.08 * size + boot)], [0.044 * size] * 2, [0.053 * size] * 2,
           P=2.3, S=22, ref=s, front=d, bones=[f'calf_{x}', f'foot_{x}'], vc=tuple(c * 0.7 for c in vc))
    return heel, d, s, length


# ------------------------------------------------------------------------------------------------------- hair
def hair_cap(b, hs, hairline, thick, vtop=0.985, S=40, R=10, mat="Hair", vc=(1, 1, 1)):
    """a shell over the scalp from the hairline (v at angle a) to the crown"""
    z0, H = hs.z0, hs.H; rings = []
    for i in range(R + 1):
        ring = []
        for j in range(S):
            a = TAU * j / S; v0 = hairline(a); v = v0 + (vtop - v0) * (i / R) ** 0.8
            z = z0 + H * v; t = thick(v, a) * (0.15 if i == 0 else 1.0) - (0.004 if i == 0 else 0.0)
            ring.append(hs.surf(z, a) + hs.normal(z, a) * t)
        rings.append(ring)
    return b.k.rings("HairCap", mat, rings, caps=(False, True), dome=(0.0, 0.35), rigid='head', vc=vc, subdiv=1)


def clump(b, hs, name, v, a, flow, length, width, lift=0.01, curl=0.0, thick=0.5, root_in=0.012, mat="Hair", vc=(1, 1, 1), twist=0.0, n=10, shell=0.0, bones=None, rigid='head'):
    """a tapered lock of hair from the scalp point (v, a): flow is the direction it travels (unit-ish), curl bends it toward -normal"""
    z = hs.z0 + hs.H * v; r = hs.surf(z, a); nr = hs.normal(z, a)
    f = nrm(np.asarray(flow, float)); r = r + nr * shell
    p0 = r - nr * root_in; p1 = r + nr * lift + f * length * 0.35; p2 = r + nr * lift * 0.6 + f * length * 0.75 - nr * curl * length * 0.5
    p3 = r + f * length - nr * curl * length + nr * lift * 0.2
    pts = bez([p0, p1, p2, p3], n)
    us = np.linspace(0, 1, n)
    W = [width * (0.75 + 0.5 * math.sin(math.pi * min(1, u * 1.6)) * 0.5) * (1 - u) ** 0.9 + 0.0012 for u in us]
    side = nrm(np.cross(f, nr))
    return b.k.loft(name, mat, pts, W, [w * thick for w in W], P=2.2, S=10, ref=side, front=nr, dome=(0.3, 0.6), rigid=rigid, bones=bones, vc=vc,
                    twist=twist if twist else None)


def ribbon(b, name, mat, pts, normals, W, D, P=4.0, S=12, bones=None, rigid=None, vc=(1, 1, 1), caps=(True, True)):
    """a flat strap lying on a surface: width W across the path, thickness D along the given normals"""
    pts = [np.asarray(p, float) for p in pts]; N = len(pts)
    W = W if hasattr(W, '__len__') else [W] * N; D = D if hasattr(D, '__len__') else [D] * N
    R = []
    for i in range(N):
        t = nrm(pts[min(i + 1, N - 1)] - pts[max(i - 1, 0)]); n = nrm(normals[i] - t * np.dot(normals[i], t)); sd = nrm(np.cross(t, n))
        R.append([pts[i] + sd * se(TAU * j / S, P)[0] * W[i] + n * se(TAU * j / S, P)[1] * D[i] for j in range(S)])
    return b.k.rings(name, mat, R, caps=caps, dome=(0.2, 0.2), bones=bones, rigid=rigid, vc=vc)


def garment(b, vs, name, mat, zbot, ztop, S=48, R=14, grow=0.0, thick=0.006, bones=None, vc=(1, 1, 1), rigid=None, sharp=False, subdiv=0, flare=None):
    """a cloth shell over the VShape vs between zbot(a) and ztop(a) (numbers or functions of the angle), with a turned
    edge (an inner surface thick inside) so both edges read as cloth with thickness. flare(t, a): extra growth with
    t = 0 at the bottom, 1 at the top."""
    zb = zbot if callable(zbot) else (lambda a, z=zbot: z)
    zt = ztop if callable(ztop) else (lambda a, z=ztop: z)
    def ring(t, g):
        out = []
        for j in range(S):
            a = TAU * j / S; z = zb(a) + (zt(a) - zb(a)) * t
            out.append(vs.surf(z, a, g + (flare(t, a) if flare else 0.0)))
        return out
    ts = [i / R for i in range(R + 1)]
    outer = [ring(t, grow) for t in ts]
    inner = [ring(t, grow - thick) for t in ts[::-1]]
    lip_top = ring(1.0, grow - thick * 0.5); lip_bot = ring(0.0, grow - thick * 0.5)
    up = lambda r, dz: [p + b.U * dz for p in r]
    Rr = outer + [up(lip_top, 0.0015)] + inner + [up(lip_bot, -0.0015)]
    return b.k.rings(name, mat, Rr, loop=True, bones=bones, vc=vc, rigid=rigid, sharp=sharp, subdiv=subdiv)


def vneck(zhigh, zlow, width, center=HALF):
    """top edge for garment(): high all round, dropping in a V to zlow at the front (width = half angle)"""
    return lambda a: zhigh - (zhigh - zlow) * max(0.0, 1 - abs(adiff(a, center)) / width) ** 1.15


def button(b, name, mat, p, n, r=0.008, vc=(0.9, 0.9, 0.85), bones=None, rigid=None):
    side = nrm(np.cross(n, b.U)) if abs(np.dot(n, b.U)) < 0.9 else b.L
    return b.k.blob(name, mat, p + n * 0.002, r, r, r * 0.35, axis=n, side=side, S=12, N=6, bones=bones, rigid=rigid, vc=vc)


def pleats(n=16, amp=0.03):
    """sawtooth folds round a skirt, deeper toward the hem"""
    def f(z, a, zt, zb):
        t = min(1.0, max(0.0, (zt - z) / max(1e-6, zt - zb)))
        ph = (a * n / TAU) % 1.0
        saw = ph * 2 - 1 if ph < 0.85 else (1 - (ph - 0.85) / 0.15) * 2 - 1
        return 1 + amp * (0.35 + 0.65 * t) * saw
    return f
