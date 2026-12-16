"""Writes the part meshes for the reusable prop Blueprints as OBJ files (centimetres, Z up, X forward).
Each part is its own file so a Blueprint can put the parts together and give each its own material.
Run with python3; the editor script imports them into /Game/Props/<Prop>/Meshes."""
import numpy as np, os
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "obj")
os.makedirs(OUT, exist_ok=True)

def sgnpow(x, e): return np.sign(x) * np.abs(x) ** e

def superellipsoid(sx, sy, sz, e1=0.18, e2=0.18, nu=48, nv=24, center=(0, 0, 0)):
    """A box-like shape with rounded edges: half sizes sx, sy, sz; smaller e = sharper edges."""
    u = np.linspace(-np.pi, np.pi, nu + 1)[:-1]; v = np.linspace(-np.pi / 2, np.pi / 2, nv + 1)
    V, F = [], []
    for j, vv in enumerate(v):
        for uu in u:
            x = sx * sgnpow(np.cos(vv), e1) * sgnpow(np.cos(uu), e2)
            y = sy * sgnpow(np.cos(vv), e1) * sgnpow(np.sin(uu), e2)
            z = sz * sgnpow(np.sin(vv), e1)
            V.append((x + center[0], y + center[1], z + center[2]))
    for j in range(nv):
        for i in range(nu):
            a = j * nu + i; b = j * nu + (i + 1) % nu; c = (j + 1) * nu + (i + 1) % nu; d = (j + 1) * nu + i
            F.append((a, b, c)); F.append((a, c, d))
    return np.array(V), F

def wheel(r, w, e=0.25, n=40, nv=16, center=(0, 0, 0)):
    """A tyre or rim: round in X/Z, flat sides with a rounded edge, axle along Y."""
    u = np.linspace(-np.pi, np.pi, n + 1)[:-1]; v = np.linspace(-np.pi / 2, np.pi / 2, nv + 1)
    V, F = [], []
    for vv in v:
        for uu in u:
            rr = r * sgnpow(np.cos(vv), e)
            V.append((rr * np.cos(uu) + center[0], w / 2 * sgnpow(np.sin(vv), e) + center[1], rr * np.sin(uu) + center[2]))
    for j in range(nv):
        for i in range(n):
            a = j * n + i; b = j * n + (i + 1) % n; c = (j + 1) * n + (i + 1) % n; d = (j + 1) * n + i
            F.append((a, c, b)); F.append((a, d, c))
    return np.array(V), F

def prism(bottom, top, z0, z1):
    """A four-sided solid: bottom and top are 4 (x, y) corners each, counter-clockwise from above."""
    V = [(x, y, z0) for x, y in bottom] + [(x, y, z1) for x, y in top]
    F = [(0, 2, 1), (0, 3, 2), (4, 5, 6), (4, 6, 7)]
    for i in range(4):
        j = (i + 1) % 4; F += [(i, j, 4 + j), (i, 4 + j, 4 + i)]
    return np.array(V, dtype=float), F

def cylinder(r, h, n=32, center=(0, 0, 0), axis="z"):
    V, F = [], []
    for k in (0, 1):
        for i in range(n):
            a = 2 * np.pi * i / n; p = [r * np.cos(a), r * np.sin(a), h * k - h / 2]
            if axis == "y": p = [p[0], p[2], p[1]]
            if axis == "x": p = [p[2], p[0], p[1]]
            V.append(tuple(np.add(p, center)))
    cb = len(V); V.append(tuple(np.add((0, 0, -h / 2) if axis == "z" else ((0, -h / 2, 0) if axis == "y" else (-h / 2, 0, 0)), center)))
    ct = len(V); V.append(tuple(np.add((0, 0, h / 2) if axis == "z" else ((0, h / 2, 0) if axis == "y" else (h / 2, 0, 0)), center)))
    for i in range(n):
        j = (i + 1) % n
        F += [(i, j, n + j), (i, n + j, n + i), (cb, j, i), (ct, n + i, n + j)]
    return np.array(V), F

def merge(*parts):
    V, F, o = [], [], 0
    for v, f in parts:
        V.extend(map(tuple, v)); F.extend([(a + o, b + o, c + o) for a, b, c in f]); o += len(v)
    return np.array(V), F

def write(name, mesh, flip=False):
    V, F = mesh
    if flip: F = [(a, c, b) for a, b, c in F]
    # smooth normals; box-projected UVs
    N = np.zeros_like(V)
    for a, b, c in F:
        n = np.cross(V[b] - V[a], V[c] - V[a]); N[a] += n; N[b] += n; N[c] += n
    N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
    with open(os.path.join(OUT, name + ".obj"), "w") as f:
        f.write("# %s - Danny Phantom game prop part (generated)\n" % name)
        for x, y, z in V: f.write("v %.3f %.3f %.3f\n" % (x, -y, z))           # OBJ is right-handed: flip Y for Unreal
        for (x, y, z), n in zip(V, N):
            ax = np.argmax(np.abs(n)); uv = (y, z) if ax == 0 else ((x, z) if ax == 1 else (x, y))
            f.write("vt %.4f %.4f\n" % (uv[0] / 100.0, uv[1] / 100.0))
        for nx, ny, nz in N: f.write("vn %.4f %.4f %.4f\n" % (nx, -ny, nz))
        for a, b, c in F: f.write("f %d/%d/%d %d/%d/%d %d/%d/%d\n" % (a + 1, a + 1, a + 1, c + 1, c + 1, c + 1, b + 1, b + 1, b + 1))

# ---- car (450 long, 180 wide): body, cabin glass, roof, tyre, rim, lights, bumper
write("SM_Car_Body", superellipsoid(225, 90, 33, 0.22, 0.12, center=(0, 0, 68)))
write("SM_Car_Cabin", prism([(-120, -80), (110, -80), (110, 80), (-120, 80)], [(-85, -70), (55, -70), (55, 70), (-85, 70)], 98, 148))
write("SM_Car_Roof", superellipsoid(72, 72, 4, 0.3, 0.15, center=(-15, 0, 150)))
write("SM_Car_Tire", wheel(34, 24, 0.3))
write("SM_Car_Rim", wheel(20, 26, 0.5))
write("SM_Car_Light", superellipsoid(4, 22, 8, 0.4, 0.3))
write("SM_Car_Bumper", superellipsoid(10, 92, 9, 0.4, 0.2))
# ---- TV (120 wide): frame, screen, stand
write("SM_TV_Frame", superellipsoid(4, 62, 37, 0.15, 0.1, center=(0, 0, 37)))
write("SM_TV_Screen", superellipsoid(0.6, 58, 33, 0.05, 0.05, center=(4.2, 0, 37)))
write("SM_TV_Stand", merge(cylinder(4, 24, 16, center=(-2, 0, -10)), superellipsoid(18, 28, 2.5, 0.3, 0.2, center=(-2, 0, -22))))
# ---- sofa (210 wide): base, back, arm, cushion, leg
write("SM_Sofa_Base", superellipsoid(45, 95, 18, 0.2, 0.15, center=(0, 0, 30)))
write("SM_Sofa_Back", superellipsoid(12, 105, 30, 0.25, 0.15, center=(-38, 0, 70)))
write("SM_Sofa_Arm", superellipsoid(45, 10, 22, 0.25, 0.2, center=(0, 0, 50)))
write("SM_Sofa_Cushion", superellipsoid(38, 30, 8, 0.35, 0.3, center=(0, 0, 0)))
write("SM_Sofa_Leg", cylinder(3, 12, 12, center=(0, 0, 6)))
# ---- fridge: body, door, handle
write("SM_Fridge_Body", superellipsoid(35, 40, 90, 0.15, 0.1, center=(0, 0, 90)))
write("SM_Fridge_DoorTop", superellipsoid(2.5, 38, 28, 0.3, 0.1))
write("SM_Fridge_DoorBottom", superellipsoid(2.5, 38, 52, 0.3, 0.1))
write("SM_Fridge_Handle", superellipsoid(2, 2, 18, 0.4, 0.4))
# ---- street lamp: pole, arm, head
write("SM_Lamp_Pole", merge(cylinder(7, 460, 20, center=(0, 0, 230)), cylinder(16, 20, 20, center=(0, 0, 10))))
write("SM_Lamp_Arm", cylinder(4, 120, 12, center=(60, 0, 455), axis="x"))
write("SM_Lamp_Head", superellipsoid(28, 16, 7, 0.4, 0.3))
# ---- computer: monitor frame, screen, stand, keyboard, tower
write("SM_PC_Monitor", superellipsoid(3, 28, 18, 0.15, 0.1, center=(0, 0, 42)))
write("SM_PC_Screen", superellipsoid(0.4, 26, 16, 0.05, 0.05, center=(3.1, 0, 42)))
write("SM_PC_Stand", merge(cylinder(2.5, 22, 12, center=(-2, 0, 17)), superellipsoid(10, 12, 1.5, 0.3, 0.3, center=(-2, 0, 6))))
write("SM_PC_Keyboard", superellipsoid(8, 22, 1.2, 0.3, 0.15))
write("SM_PC_Tower", superellipsoid(22, 9, 22, 0.12, 0.1, center=(0, 0, 22)))
# ---- bed: frame, mattress, pillow, blanket
write("SM_Bed_Frame", superellipsoid(105, 75, 15, 0.2, 0.1, center=(0, 0, 25)))
write("SM_Bed_Mattress", superellipsoid(100, 72, 10, 0.4, 0.2, center=(0, 0, 48)))
write("SM_Bed_Pillow", superellipsoid(18, 30, 7, 0.5, 0.4))
write("SM_Bed_Blanket", superellipsoid(62, 74, 3, 0.5, 0.15))
write("SM_Bed_Headboard", superellipsoid(5, 78, 45, 0.25, 0.15, center=(0, 0, 45)))
print(sorted(os.listdir(OUT)))
