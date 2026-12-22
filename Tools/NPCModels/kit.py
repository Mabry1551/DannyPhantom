"""Modelling kit for the town NPCs: lofted parts (rings along a path), per-part skin weights from bone segments,
then one bpy mesh with material slots, an AO bake into vertex colours, and FBX export on a given armature.
Units: metres in Blender world space. Bone roles use the UE4 mannequin names (pelvis, spine_01, upperarm_l ...)."""
import math
import numpy as np

def nrm(v):
    v = np.asarray(v, float); n = np.linalg.norm(v)
    return v / n if n > 1e-12 else v

def lerp(a, b, u):
    return np.asarray(a, float) * (1 - u) + np.asarray(b, float) * u

def smooth(u):
    u = min(1.0, max(0.0, u)); return u * u * (3 - 2 * u)

def keyed(keys, x):
    """keys: [(x, v0, v1, ...)] sorted by x (either direction); linear interpolation, clamped."""
    ks = sorted(keys, key=lambda k: k[0])
    if x <= ks[0][0]: return list(ks[0][1:])
    if x >= ks[-1][0]: return list(ks[-1][1:])
    for a, b in zip(ks, ks[1:]):
        if a[0] <= x <= b[0]:
            u = (x - a[0]) / (b[0] - a[0]); u = smooth(u) * 0.5 + u * 0.5
            return [a[j] * (1 - u) + b[j] * u for j in range(1, len(a))]

def se(a, p):
    c, s = math.cos(a), math.sin(a)
    return math.copysign(abs(c) ** (2 / p), c), math.copysign(abs(s) ** (2 / p), s)

def bez(pts, n):
    """polyline through a quadratic/cubic bezier given 3 or 4 control points"""
    P = [np.asarray(p, float) for p in pts]; out = []
    for k in range(n):
        u = k / (n - 1)
        if len(P) == 3: out.append((1 - u) ** 2 * P[0] + 2 * (1 - u) * u * P[1] + u * u * P[2])
        elif len(P) == 4: out.append((1 - u) ** 3 * P[0] + 3 * (1 - u) ** 2 * u * P[1] + 3 * (1 - u) * u * u * P[2] + u ** 3 * P[3])
        else: out.append(lerp(P[0], P[-1], u))
    return out

def chain(points, n):
    """n points evenly along the polyline through points (by length), with corners rounded a little"""
    P = np.array(points, float); L = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))])
    out = []
    for k in range(n):
        s = L[-1] * k / (n - 1); i = min(np.searchsorted(L, s, side='right') - 1, len(P) - 2)
        u = (s - L[i]) / max(1e-9, L[i + 1] - L[i]); out.append(lerp(P[i], P[i + 1], u))
    out = np.array(out)
    for _ in range(2):                                    # soften the corners
        out[1:-1] = out[1:-1] * 0.5 + (out[:-2] + out[2:]) * 0.25
    return list(out)


class Part:
    def __init__(self, name, V, F, mat, bones, subdiv=0, rigid=None, wpower=4.0, sharp=False, vc=(1, 1, 1)):
        self.name, self.V, self.F, self.mat, self.bones = name, np.asarray(V, float), F, mat, bones
        self.subdiv, self.rigid, self.wpower, self.sharp, self.vc = subdiv, rigid, wpower, sharp, vc


class Kit:
    def __init__(self, J, segs, front, left):
        self.J, self.segs = J, segs                       # J: role -> point, segs: role -> (head, tail)
        self.F, self.L, self.U = nrm(front), nrm(left), np.array([0, 0, 1.0])
        self.parts = []

    # ------------------------------------------------------------------ geometry
    def loft(self, name, mat, C, W, D, P=2.4, S=24, ref=None, caps=(True, True), dome=(0.5, 0.5), radial=None,
             offs=None, bones=None, subdiv=0, rigid=None, front=None, closed_u=True, wpower=4.0, sharp=False, twist=None, vc=(1, 1, 1), loop=False):
        """Rings along the path C. W/D: half sizes along the ring's side axis (n1, from ref) and depth axis (n2, toward
        front). P: superellipse exponent (2 = ellipse, bigger = boxier). radial(i, a, u) multiplies the ring radius.
        offs[i] = (dx, dy) shifts ring i along (n1, n2). dome: cap bulge as a share of the end ring size."""
        C = [np.asarray(c, float) for c in C]; N = len(C)
        sc = lambda x: list(x) if hasattr(x, '__len__') else [x] * N
        W, D, P = sc(W), sc(D), sc(P)
        ref = self.L if ref is None else nrm(ref); fr = self.F if front is None else nrm(front)
        if loop:
            T = [nrm(C[(i + 1) % N] - C[(i - 1) % N]) for i in range(N)]; caps = (False, False)
        else:
            T = [nrm(C[min(i + 1, N - 1)] - C[max(i - 1, 0)]) for i in range(N)]
        n1 = nrm(ref - T[0] * np.dot(ref, T[0])); frames = []
        for i in range(N):                                # parallel transport of the side axis (a closed loop keeps the reference)
            if i > 0: n1 = nrm((ref if loop else n1) - T[i] * np.dot(ref if loop else n1, T[i]))
            n2 = np.cross(T[i], n1)
            if np.dot(n2, fr) < 0 and i == 0: flip = True
            elif i == 0: flip = False
            frames.append((n1.copy(), -n2 if flip else n2))
        if twist is not None:
            fr2 = []
            for i, (a1, a2) in enumerate(frames):
                t = twist[i] if hasattr(twist, '__len__') else twist * i / max(1, N - 1)
                fr2.append((a1 * math.cos(t) + a2 * math.sin(t), -a1 * math.sin(t) + a2 * math.cos(t)))
            frames = fr2
        V, F = [], []
        def ringpt(i, a):
            cx, sy = se(a, P[i]); k = radial(i, a, i / max(1, N - 1)) if radial else 1.0
            o = offs[i] if offs is not None else (0, 0)
            n1, n2 = frames[i]
            return C[i] + n1 * (cx * W[i] * k + o[0]) + n2 * (sy * D[i] * k + o[1])
        for i in range(N):
            for j in range(S):
                V.append(ringpt(i, 2 * math.pi * j / S))
        for i in range(N - 1 + (1 if loop else 0)):
            i2 = (i + 1) % N
            for j in range(S):
                a, b = i * S + j, i * S + (j + 1) % S
                F.append((a, b, i2 * S + (j + 1) % S, i2 * S + j))
        for end, i in ((0, 0), (1, N - 1)):
            if not caps[end]: continue
            base = [i * S + j for j in range(S)]; ctr = np.mean([V[b] for b in base], axis=0)
            t = -T[i] if end == 0 else T[i]; size = 0.5 * (W[i] + D[i]); prev = base
            for s in (0.72, 0.4):
                h = dome[end] * size * math.sqrt(max(0, 1 - s * s))
                ring = []
                for b in base:
                    V.append(ctr + (V[b] - ctr) * s + t * h); ring.append(len(V) - 1)
                for j in range(S):
                    a, b = prev[j], prev[(j + 1) % S]; c, d = ring[(j + 1) % S], ring[j]
                    F.append((a, b, c, d) if end == 1 else (a, d, c, b))
                prev = ring
            V.append(ctr + t * dome[end] * size); ci = len(V) - 1
            for j in range(S):
                a, b = prev[j], prev[(j + 1) % S]
                F.append((a, b, ci) if end == 1 else (a, ci, b))
        p = Part(name, V, F, mat, bones, subdiv, rigid, wpower, sharp, vc)
        p.ringpt, p.frames, p.C = ringpt, frames, C
        self.parts.append(p); return p

    def rings(self, name, mat, R, caps=(True, True), dome=(0.3, 0.3), bones=None, rigid=None, subdiv=0, wpower=4.0, sharp=False, vc=(1, 1, 1), loop=False):
        """generic surface from rings R[i] (S points each, closed around). Caps close the ends with a soft dome."""
        R = [np.asarray(r, float) for r in R]; N, S = len(R), len(R[0])
        V = [p for r in R for p in r]; F = []
        for i in range(N - 1 + (1 if loop else 0)):
            i2 = (i + 1) % N
            for j in range(S):
                a, b = i * S + j, i * S + (j + 1) % S
                F.append((a, b, i2 * S + (j + 1) % S, i2 * S + j))
        if loop: caps = (False, False)
        ctrs = [r.mean(axis=0) for r in R]
        for end, i in ((0, 0), (1, N - 1)):
            if not caps[end]: continue
            o = 1 if end == 0 else -1
            t = nrm(ctrs[i] - ctrs[i + o]) if N > 1 else self.U
            base = [i * S + j for j in range(S)]; ctr = ctrs[i]
            size = np.mean(np.linalg.norm(R[i] - ctr, axis=1)); prev = base
            for s in (0.72, 0.4):
                h = dome[end] * size * math.sqrt(max(0, 1 - s * s)); ring = []
                for b in base:
                    V.append(ctr + (V[b] - ctr) * s + t * h); ring.append(len(V) - 1)
                for j in range(S):
                    a, b = prev[j], prev[(j + 1) % S]; c, d = ring[(j + 1) % S], ring[j]
                    F.append((a, b, c, d))
                prev = ring
            V.append(ctr + t * dome[end] * size); ci = len(V) - 1
            for j in range(S):
                F.append((prev[j], prev[(j + 1) % S], ci))
        p = Part(name, V, F, mat, bones, subdiv, rigid, wpower, sharp, vc)
        self.parts.append(p); return p

    def tube(self, name, mat, pts, r, S=8, bones=None, rigid=None, caps=(True, True), subdiv=0, ref=None, P=2.0, d=None, vc=(1, 1, 1), front=None):
        R = list(r) if hasattr(r, '__len__') else [r] * len(pts)
        Dd = R if d is None else (list(d) if hasattr(d, '__len__') else [d] * len(pts))
        if ref is None:
            t = nrm(np.asarray(pts[-1], float) - np.asarray(pts[0], float))
            ref = self.U if abs(np.dot(t, self.U)) < 0.9 else self.L
        return self.loft(name, mat, pts, R, Dd, P=P, S=S, ref=ref, caps=caps, dome=(0.8, 0.8), bones=bones, rigid=rigid, subdiv=subdiv, vc=vc, front=front)

    def blob(self, name, mat, center, rx, ry, rz, axis=None, side=None, S=16, N=12, P=2.0, bones=None, rigid=None, radial=None, subdiv=0, vc=(1, 1, 1)):
        """ellipsoid: rz along axis, rx along side, ry along the third axis"""
        axis = self.U if axis is None else nrm(axis); side = self.L if side is None else nrm(side)
        c = np.asarray(center, float); C, W, D = [], [], []
        for k in range(N):
            th = math.pi * (k + 0.5) / N; C.append(c - axis * rz * math.cos(th)); W.append(rx * math.sin(th)); D.append(ry * math.sin(th))
        fr = np.cross(axis, side)
        return self.loft(name, mat, C, W, D, P=P, S=S, ref=side, front=fr, dome=(0.25, 0.25), bones=bones, rigid=rigid, radial=radial, subdiv=subdiv, vc=vc)

    def box(self, name, mat, center, size, axes=None, bevel=0.25, S=16, bones=None, rigid=None, subdiv=0, P=4.0, vc=(1, 1, 1)):
        """rounded box: size = (x, y, z) full sizes along axes (side, front, up)"""
        ax = axes or (self.L, self.F, self.U); c = np.asarray(center, float)
        n = 6; C = [c + nrm(ax[2]) * size[2] * (k / (n - 1) - 0.5) for k in range(n)]
        prof = [1 - bevel * (1 - math.sin(math.pi * (0.04 + 0.92 * k / (n - 1)))) ** 3 for k in range(n)]
        return self.loft(name, mat, C, [size[0] / 2 * f for f in prof], [size[1] / 2 * f for f in prof], P=P, S=S,
                         ref=ax[0], front=ax[1], dome=(0.12, 0.12), bones=bones, rigid=rigid, subdiv=subdiv, vc=vc)

    # ------------------------------------------------------------------ weights
    def weights(self, part):
        V = part.V
        if part.rigid:
            return {part.rigid: np.ones(len(V))}
        if getattr(part, 'hem', None):                    # a skirt or coat: below the hips the cloth follows the leg on its own side
            z0, z1, share = part.hem; pel = part.bones; part.hem = None; base = self.weights(part); part.hem = (z0, z1, share)
            x = (V - self.J['pelvis']) @ self.L; t = np.clip((z0 - V[:, 2]) / (z0 - z1), 0, 1); t = share * t * t * (3 - 2 * t); l = 1 / (1 + np.exp(-x / 0.03))
            out = {b: w * (1 - t) for b, w in base.items()}
            for b, w in (('thigh_l', l), ('thigh_r', 1 - l)): out[b] = out.get(b, 0) + t * w
            return out
        names = part.bones; W = []
        for b in names:
            h, t = self.segs[b]; h = np.asarray(h); t = np.asarray(t); ab = t - h; L2 = max(1e-9, np.dot(ab, ab))
            u = np.clip(((V - h) @ ab) / L2, 0, 1); d = np.linalg.norm(V - (h + u[:, None] * ab), axis=1)
            W.append(1.0 / (d + 0.01) ** part.wpower)
        W = np.array(W); W /= W.sum(axis=0, keepdims=True)
        W[W < 0.02] = 0; W /= W.sum(axis=0, keepdims=True)
        return {b: W[i] for i, b in enumerate(names)}


# ---------------------------------------------------------------------- skeleton
ROLE_FROM_MIXAMO = {"Hips": "pelvis", "Spine": "spine_01", "Spine1": "spine_02", "Spine2": "spine_03", "Neck": "neck_01", "Head": "head"}
for s, x in (("Left", "l"), ("Right", "r")):
    ROLE_FROM_MIXAMO.update({s + "Shoulder": "clavicle_" + x, s + "Arm": "upperarm_" + x, s + "ForeArm": "lowerarm_" + x, s + "Hand": "hand_" + x,
                             s + "UpLeg": "thigh_" + x, s + "Leg": "calf_" + x, s + "Foot": "foot_" + x, s + "ToeBase": "ball_" + x})
    for f, g in (("Thumb", "thumb"), ("Index", "index"), ("Middle", "middle"), ("Ring", "ring"), ("Pinky", "pinky")):
        for k in (1, 2, 3):
            ROLE_FROM_MIXAMO[f"{s}Hand{f}{k}"] = f"{g}_0{k}_{x}"


def skeleton_from_armature(arm, rename=None):
    """returns J (role -> head point), segs (role -> (head, tail)), role->real bone name"""
    mw = arm.matrix_world; J, segs, real = {}, {}, {}
    for b in arm.data.bones:
        nm = b.name.split(":")[-1]
        role = rename.get(nm, nm) if rename else nm
        h = np.array(mw @ b.head_local); t = np.array(mw @ b.tail_local)
        J[role] = h; segs[role] = (h, t); real[role] = b.name
    return J, segs, real
