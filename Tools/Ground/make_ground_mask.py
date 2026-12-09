"""Draws the open-world ground mask from the road lines and house positions.
R = asphalt, G = concrete (sidewalks, house pads, front paths), B = painted road lines.
Also writes a tileable blotch texture used to break up the grass colour."""
import math, sys, numpy as np
from PIL import Image, ImageDraw, ImageFilter
ROOT = sys.argv[1]
X0, Y0, SIZE, N = -77348.8, -65727.6, 69552.0, 4096
K = N / SIZE
ASPHALT, WALK_OUT, LINE_W, DASH, GAP = 700.0, 985.0, 44.0, 300.0, 340.0
def px(p): return ((p[0] - X0) * K, (p[1] - Y0) * K)
roads = []
for line in open(ROOT + "/Saved/ClaudeBridge/outbox/roads.txt"):
    parts = line.strip().split("|")
    if len(parts) < 4: continue
    roads.append([tuple(float(v) for v in p.split(",")[:2]) for p in parts[3].split(";")])
ends = [r[0] for r in roads] + [r[-1] for r in roads]
def degree(p): return sum(1 for q in ends if math.dist(p, q) < 80)
junctions = [p for p in ends if degree(p) >= 3]
def thick(draw, pts, width_cm, fill=255):
    w = max(1, int(round(width_cm * K)))
    draw.line([px(p) for p in pts], fill=fill, width=w, joint="curve")
    r = w / 2.0
    for p in (pts[0], pts[-1]):
        x, y = px(p); draw.ellipse([x - r, y - r, x + r, y + r], fill=fill)
R = Image.new("L", (N, N), 0); G = Image.new("L", (N, N), 0); B = Image.new("L", (N, N), 0)
dR, dG, dB = ImageDraw.Draw(R), ImageDraw.Draw(G), ImageDraw.Draw(B)
for r in roads:
    thick(dG, r, WALK_OUT * 2); thick(dR, r, ASPHALT * 2)
# centre dashes, kept clear of junctions
for r in roads:
    t, on, prev = 0.0, True, r[0]
    acc = []
    def dense(pts, step=40.0):
        out = [pts[0]]
        for a, b in zip(pts, pts[1:]):
            d = math.dist(a, b); n = max(1, int(d / step))
            out += [(a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n) for i in range(1, n + 1)]
        return out
    run, dist = [], 0.0
    pts = dense(r)
    for a, b in zip(pts, pts[1:]):
        dist += math.dist(a, b)
        phase = dist % (DASH + GAP)
        clear = all(math.dist(b, j) > 1150 for j in junctions)
        if phase < DASH and clear: run.append(b)
        else:
            if len(run) > 1: dB.line([px(p) for p in run], fill=255, width=max(2, int(round(LINE_W * K))))
            run = []
    if len(run) > 1: dB.line([px(p) for p in run], fill=255, width=max(2, int(round(LINE_W * K))))
def nearest_on_road(x, y):
    best = None
    for pts in roads:
        for (ax, ay), (bx, by) in zip(pts, pts[1:]):
            dx, dy = bx - ax, by - ay; L = dx * dx + dy * dy
            t = 0.0 if L == 0 else max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / L))
            qx, qy = ax + dx * t, ay + dy * t; d = (qx - x) ** 2 + (qy - y) ** 2
            if best is None or d < best[0]: best = (d, qx, qy)
    return best[1], best[2], math.sqrt(best[0])
n = 0
for line in open(ROOT + "/Saved/ClaudeBridge/outbox/ground_things.txt"):
    cls, label, o, e, yaw = line.strip().split("|")
    if not (cls.startswith("BP_GenericHouse") or cls.startswith("BP_FentonWorks")): continue
    ox, oy, _ = (float(v) for v in o.split(",")); ex, ey, _ = (float(v) for v in e.split(","))
    if not (X0 < ox < X0 + SIZE and Y0 < oy < Y0 + SIZE): continue
    pad = 90.0
    (x0, y0), (x1, y1) = px((ox - ex - pad, oy - ey - pad)), px((ox + ex + pad, oy + ey + pad))
    dG.rectangle([x0, y0, x1, y1], fill=255)
    rx, ry, d = nearest_on_road(ox, oy)
    if d < 6000: thick(dG, [(ox, oy), (rx, ry)], 260.0)
    n += 1
# asphalt wins over concrete where they overlap
Ra, Ga, Ba = np.array(R), np.array(G), np.array(B)
Ga[Ra > 127] = 0
img = Image.merge("RGB", [Image.fromarray(Ra), Image.fromarray(Ga), Image.fromarray(Ba)]).filter(ImageFilter.GaussianBlur(0.7))
img.save(ROOT + "/SourceAssets/Ground/T_GroundMask.png")
# tileable blotches
M = 1024; rng = np.random.default_rng(7)
yy, xx = np.mgrid[0:M, 0:M] / M * 2 * np.pi
acc = np.zeros((M, M))
for _ in range(60):
    fx, fy = rng.integers(-6, 7), rng.integers(-6, 7)
    if fx == 0 and fy == 0: continue
    acc += np.cos(fx * xx + fy * yy + rng.uniform(0, 2 * np.pi)) / (1.0 + math.hypot(fx, fy)) ** 1.2
acc = (acc - acc.min()) / (acc.max() - acc.min())
Image.fromarray((acc * 255).astype(np.uint8)).save(ROOT + "/SourceAssets/Ground/T_GroundBlotch.png")
print("roads", len(roads), "junctions", len(junctions), "houses", n, "asphalt %.1f%% concrete %.1f%% lines %.2f%%" % ((Ra > 127).mean() * 100, (Ga > 127).mean() * 100, (Ba > 127).mean() * 100))
img.resize((1024, 1024)).save(ROOT + "/Saved/ClaudeBridge/tmp/ground_mask_preview.png")
