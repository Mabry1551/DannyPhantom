"""Writes the Ghost Zone's source files: tiling noise textures (PNG) for the sky, aurora and cosmos materials, and
rock / island / door / sky-dome meshes (OBJ, centimetres, Z up). Run with python3 (needs numpy and Pillow);
lib/dec16_ghostzone_assets.py imports them into /Game/GhostZone."""
import numpy as np, os
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
TEX = os.path.join(HERE, "tex"); OBJ = os.path.join(HERE, "obj")
os.makedirs(TEX, exist_ok=True); os.makedirs(OBJ, exist_ok=True)
rng = np.random.default_rng(1216)

# ---------------------------------------------------------------- textures (all tile)
def fbm(n, beta, seed, sx=1.0, sy=1.0):
    """Tiling noise by spectrum: amplitude ~ 1/f^(beta/2). sx, sy > 1 stretch it along that axis."""
    r = np.random.default_rng(seed)
    fy = np.fft.fftfreq(n)[:, None] * n * sy; fx = np.fft.fftfreq(n)[None, :] * n * sx
    f = np.sqrt(fx * fx + fy * fy); f[0, 0] = 1.0
    spec = (r.normal(size=(n, n)) + 1j * r.normal(size=(n, n))) / f ** (beta / 2.0); spec[0, 0] = 0
    a = np.real(np.fft.ifft2(spec)); lo, hi = np.percentile(a, [1, 99])
    return np.clip((a - lo) / (hi - lo), 0, 1)
def save(name, r, g, b):
    Image.fromarray((np.dstack([r, g, b]) * 255 + 0.5).astype(np.uint8)).save(os.path.join(TEX, name + ".png"))

N = 512
save("T_GZ_Clouds", fbm(N, 3.4, 1), fbm(N, 2.6, 2), fbm(N, 2.0, 3))
# aurora rays: noise stretched hard along V (R fine rays, G broad folds), B plain soft noise
save("T_GZ_Streaks", fbm(N, 1.6, 4, sy=40.0) ** 1.5, fbm(N, 2.6, 5, sy=14.0), fbm(N, 3.0, 6))
# stars: R sharp specks, G soft glow, B a random phase per star (for twinkling)
S = 1024; R = np.zeros((S, S)); G = np.zeros((S, S)); B = np.zeros((S, S))
yy, xx = np.mgrid[-8:9, -8:9]
for _ in range(1500):
    x, y = rng.integers(0, S, 2); bright = rng.random() ** 3 * 0.9 + 0.1; size = 0.55 + 1.1 * bright * rng.random()
    core = bright * np.exp(-(xx * xx + yy * yy) / (2 * size * size)); glow = 0.5 * bright * np.exp(-(xx * xx + yy * yy) / (2 * (size * 3.0) ** 2))
    ph = rng.random() * (np.sqrt(xx * xx + yy * yy) <= 6)
    ix = (x + xx) % S; iy = (y + yy) % S
    R[iy, ix] = np.maximum(R[iy, ix], core); G[iy, ix] = np.maximum(G[iy, ix], glow); B[iy, ix] = np.maximum(B[iy, ix], ph)
save("T_GZ_Stars", np.clip(R, 0, 1), np.clip(G, 0, 1), B)

# ---------------------------------------------------------------- meshes
def write_obj(name, V, F, UV=None):
    with open(os.path.join(OBJ, name + ".obj"), "w") as f:
        f.write("o %s\n" % name)
        for v in V: f.write("v %.3f %.3f %.3f\n" % (v[0], v[1], v[2]))
        if UV is None: UV = [(v[0] / 400.0, v[1] / 400.0) for v in V]
        for t in UV: f.write("vt %.4f %.4f\n" % (t[0], t[1]))
        for a, b, c in F: f.write("f %d/%d %d/%d %d/%d\n" % (a + 1, a + 1, b + 1, b + 1, c + 1, c + 1))
def icosphere(sub):
    t = (1 + 5 ** 0.5) / 2
    V = [(-1, t, 0), (1, t, 0), (-1, -t, 0), (1, -t, 0), (0, -1, t), (0, 1, t), (0, -1, -t), (0, 1, -t), (t, 0, -1), (t, 0, 1), (-t, 0, -1), (-t, 0, 1)]
    F = [(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6), (7, 1, 8), (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1)]
    V = [np.array(v, float) / np.linalg.norm(v) for v in V]
    for _ in range(sub):
        mid = {}; F2 = []
        def m(a, b):
            k = (min(a, b), max(a, b))
            if k not in mid:
                p = V[a] + V[b]; V.append(p / np.linalg.norm(p)); mid[k] = len(V) - 1
            return mid[k]
        for a, b, c in F:
            ab, bc, ca = m(a, b), m(b, c), m(c, a); F2 += [(a, ab, ca), (b, bc, ab), (c, ca, bc), (ab, bc, ca)]
        F = F2
    return np.array(V), F
def lump(P, seed, amount):
    """Rounded lumps on a unit sphere's points: a few random sine waves across it."""
    r = np.random.default_rng(seed); d = np.zeros(len(P))
    for k in range(7):
        ax = r.normal(size=3); ax /= np.linalg.norm(ax); d += np.sin(P @ ax * r.uniform(1.5, 4.5) + r.uniform(0, 6.28)) / (k * 0.6 + 1.5)
    return 1.0 + amount * d
# floating boulders (about 1 m across; scaled up when placed)
for i, (seed, sc) in enumerate(((11, (60, 48, 40)), (12, (70, 40, 34)), (13, (45, 45, 62)))):
    P, F = icosphere(2); V = P * lump(P, seed, 0.16)[:, None] * np.array(sc)
    write_obj("SM_GZ_Rock_" + "ABC"[i], V, F)
# the sky dome: a sphere seen from the inside
P, F = icosphere(3); write_obj("SM_GZ_Dome", P * 100.0, [(a, c, b) for a, b, c in F], [(0.5, 0.5)] * len(P))
# floating islands: a nearly flat top to stand on, a ragged rim, and rock hanging down underneath to a point
def island(name, seed, radius, depth, stretch=1.0, spikes=3):
    r = np.random.default_rng(seed); NT, NR = 56, 9
    th = np.linspace(0, 2 * np.pi, NT, endpoint=False)
    rim = np.ones(NT)
    for k in range(2, 8): rim += r.uniform(-0.5, 0.5) / k * np.cos(k * th + r.uniform(0, 6.28))
    rim = radius * (0.8 + 0.2 * rim / rim.max())
    sp = [(r.uniform(0, 0.55), r.uniform(0, 6.28), r.uniform(0.5, 1.0)) for _ in range(spikes)]
    V = []; F = []
    def ring(side):
        base = len(V)
        for j in range(1, NR + 1):
            q = j / NR
            for i, t in enumerate(th):
                rad = rim[i] * q; x, y = rad * np.cos(t) * stretch, rad * np.sin(t)
                if side > 0:
                    z = 14.0 * np.sin(x / 230.0 + seed) * np.cos(y / 190.0) * (1 - q ** 4) - 30.0 * q ** 6          # the top: gentle bumps, rounded at the edge
                else:
                    z = -depth * 0.55 * (1 - q ** 1.6) - 60.0 * (1 - q ** 8)
                    for (sr, st, sd) in sp:
                        dx, dy = x / stretch - sr * radius * np.cos(st), y - sr * radius * np.sin(st)
                        z -= depth * sd * np.exp(-(dx * dx + dy * dy) / (2 * (radius * 0.2) ** 2))
                    z += 30.0 * np.sin(i * 1.7 + j * 2.3 + seed) * (1 - q ** 3)
                    z = min(z, -30.0 * q ** 6 - 1.0) if j == NR else z
                V.append((x, y, z))
        return base
    for side in (1, -1):
        c = len(V); V.append((0.0, 0.0, 0.0 if side > 0 else -depth * 0.55 - 60.0 - depth * sum(sd * np.exp(-(sr * radius) ** 2 / (2 * (radius * 0.2) ** 2)) for sr, st, sd in sp)))
        b = ring(side)
        for i in range(NT):
            i2 = (i + 1) % NT
            F.append((c, b + i, b + i2) if side > 0 else (c, b + i2, b + i))
            for j in range(NR - 1):
                a0, a1, b0, b1 = b + j * NT + i, b + j * NT + i2, b + (j + 1) * NT + i, b + (j + 1) * NT + i2
                F += [(a0, b0, b1), (a0, b1, a1)] if side > 0 else [(a0, b1, b0), (a0, a1, b1)]
    # the two rims are at the same place: the shape is closed to the eye
    Va = np.array(V); top_rim = Va[1 + (NR - 1) * NT: 1 + NR * NT].copy(); off = 1 + NR * NT + 1 + (NR - 1) * NT
    Va[off: off + NT] = top_rim
    write_obj(name, Va, F)
island("SM_GZ_Island_A", 21, 1000.0, 900.0, 1.0, 3)
island("SM_GZ_Island_B", 22, 620.0, 760.0, 1.0, 2)
island("SM_GZ_Island_C", 23, 800.0, 620.0, 1.7, 4)
island("SM_GZ_Island_D", 24, 300.0, 420.0, 1.0, 1)
# door parts (a door 120 wide, 250 tall): frame (two posts and a top), and the door leaf with sunken panels
def boxes(name, bl):
    V = []; F = []
    for (x0, x1, y0, y1, z0, z1) in bl:
        b = len(V); V += [(x, y, z) for z in (z0, z1) for y in (y0, y1) for x in (x0, x1)]
        for q in ((0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)):
            F += [(b + q[0], b + q[1], b + q[2]), (b + q[0], b + q[2], b + q[3])]
    write_obj(name, np.array(V, float), F)
boxes("SM_GZ_DoorFrame", [(-12, 12, -78, -60, 0, 268), (-12, 12, 60, 78, 0, 268), (-14, 14, -84, 84, 250, 276), (-14, 14, -84, 84, -8, 0)])
boxes("SM_GZ_DoorLeaf", [(-4, 4, -60, 60, 0, 250)])
boxes("SM_GZ_DoorPanels", [(-6, 6, -46, -6, 140, 232), (-6, 6, 6, 46, 140, 232), (-6, 6, -46, -6, 22, 120), (-6, 6, 6, 46, 22, 120), (-9, 9, 40, 48, 118, 132)])
print("written:", sorted(os.listdir(TEX)), sorted(os.listdir(OBJ)))
