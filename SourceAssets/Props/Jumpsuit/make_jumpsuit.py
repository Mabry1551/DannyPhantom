"""Writes SM_Jumpsuit.obj: the empty Fenton jumpsuit hanging on a hanger (centimetres, Z up, the suit's front facing -X,
origin at the top of the hanger hook). Parts: white suit, black collar / belt / gloves / boots, grey zipper and hanger.
Smooth normals per part, UVs along each part (u around, v along) for a fabric texture. Run with python3."""
import math, os, sys
import numpy as np
OUT = sys.argv[1] if len(sys.argv) > 1 else "SM_Jumpsuit.obj"
S = 32                                   # points around each ring
parts = []                               # (material, verts (N,3), uvs (N,2), faces [(a,b,c)])

def frame_for(t, ref):
    n1 = np.cross(ref, t); n1 /= np.linalg.norm(n1)
    n2 = np.cross(t, n1); return n1, n2

def superellipse(a, p=2.6):
    c, s = math.cos(a), math.sin(a)
    return math.copysign(abs(c) ** (2 / p), c), math.copysign(abs(s) ** (2 / p), s)

def loft(mat, centers, w, d, p=2.6, ref=np.array([1.0, 0, 0]), cap0=True, cap1=True, wobble=None, seam_back=True):
    """centers (N,3); w,d per ring: half-sizes along the ring's side axis and its depth axis."""
    C = np.asarray(centers, float); N = len(C)
    V, UV, F = [], [], []
    L = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(C, axis=0), axis=1))])
    for i in range(N):
        t = C[min(i + 1, N - 1)] - C[max(i - 1, 0)]; t /= np.linalg.norm(t)
        n1, n2 = frame_for(t, ref)
        for j in range(S + 1):
            a = 2 * math.pi * j / S + (math.pi / 2 if seam_back else 0)
            cx, sy = superellipse(a, p)
            ww, dd = w[i], d[i]
            if wobble: k = wobble(i, a, C[i]); ww *= k; dd *= k
            V.append(C[i] + n1 * cx * ww + n2 * sy * dd); UV.append((j / S, L[i] / 60.0))
    for i in range(N - 1):
        for j in range(S):
            a = i * (S + 1) + j; b = a + 1; c = a + S + 1; e = c + 1
            F += [(a, c, b), (b, c, e)]
    for cap, i in ((cap0, 0), (cap1, N - 1)):
        if not cap: continue
        ring = [i * (S + 1) + j for j in range(S)]
        ctr = np.mean([V[r] for r in ring], axis=0); V.append(ctr); UV.append((0.5, L[i] / 60.0)); ci = len(V) - 1
        for j in range(S):
            q, r = ring[j], ring[(j + 1) % S]
            F.append((ci, r, q) if i == 0 else (ci, q, r))
    parts.append((mat, np.array(V), np.array(UV), F))

def path(p0, p1, n, bend=None):
    pts = []
    for k in range(n):
        u = k / (n - 1); p = np.array(p0) * (1 - u) + np.array(p1) * u
        if bend is not None: p = p + np.array(bend) * math.sin(math.pi * u)
        pts.append(p)
    return pts

def interp(keys, z):
    zs = [k[0] for k in keys]
    for i in range(len(keys) - 1):
        if keys[i][0] >= z >= keys[i + 1][0]:
            u = (z - keys[i][0]) / (keys[i + 1][0] - keys[i][0])
            return [keys[i][j] * (1 - u) + keys[i + 1][j] * u for j in (1, 2)]
    return keys[-1][1:] if z < zs[-1] else keys[0][1:]

# ---------------- torso (a flattened, rounded-box tube from the neck down to the crotch)
TK = [(-15.5, 8.0, 6.5), (-17.5, 12.0, 8.0), (-20.0, 16.5, 9.2), (-23.5, 19.0, 10.0), (-27.0, 19.8, 10.5), (-34.0, 19.2, 11.0), (-46.0, 18.0, 11.2),
      (-56.0, 16.0, 10.2), (-62.0, 15.4, 9.8), (-70.0, 16.2, 10.0), (-80.0, 17.2, 10.4), (-86.0, 16.6, 10.0), (-90.0, 13.0, 8.4), (-92.0, 7.0, 4.5)]
zs = np.linspace(-15.5, -92.0, 70)
def drape(i, a, c):                       # soft vertical folds below the chest, a little looser at the hips
    z = c[2]; k = 1.0
    if z < -40: k += 0.018 * math.sin(a * 7 + z * 0.05) * min(1.0, (-40 - z) / 20)
    return k
loft("White", [(0, 0, z) for z in zs], [interp(TK, z)[0] for z in zs], [interp(TK, z)[1] for z in zs], p=3.0, wobble=drape, cap0=False)
# the neck opening is closed a little way down, dark inside (the collar covers the edge)
loft("Black", [(0.5, 0, z) for z in np.linspace(-15.8, -17.5, 3)], [7.2, 7.2, 7.2], [5.8, 5.8, 5.8], p=2.2, cap0=False, cap1=True)

# ---------------- collar: a thick rounded band round the neck
cz = np.linspace(-12.8, -17.2, 8)
loft("Black", [(0, 0, z) for z in cz], [8.9 + 0.5 * math.sin(math.pi * k / 7) for k in range(8)], [7.4 + 0.5 * math.sin(math.pi * k / 7) for k in range(8)], p=2.4, cap0=False, cap1=False)
loft("Black", [(0, 0, z) for z in cz[::-1]], [7.6] * 8, [6.1] * 8, p=2.4, cap0=False, cap1=False)          # its inside face
# ---------------- belt: a band with a buckle plate at the front
bz = np.linspace(-58.5, -65.5, 6)
loft("Black", [(0, 0, z) for z in bz], [interp(TK, z)[0] + 1.1 for z in bz], [interp(TK, z)[1] + 1.1 for z in bz], p=3.0)
loft("Trim", [(-10.9 - 0.8 * (k in (1, 2)), 0, z) for k, z in enumerate(np.linspace(-59.3, -64.7, 4))], [4.2] * 4, [0.9] * 4, p=6, ref=np.array([0, 0, 1.0]))
# ---------------- zipper down the front, collar to belt
loft("Trim", [(-interp(TK, z)[1] - 0.25, 0, z) for z in np.linspace(-18.5, -58.0, 24)], [0.55] * 24, [0.35] * 24, p=2)

# ---------------- sleeves and gloves (hanging straight down, a little out from the body)
for side in (1, -1):
    sp = path((0, side * 16.8, -28.5), (0.5, side * 23.0, -86.0), 34, bend=(0, side * 1.4, 0))
    def elbow(i, a, c, side=side):
        z = c[2]; k = 1.0 + 0.035 * math.exp(-((z + 56) / 5.0) ** 2) * math.sin(a * 3)          # a crease at the elbow
        return k
    loft("White", sp, [5.3 + 1.9 * min(1, k / 3.0) - 1.9 * (k / 33.0) for k in range(34)], [5.0 + 1.6 * min(1, k / 3.0) - 1.6 * (k / 33.0) for k in range(34)], p=2.2, wobble=elbow, cap0=True)
    # glove: a flared gauntlet cuff, then a blocky mitten hand
    cuff = path((0.5, side * 23.0, -83.0), (0.6, side * 23.6, -97.0), 10)
    loft("Black", cuff, list(np.linspace(6.2, 7.6, 10)), list(np.linspace(5.8, 7.0, 10)), p=3.2, cap0=False, cap1=True)
    hand = path((0.4, side * 23.6, -96.0), (-0.6, side * 23.0, -116.0), 16)
    hw = [4.6 + 0.9 * math.sin(math.pi * min(1, k / 11)) for k in range(16)]; hw = [h * (1.0 if k < 12 else 1.0 - 0.15 * (k - 11)) for k, h in enumerate(hw)]
    hd = [3.9 + 0.6 * math.sin(math.pi * min(1, k / 11)) for k in range(16)]; hd = [h * (1.0 if k < 12 else 1.0 - 0.15 * (k - 11)) for k, h in enumerate(hd)]
    loft("Black", hand, hw, hd, p=3.4)
    thumb = path((-2.2, side * 20.6, -99.0), (-4.6, side * 19.2, -107.5), 8)
    loft("Black", thumb, list(np.linspace(1.9, 1.5, 8)), list(np.linspace(2.0, 1.6, 8)), p=2.2)

# ---------------- legs and boots
for side in (1, -1):
    lp = path((0, side * 8.4, -86.0), (0.2, side * 11.5, -150.0), 40, bend=(-0.6, 0, 0))
    def knee(i, a, c):
        z = c[2]; return 1.0 + 0.03 * math.exp(-((z + 120) / 5.0) ** 2) * math.sin(a * 3 + 1)
    loft("White", lp, list(np.linspace(9.4, 6.9, 40)), list(np.linspace(9.0, 6.8, 40)), p=2.3, wobble=knee)
    # boot shaft, wider at the top rim
    sh = path((0.2, side * 11.5, -140.0), (0.6, side * 12.2, -160.0), 12)
    loft("Black", sh, [8.6, 8.3] + list(np.linspace(8.0, 7.6, 10)), [8.4, 8.1] + list(np.linspace(7.8, 7.6, 10)), p=2.6, cap0=False)
    rim = path((0.2, side * 11.5, -139.0), (0.25, side * 11.6, -142.5), 4)
    loft("Black", rim, [9.2, 9.5, 9.5, 9.2], [9.0, 9.3, 9.3, 9.0], p=2.6)
    # foot: big cartoon boots, toes turned out
    out = side * 0.28
    heel = np.array([4.0, side * 12.4, -162.0]); toe_dir = np.array([-1.0, out, 0.0]); toe_dir /= np.linalg.norm(toe_dir)
    F = 22; fp, fw, fd = [], [], []
    for k in range(F):
        u = k / (F - 1); L = 31.0 * u
        h = 8.4 * (1 - u) ** 0.8 + 4.6                              # height above the sole
        fp.append(heel + toe_dir * L + np.array([0, 0, -6.0 + h * 0.5 - 0.0]))
        fw.append(7.4 + 2.2 * math.sin(math.pi * min(1, u * 1.25)) - 3.0 * max(0, u - 0.82) / 0.18)
        fd.append(h * 0.55)
    loft("Black", fp, fw, fd, p=3.0, ref=np.array([0, 0, 1.0]))
    # sole: a slightly wider flat slab under the foot
    sp_, sw, sd = [], [], []
    for k in range(F):
        u = k / (F - 1); sp_.append(heel + toe_dir * (31.2 * u - 0.3) + np.array([0, 0, -8.3])); sw.append(fw[k] + 0.35); sd.append(0.9)
    loft("Sole", sp_, sw, sd, p=6.0, ref=np.array([0, 0, 1.0]))

# ---------------- hanger: hook, neck and shoulder bar (the suit hangs from the locker rail)
hook = []
for k in range(14):
    a = math.pi * 1.35 * k / 13 - 0.15
    hook.append((math.sin(a) * 2.6 * 0 + 0.0, math.cos(a) * 2.6 - 0.0, 2.6 * math.sin(a) - 2.6))
hook = [(0, 2.6 * math.cos(math.pi * 1.3 * k / 13), -2.6 + 2.6 * math.sin(math.pi * 1.3 * k / 13)) for k in range(14)]
loft("Trim", hook, [0.35] * 14, [0.35] * 14, p=2, ref=np.array([1.0, 0, 0.0]))
loft("Trim", path((0, -2.4, -3.0), (0, 0, -9.5), 6), [0.35] * 6, [0.35] * 6, p=2)
for side in (1, -1):
    loft("Trim", path((0, 0, -9.5), (0, side * 19.0, -20.5), 12, bend=(0, 0, 1.0)), [0.45] * 12, [0.45] * 12, p=2, ref=np.array([1.0, 0, 0.0]))

# ---------------- write: one group per material, smooth normals within each part
with open(OUT, "w") as f:
    f.write("# Fenton jumpsuit (empty, on its hanger)\nmtllib SM_Jumpsuit.mtl\no SM_Jumpsuit\n")
    vo = 1
    for mat in ("White", "Black", "Trim", "Sole"):
        f.write("usemtl Jumpsuit_%s\n" % mat)
        for m, V, UV, Fc in parts:
            if m != mat: continue
            Nn = np.zeros_like(V)
            for a, b, c in Fc:
                n = np.cross(V[b] - V[a], V[c] - V[a]); Nn[a] += n; Nn[b] += n; Nn[c] += n
            Nn /= np.maximum(np.linalg.norm(Nn, axis=1, keepdims=True), 1e-9)
            for p in V: f.write("v %.3f %.3f %.3f\n" % tuple(p))
            for t in UV: f.write("vt %.4f %.4f\n" % tuple(t))
            for n in Nn: f.write("vn %.4f %.4f %.4f\n" % tuple(n))
            for a, b, c in Fc: f.write("f %d/%d/%d %d/%d/%d %d/%d/%d\n" % (a + vo, a + vo, a + vo, b + vo, b + vo, b + vo, c + vo, c + vo, c + vo))
            vo += len(V)
with open(os.path.join(os.path.dirname(os.path.abspath(OUT)), "SM_Jumpsuit.mtl"), "w") as f:
    for m, kd in (("White", "0.9 0.9 0.92"), ("Black", "0.03 0.03 0.035"), ("Trim", "0.55 0.56 0.6"), ("Sole", "0.12 0.12 0.13")):
        f.write("newmtl Jumpsuit_%s\nKd %s\n\n" % (m, kd))
tris = sum(len(p[3]) for p in parts); allv = np.concatenate([p[1] for p in parts])
print("parts", len(parts), "triangles", tris, "bounds", allv.min(0).round(1), allv.max(0).round(1))
