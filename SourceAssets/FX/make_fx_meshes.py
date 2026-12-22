"""Writes simple effect meshes as OBJ (centimetres, Z up) into SourceAssets/FX/obj. Run with python3.
  SM_IceBlock        a chunky faceted ice crystal about 100 cm across (centred), flat-shaded facets
  SM_EmberBurstRing  a thin upright band, 50 cm radius (scaled out by code as Ember's burst rings grow)"""
import math, os, random
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "obj"); os.makedirs(OUT, exist_ok=True)

def save(name, tris, smooth_points=None):
    with open(os.path.join(OUT, name + ".obj"), "w") as f:
        f.write("o %s\n" % name)
        n = 0
        for t in tris:
            for v in t: f.write("v %.3f %.3f %.3f\n" % v)
            for v in t: f.write("vt %.4f %.4f\n" % ((v[0] + 50) / 100.0, (v[2] + 50) / 100.0))
            f.write("f %d/%d %d/%d %d/%d\n" % (n + 1, n + 1, n + 2, n + 2, n + 3, n + 3)); n += 3
    print(name, len(tris), "triangles")

# ---- ice: an eight-sided crystal block with uneven bevelled top and bottom; every triangle has its own corners,
#      so the facets stay sharp (flat shading)
random.seed(7)
K = 8; rings = []
for z, r in ((-50, 34), (-38, 50), (38, 50), (50, 30)):
    ring = []
    for i in range(K):
        a = 2 * math.pi * i / K + random.uniform(-0.12, 0.12)
        rr = r + random.uniform(-6, 6)
        ring.append((rr * math.cos(a), rr * math.sin(a), z + random.uniform(-5, 5)))
    rings.append(ring)
bot = (random.uniform(-5, 5), random.uniform(-5, 5), -56.0); top = (random.uniform(-5, 5), random.uniform(-5, 5), 57.0)
tris = []
for i in range(K):
    j = (i + 1) % K
    for a, b in ((0, 1), (1, 2), (2, 3)):
        p, q, r_, s = rings[a][i], rings[a][j], rings[b][j], rings[b][i]
        tris += [(p, q, r_), (p, r_, s)]
    tris.append((bot, rings[0][j], rings[0][i]))
    tris.append((top, rings[3][i], rings[3][j]))
save("SM_IceBlock", tris)

# ---- Ember's burst ring: a band 2 cm thick and 8 cm tall at radius 50, open to both sides
N = 96; ri, ro, h = 49.0, 51.0, 4.0
tris = []
for i in range(N):
    a0 = 2 * math.pi * i / N; a1 = 2 * math.pi * (i + 1) / N
    def P(r, a, z): return (r * math.cos(a), r * math.sin(a), z)
    for r, flip in ((ro, False), (ri, True)):
        p, q, r_, s = P(r, a0, -h), P(r, a1, -h), P(r, a1, h), P(r, a0, h)
        tris += [(p, r_, q), (p, s, r_)] if flip else [(p, q, r_), (p, r_, s)]
    for z, flip in ((h, False), (-h, True)):
        p, q, r_, s = P(ri, a0, z), P(ro, a0, z), P(ro, a1, z), P(ri, a1, z)
        tris += [(p, r_, q), (p, s, r_)] if flip else [(p, q, r_), (p, r_, s)]
save("SM_EmberBurstRing", tris)
