"""Writes the part meshes of the cryo pod that houses the Phantom mech suit (OBJ, centimetres, Z up, +X is the pod's
front, the wall it stands against is the plane x = 0, the middle of the pod is x = CX). One file per part so the
Blueprint can give each its own material. Run with python3; lib/dec17_lab_vehicle_and_pod.py imports them."""
import numpy as np, os
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "obj"); os.makedirs(OUT, exist_ok=True)
CX = 125.0
class Mesh:
    def __init__(self): self.V = []; self.F = []
    def quad(self, a, b, c, d): self.F += [(a, b, c), (a, c, d)]
    def box(self, x0, x1, y0, y1, z0, z1, yaw=0.0, about=None):
        b = len(self.V); P = [(x, y, z) for z in (z0, z1) for y in (y0, y1) for x in (x0, x1)]
        if yaw:
            ax, ay = about if about else ((x0 + x1) / 2, (y0 + y1) / 2); c, s = np.cos(np.radians(yaw)), np.sin(np.radians(yaw))
            P = [(ax + (x - ax) * c - (y - ay) * s, ay + (x - ax) * s + (y - ay) * c, z) for x, y, z in P]
        self.V += P
        for q in ((0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)): self.quad(b + q[0], b + q[1], b + q[2], b + q[3])
    def lathe(self, profile, a0=0.0, a1=360.0, n=48, cx=CX, cy=0.0, close=True):
        """Turns a profile [(radius, z), ...] round the upright axis at (cx, cy), from angle a0 to a1 (0 = +X, 90 = +Y).
        A part turn gets flat end faces when the profile is a closed loop (close)."""
        full = abs(a1 - a0) >= 359.9; m = n if full else n + 1; b = len(self.V); k = len(profile)
        for i in range(m):
            a = np.radians(a0 + (a1 - a0) * i / n)
            for r, z in profile: self.V.append((cx + r * np.cos(a), cy + r * np.sin(a), z))
        for i in range(n):
            i2 = (i + 1) % m
            for j in range(k if close else k - 1):
                j2 = (j + 1) % k
                self.quad(b + i * k + j, b + i2 * k + j, b + i2 * k + j2, b + i * k + j2)
        if not full and close:
            for i, flip in ((0, False), (n, True)):
                c = len(self.V); pts = [self.V[b + i * k + j] for j in range(k)]; self.V.append(tuple(np.mean(pts, axis=0)))
                for j in range(k):
                    j2 = (j + 1) % k; self.F.append((c, b + i * k + j2, b + i * k + j) if not flip else (c, b + i * k + j, b + i * k + j2))
    def cyl(self, x, y, z0, z1, r, n=20): self.lathe([(0.01, z0), (r, z0), (r, z1), (0.01, z1)], n=n, cx=x, cy=y)
    def tube(self, pts, r, n=10, ribs=0.0, steps=6):
        """A round pipe along a smooth curve through pts; ribs > 0 makes it a ribbed hose."""
        pts = np.array(pts, float); path = []
        for i in range(len(pts) - 1):
            p0 = pts[max(i - 1, 0)]; p1 = pts[i]; p2 = pts[i + 1]; p3 = pts[min(i + 2, len(pts) - 1)]
            for t in np.linspace(0, 1, steps, endpoint=False):
                path.append(0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (-p0 + 3 * p1 - 3 * p2 + p3) * t ** 3))
        path.append(pts[-1]); path = np.array(path); b = len(self.V); up = np.array([0.0, 0.0, 1.0]); m = len(path)
        for i in range(m):
            d = path[min(i + 1, m - 1)] - path[max(i - 1, 0)]; d /= np.linalg.norm(d)
            u = np.cross(d, up); u = np.cross(d, [1.0, 0.0, 0.0]) if np.linalg.norm(u) < 0.1 else u; u /= np.linalg.norm(u); v = np.cross(d, u)
            rr = r * (1.0 + ribs * (0.5 + 0.5 * np.cos(i * np.pi)))
            for j in range(n):
                a = 2 * np.pi * j / n; self.V.append(tuple(path[i] + rr * (np.cos(a) * u + np.sin(a) * v)))
        for i in range(m - 1):
            for j in range(n):
                j2 = (j + 1) % n; self.quad(b + i * n + j, b + (i + 1) * n + j, b + (i + 1) * n + j2, b + i * n + j2)
    def save(self, name):
        with open(os.path.join(OUT, name + ".obj"), "w") as f:
            f.write("o %s\n" % name)
            for v in self.V: f.write("v %.3f %.3f %.3f\n" % tuple(v))
            for v in self.V: f.write("vt %.4f %.4f\n" % ((v[1] + 200.0) / 400.0, v[2] / 400.0))
            for a, b, c in self.F: f.write("f %d/%d %d/%d %d/%d\n" % (a + 1, a + 1, b + 1, b + 1, c + 1, c + 1))
        print(name, len(self.V), "points")
def polar(r, deg, z): return (CX + r * np.cos(np.radians(deg)), r * np.sin(np.radians(deg)), z)

# the stepped base, with bolts round the step and four cable trunks running out across the floor
m = Mesh(); m.lathe([(0.01, 0), (156, 0), (156, 10), (146, 20), (146, 28), (132, 36), (132, 42), (0.01, 42)])
for i in range(16): a = i * 22.5 + 11.25; x, y, _ = polar(139, a, 0); m.cyl(x, y, 28, 33, 4.5, 6)
for a in (-55, 55): x, y, _ = polar(175, a, 0); m.box(CX + 100, CX + 215, y - 9 if a > 0 else y - 9, y + 9, 0, 9, yaw=a * 0.35)
m.save("SM_CryoPod_Base")
m = Mesh(); m.lathe([(146.5, 21.5), (148.5, 21.5), (148.5, 26.5), (146.5, 26.5)]); m.lathe([(70, 42.2), (76, 42.2), (76, 44.5), (70, 44.5)]); m.save("SM_CryoPod_BaseGlow")
# the shell behind the suit: the back half of a drum, ribbed outside
m = Mesh(); m.lathe([(113, 42), (124, 42), (124, 288), (113, 288)], 92, 268, 32)
for a in range(100, 261, 20):
    x, y, _ = polar(126, a, 0); m.box(x - 5, x + 5, y - 7, y + 7, 42, 288, yaw=a, about=(x, y))
for z in (70, 165, 260): m.lathe([(124, z - 6), (129, z - 6), (129, z + 6), (124, z + 6)], 92, 268, 32)
m.save("SM_CryoPod_Shell")
# light strips on the inside of the shell
m = Mesh()
for a in (140, 180, 220): x, y, _ = polar(111.5, a, 0); m.box(x - 1.5, x + 1.5, y - 4, y + 4, 60, 270, yaw=a, about=(x, y))
m.save("SM_CryoPod_Strips")
# the glass, and its frame (both slide down into the base when the pod opens)
m = Mesh(); m.lathe([(116, 42), (118.5, 42), (118.5, 286), (116, 286)], -88, 88, 32); m.save("SM_CryoPod_Canopy")
m = Mesh()
for z in (48, 282): m.lathe([(118, z - 5), (123, z - 5), (123, z + 5), (118, z + 5)], -90, 90, 32)
for a in (-90, 90): x, y, _ = polar(120.5, a, 0); m.box(x - 3, x + 3, y - 4.5, y + 4.5, 43, 287, yaw=a, about=(x, y))
m.save("SM_CryoPod_CanopyFrame")
# four heavy lock clamps over the canopy's lower edge (gone when the pod is unlocked)
m = Mesh()
for a in (-66, -22, 22, 66): x, y, _ = polar(127, a, 0); m.box(x - 7, x + 9, y - 11, y + 11, 36, 64, yaw=a, about=(x, y)); m.box(x + 9, x + 13, y - 6, y + 6, 44, 58, yaw=a, about=(x, y))
m.save("SM_CryoPod_Locks")
# the cap: a vented dome with a coolant drum and aerial on top
m = Mesh(); m.lathe([(0.01, 288), (128, 288), (136, 296), (136, 318), (120, 334), (82, 346), (40, 351), (0.01, 351)])
for i in range(12): a = i * 30 + 15; x, y, _ = polar(103, a, 0); m.box(x - 15, x + 15, y - 2.2, y + 2.2, 334, 349, yaw=a, about=(x, y))
m.cyl(CX - 20, 0, 351, 384, 36, 24); m.cyl(CX - 20, 0, 384, 390, 30, 24); m.cyl(CX + 38, -30, 351, 420, 2.2, 8); m.cyl(CX + 38, -30, 420, 426, 5, 8)
m.lathe([(136, 302), (139.5, 302), (139.5, 312), (136, 312)])
m.save("SM_CryoPod_Cap")
m = Mesh(); m.lathe([(136.4, 304.5), (140.2, 304.5), (140.2, 309.5), (136.4, 309.5)], -70, 70, 24); m.save("SM_CryoPod_CapGlow")
# two coolant tanks, one each side, with bands and a gauge box
m = Mesh()
for s in (-1, 1):
    x, y = CX - 28, s * 164
    m.lathe([(0.01, 12), (24, 12), (28, 22), (28, 222), (22, 238), (10, 246), (0.01, 247)], n=24, cx=x, cy=y)
    for z in (60, 130, 200): m.lathe([(28, z - 4), (30.5, z - 4), (30.5, z + 4), (28, z + 4)], n=24, cx=x, cy=y)
    m.box(x + 26, x + 38, y - 10, y + 10, 118, 146); m.cyl(x, y, 0, 12, 30, 16)
m.save("SM_CryoPod_Tanks")
# pipes: tanks up to the cap, and three ribbed hoses from the cap back into the wall
m = Mesh()
for s in (-1, 1):
    x, y = CX - 28, s * 164
    m.tube([(x, y, 244), (x, y, 300), (x + 6, s * 150, 330), (x + 12, s * 118, 338), (x + 14, s * 92, 336)], 6.5, 10)
    m.tube([(x + 20, y, 60), (x + 60, s * 160, 40), (CX + 60, s * 148, 30), (CX + 70, s * 128, 34)], 4.5, 8)
m.save("SM_CryoPod_Pipes")
m = Mesh()
for y0, z0, z1 in ((-46, 366, 420), (0, 388, 455), (46, 366, 420)):
    m.tube([(CX - 20, y0 * 0.5, z0), (CX - 50, y0 * 0.8, z0 + 26), (55, y0, z1), (22, y0, z1 + 6), (0, y0, z1 + 2)], 7.5, 10, ribs=0.22, steps=10)
m.save("SM_CryoPod_Hoses")
# what holds the suit: a foot plate and two shoulder clamps reaching in from the shell
m = Mesh(); m.lathe([(0.01, 42), (68, 42), (68, 46), (0.01, 46)], n=32)
for s in (-1, 1): m.box(CX - 112, CX - 30, s * 46 - 5, s * 46 + 5, 226, 236); m.box(CX - 34, CX - 22, s * 46 - 12, s * 46 + 12, 216, 246); m.box(CX - 112, CX - 100, s * 46 - 9, s * 46 + 9, 205, 257)
m.save("SM_CryoPod_Cradle")
# the control stand at the front right, with a slanted screen
SX, SY = CX + 150, -178
m = Mesh(); m.box(SX - 12, SX + 12, SY - 16, SY + 16, 0, 96); m.box(SX - 20, SX + 20, SY - 24, SY + 24, 0, 6)
b = len(m.V); m.V += [(SX - 20, SY - 30, 96), (SX + 24, SY - 30, 88), (SX + 24, SY + 30, 88), (SX - 20, SY + 30, 96), (SX - 20, SY - 30, 122), (SX + 24, SY - 30, 96), (SX + 24, SY + 30, 96), (SX - 20, SY + 30, 122)]
for q in ((0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (3, 7, 6, 2), (0, 4, 7, 3), (1, 2, 6, 5)): m.quad(b + q[0], b + q[1], b + q[2], b + q[3])
m.save("SM_CryoPod_Console")
m = Mesh(); b = 0; n = np.array([26.0, 0.0, 44.0]); n /= np.linalg.norm(n); off = n * 0.6
P = [(SX - 17, SY - 26, 120.3), (SX + 21, SY - 26, 97.9), (SX + 21, SY + 26, 97.9), (SX - 17, SY + 26, 120.3)]
m.V = [tuple(np.array(p) + off) for p in P]; m.F = [(0, 1, 2), (0, 2, 3)]
with open(os.path.join(OUT, "SM_CryoPod_Screen.obj"), "w") as f:
    f.write("o SM_CryoPod_Screen\n")
    for v in m.V: f.write("v %.3f %.3f %.3f\n" % v)
    for t in ((0, 1), (0, 0), (1, 0), (1, 1)): f.write("vt %d %d\n" % t)
    f.write("f 1/1 2/2 3/3\nf 1/1 3/3 4/4\n")
print("SM_CryoPod_Screen 4 points")
