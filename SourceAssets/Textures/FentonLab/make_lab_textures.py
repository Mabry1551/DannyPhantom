"""Redraws the hand-painted Fenton lab textures as sharp industrial panels. Each keeps the original's seam layout (so it lands on
the same places of the model) and its exact base colour. Writes <name>_D (colour), _N (normal, DirectX) and _R (roughness) PNGs."""
import sys, math, numpy as np, cv2
OUT = sys.argv[1] if len(sys.argv) > 1 else "."
f32 = np.float32

class Tex:
    def __init__(s, name, w, h, col, size, seed):
        s.name, s.w, s.h, s.N = name, w, h, size; s.col = np.array([int(col[i:i+2], 16) for i in (0, 2, 4)], f32) / 255
        s.sx, s.sy = size / w, size / h; s.k = (s.sx + s.sy) / 2                      # pixels per unit of the original drawing
        s.rng = np.random.default_rng(seed); n = (size, size)
        s.seam = np.full(n, 1e3, f32); s.H = np.zeros(n, f32); s.mul = np.ones(n, f32); s.R = np.zeros(n, f32); s.over = []; s.segs = []; s.rv = []
    def win(s, x0, y0, x1, y1, m):
        a, b = max(0, int((x0 - m) * s.sx)), min(s.N, int((x1 + m) * s.sx) + 1); c, d = max(0, int((y0 - m) * s.sy)), min(s.N, int((y1 + m) * s.sy) + 1)
        X, Y = np.meshgrid((np.arange(a, b, dtype=f32) + .5) / s.sx, (np.arange(c, d, dtype=f32) + .5) / s.sy); return (slice(c, d), slice(a, b)), X, Y
    def dseg(s, X, Y, p, q):
        dx, dy = q[0] - p[0], q[1] - p[1]; L = dx * dx + dy * dy or 1e-6; t = np.clip(((X - p[0]) * dx + (Y - p[1]) * dy) / L, 0, 1)
        return np.hypot(X - p[0] - t * dx, Y - p[1] - t * dy)
    def line(s, *pts, rivets=1, gap=19.0, off=7.0, r=2.7):
        for p, q in zip(pts, pts[1:]):
            W, X, Y = s.win(min(p[0], q[0]), min(p[1], q[1]), max(p[0], q[0]), max(p[1], q[1]), 14); s.seam[W] = np.minimum(s.seam[W], s.dseg(X, Y, p, q)); s.segs.append((p, q))
            if rivets:
                L = math.hypot(q[0] - p[0], q[1] - p[1]); n = max(1, round((L - 14) / gap)); ux, uy = (q[0] - p[0]) / L, (q[1] - p[1]) / L
                for side in ((1, -1) if rivets == 2 else (rivets,)):
                    for i in range(n + 1):
                        t = 8 + (L - 16) * i / n if L > 24 else L / 2; s.rv.append((p[0] + ux * t - uy * off * side, p[1] + uy * t + ux * off * side, r))
    def edges(s):                                  # half a seam on every border: plates end cleanly where the texture repeats
        W, H = s.w, s.h; s.line((0, 0), (W, 0), rivets=0); s.line((0, H), (W, H), rivets=0); s.line((0, 0), (0, H), rivets=0); s.line((W, 0), (W, H), rivets=0)
    def place_rivets(s):
        done = []
        for x, y, r in s.rv:
            if not (r + 1 < x < s.w - r - 1 and r + 1 < y < s.h - r - 1) or any(math.hypot(x - a, y - b) < 8.5 for a, b, _ in done): continue
            if min(float(s.dseg(np.array([x], f32), np.array([y], f32), p, q)[0]) for p, q in s.segs) < r + 1.4: continue
            done.append((x, y, r)); s.bolt(x, y, r)
    def bolt(s, x, y, r, tone=0.9):
        W, X, Y = s.win(x, y, x, y, r * 5); d = np.hypot(X - x, Y - y); aa = 0.6 / s.k
        ring = np.clip((r * 1.42 - d) / (r * .18) + .5, 0, 1); dome = np.sqrt(np.clip(1 - (d / r) ** 2, 0, 1)); m = np.clip((r - d) / aa + .5, 0, 1)
        s.H[W] += ring * .35 * (1 - m) + m * (.45 + dome * 1.7) * (r / 2.7)
        s.mul[W] *= 1 - .42 * np.exp(-((d - r * 1.05) / (r * .2)) ** 2)                 # dirt packed round the head
        lit = np.clip(.5 + (-(X - x) - (Y - y)) / (2.2 * r), 0, 1); s.mul[W] *= 1 + m * (tone * (.72 + .5 * lit) - 1 + .08)
        s.R[W] -= m * .16
        st = np.exp(-((X - x) / (r * .55)) ** 2) * np.clip((Y - y) / r, 0, 1) * np.exp(-np.clip(Y - y, 0, None) / (r * 2.0)); s.mul[W] *= 1 - .16 * st * (1 - m)
    def noise(s, fx, fy, oct=1):                   # smooth noise that repeats at the borders
        out = 0
        for o in range(oct):
            a, b = max(2, int(fx * 2 ** o)), max(2, int(fy * 2 ** o)); g = s.rng.standard_normal((b, a)).astype(f32); g = np.pad(g, 3, mode="wrap")
            big = cv2.resize(g, None, fx=s.N / a, fy=s.N / b, interpolation=cv2.INTER_CUBIC)
            px, py = round(3 * s.N / a), round(3 * s.N / b); out = out + big[py:py + s.N, px:px + s.N] / 2 ** o
        return out / max(1e-6, out.std())
    def rrect(s, x0, y0, x1, y1, r):
        W, X, Y = s.win(x0, y0, x1, y1, 10); qx = np.abs(X - (x0 + x1) / 2) - (x1 - x0) / 2 + r; qy = np.abs(Y - (y0 + y1) / 2) - (y1 - y0) / 2 + r
        return W, X, Y, np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r
    def plate(s, x0, y0, x1, y1, h, r=3, bevel=1.5, bolts=True, tone=1.0):      # raised (h > 0) or sunk plate
        W, X, Y, d = s.rrect(x0, y0, x1, y1, r); m = np.clip(-d / bevel, 0, 1); s.H[W] += h * m; s.mul[W] *= 1 - .4 * np.exp(-(d / .9) ** 2); s.mul[W] *= 1 + (tone - 1) * m
        if bolts:
            for x in (x0 + 7, x1 - 7):
                for y in (y0 + 7, y1 - 7): s.bolt(x, y, 2.3)
    def paint(s, x0, y0, x1, y1, r, col, rough=0, h=0, bevel=2.0, shade=True):   # an own-coloured part (handle, hinge, glass)
        W, X, Y, d = s.rrect(x0, y0, x1, y1, r); m = np.clip(-d * s.k + .5, 0, 1); prof = np.sqrt(np.clip(1 - (1 - np.clip(-d / bevel, 0, 1)) ** 2, 0, 1)); s.H[W] = s.H[W] * (1 - m) + m * (s.H[W] * .2 + h * prof)
        s.over.append((W, m, np.array(col, f32), prof if shade else None)); s.R[W] += m * rough
        W2, X, Y, d = s.rrect(x0 + 1.5, y0 + 3, x1 + 1.5, y1 + 3, r); s.mul[W2] *= 1 - .38 * np.clip(1 - d / 5, 0, 1) * (h > 0)
    def finish(s, wear=1.0, brushed=1.0, plates=True, base_rough=.5, nstr=1.0):
        d = s.seam; s.H -= 1.5 * np.clip(1 - d / 1.0, 0, 1) ** .7; s.H -= .5 * np.clip(1 - d / 3.2, 0, 1) ** 2             # groove and rolled edge
        s.mul *= 1 - .74 * np.clip(1.25 - d / .75, 0, 1); s.mul *= 1 - .16 * np.exp(-d / 4.5)
        if plates:
            _, lab = cv2.connectedComponents((d > .7).astype(np.uint8), connectivity=4); n = lab.max() + 1; s.mul *= (1 + s.rng.uniform(-.055, .055, n)).astype(f32)[lab]
        fine = s.noise(s.N // 3, s.N // 3); br = s.noise(90, s.N // 2) if brushed else 0; cloud = s.noise(4, 4, 4); mott = s.noise(28, 28, 3)
        s.mul *= 1 + .012 * fine + .014 * br * brushed + .035 * cloud * wear + .02 * mott * wear
        chip = np.clip(mott * .5 + fine * .12 - .55, 0, 1) * np.exp(-((d - 1.7) / .8) ** 2); s.mul *= 1 + .55 * np.clip(chip * 2.2, 0, 1) * wear                    # paint rubbed off along the edges
        scr = np.zeros((s.N, s.N), np.uint8)
        for _ in range(int(46 * wear)):
            x, y = s.rng.uniform(0, s.N, 2); a = s.rng.normal(.5, .5); L = s.rng.uniform(.015, .07) * s.N; cv2.line(scr, (int(x), int(y)), (int(x + L * math.cos(a)), int(y + L * math.sin(a))), int(s.rng.uniform(40, 120)), max(1, s.N // 2048), cv2.LINE_AA)
        sc = scr.astype(f32) / 255; s.mul *= 1 + .22 * sc; s.H -= .12 * sc; s.H += .018 * br * brushed + .05 * cloud
        C = s.col[None, None, :] * s.mul[..., None]
        for W, m, col, prof in s.over:
            sh = (.62 + .5 * prof)[..., None] if prof is not None else 1.0; C[W] = C[W] * (1 - m[..., None]) + col * sh * m[..., None]
        own = np.ones((s.N, s.N), bool)
        for W, m, *_ in s.over: own[W] &= m < .5
        for i in range(3): C[..., i] = np.where(own, C[..., i] * (s.col[i] / float(np.median(C[..., i][own]))), C[..., i])     # exactly the original colour overall
        gx = cv2.Sobel(s.H, cv2.CV_32F, 1, 0, ksize=3, scale=1 / 8, borderType=cv2.BORDER_REPLICATE) * s.sx; gy = cv2.Sobel(s.H, cv2.CV_32F, 0, 1, ksize=3, scale=1 / 8, borderType=cv2.BORDER_REPLICATE) * s.sy
        nx, ny = -gx * .75 * nstr, -gy * .75 * nstr; l = np.sqrt(nx * nx + ny * ny + 1); Nn = np.stack([nx / l, ny / l, 1 / l], -1)          # DirectX: green is down the picture
        R = np.clip(base_rough + s.R + .05 * cloud + .05 * mott - .12 * np.clip(chip * 2.2, 0, 1) + .25 * np.clip(1 - d / 1.2, 0, 1), .12, .95)
        sv = lambda t, a: cv2.imwrite(f"{OUT}/T_{s.name}_{t}.png", a, [cv2.IMWRITE_PNG_COMPRESSION, 4])
        sv("D", (np.clip(C, 0, 1)[..., ::-1] * 255 + .5).astype(np.uint8)); sv("N", ((Nn[..., ::-1] * .5 + .5) * 255 + .5).astype(np.uint8)); sv("R", (R * 255 + .5).astype(np.uint8)); print(s.name, s.N)

BL, TE, CAB = "5a5d7f", "3f857b", "62918e"; DARK = (.10, .11, .12); STEEL = (.30, .33, .35)
def walls():
    t = Tex("LabWall", 339, 302, BL, 4096, 1); t.edges()
    t.line((40, 0), (40, 53), (66, 76), (66, 165), rivets=-1); t.line((149, 0), (149, 165), rivets=-1); t.line((66, 165), (235, 165), rivets=-1); t.line((235, 165), (235, 41), rivets=0); t.line((235, 41), (339, 41)); t.line((85, 165), (85, 302), rivets=1); t.line((190, 165), (190, 302), rivets=-1); t.place_rivets(); t.finish()
    t = Tex("LabWallblue2", 339, 302, BL, 4096, 2); t.edges(); t.line((0, 127), (339, 127), rivets=-1); t.line((218, 0), (218, 127)); t.line((111, 127), (111, 302)); t.place_rivets(); t.finish()
    U = dict(gap=30.0, off=10.0, r=3.8)
    def top(t): t.edges(); t.line((416, 0), (416, 487), **U); t.line((0, 111), (98, 103), (132, 63), (416, 63), **U)
    for n, sd in (("LabWall1", 3), ("LabWall2", 4)):
        t = Tex(n, 552, 487, TE, 2048, sd); top(t); t.line((293, 293), (293, 129), (416, 129), **U); t.place_rivets(); t.plate(163, 293, 330, 412, 1.6, 4, 2)
        for i in range(5): t.plate(195, 318 + i * 15, 298, 325 + i * 15, -1.3, 3, 1.2, False, .55)                            # louvred vent
        if n == "LabWall2": t.plate(72, 172, 147, 233, 1.6, 4, 2, False); t.plate(105, 185, 134, 217, -1.2, 2, 1.2, False, .5); t.paint(114, 191, 125, 211, 2, (.62, .16, .13), -.1, 1.6); t.paint(86, 185, 93, 217, 3, STEEL, -.15, 1.5); [t.bolt(x, y, 1.9) for x in (78, 141) for y in (178, 227)]
        t.finish()
    t = Tex("LabWall3", 552, 487, TE, 2048, 5); top(t); t.line((98, 103), (98, 405), rivets=-1, **U); t.line((0, 405), (148, 405), (148, 487), **U); t.line((148, 408), (416, 408), rivets=-1, **U); t.place_rivets(); t.finish()
    t = Tex("LabWall5", 552, 487, TE, 2048, 6); t.edges(); t.line((416, 0), (416, 487), **U); t.line((0, 108), (416, 108), **U); t.line((337, 108), (337, 189), (0, 189), rivets=-1, **U); t.line((107, 189), (107, 406), **U); t.line((0, 406), (143, 406), (143, 487), **U); t.line((297, 487), (297, 280), (552, 280), **U); t.line((107, 379), (143, 379), (143, 406), rivets=0); [t.bolt(404, y, 5.5) for y in (157, 191, 225)]; t.rv = [r for r in t.rv if not (385 < r[0] < 416 and 140 < r[1] < 240)]; t.place_rivets(); t.finish()
    t = Tex("MetalRivited", 537, 381, "333333", 2048, 7); t.edges(); t.line((131, 0), (131, 289), gap=44, off=14, r=5.2); t.line((0, 289), (537, 289), gap=62, off=12, r=5.2); t.place_rivets(); t.finish(wear=1.3)
def furniture():
    t = Tex("LabCabinets", 687, 426, CAB, 2048, 8); t.line((345, 0), (345, 426), rivets=0)
    for a, b in ((0, 345), (345, 687)): t.plate(a + 34, 34, b - 34, 392, -1.5, 8, 3, False, .97); [t.bolt(x, y, 3.4) for x in (a + 17, b - 17) for y in (17, 409)]
    for x0, x1 in ((-14, 14), (673, 701)):
        for y0, y1 in ((32, 78), (352, 398)): t.paint(x0, y0, x1, y1, 4, STEEL, -.1, 2.2)
    for x in (311, 370): t.paint(x, 292, x + 10, 402, 5, DARK, -.2, 4, 5); [t.bolt(x + 5, y, 2.6, .5) for y in (300, 394)]
    t.finish(wear=.7)
    t = Tex("LabDrawers", 687, 426, CAB, 2048, 9)
    for y0, y1 in ((43, 215), (232, 404)):
        t.line((50, y0), (640, y0), (640, y1), (50, y1), (50, y0), rivets=0); t.plate(66, y0 + 15, 624, y1 - 15, -1.3, 7, 3, False, .97); c = (y0 + y1) / 2 - 2; t.paint(256, c - 6, 416, c + 6, 6, DARK, -.2, 4, 6); [t.bolt(x, y, 3) for x in (58, 632) for y in (y0 + 8, y1 - 8)]
    [t.bolt(x, y, 3.4) for x in (22, 665) for y in (20, 223, 408)]; t.finish(wear=.7)
def brick():
    t = Tex("LabTexturueBrick", 552, 487, "142a2a", 2048, 10); R, C = 14, 8; bh, bw = 487 / R, 552 / C; Y, X = np.mgrid[0:t.N, 0:t.N].astype(f32); X = X / t.sx; Y = Y / t.sy; wob = t.noise(40, 40, 2)
    r = np.floor(Y / bh); xo = X + (r % 2) * bw / 2; c = np.floor(xo / bw); dx = np.minimum(xo % bw, bw - xo % bw); dy = np.minimum(Y % bh, bh - Y % bh); d = np.minimum(dx, dy) + wob * .35
    m = np.clip((d - 1.8) / 1.6, 0, 1); tone = t.rng.uniform(-.17, .17, (R, C)).astype(f32)[r.astype(int) % R, c.astype(int) % C]; g = t.noise(t.N // 5, t.N // 5) * .5 + t.noise(120, 120, 2) * .5
    t.H = 2.4 * m + .16 * g + tone * 1.5; t.mul = (.52 + .5 * m) * (1 + tone * m) * (1 + .07 * g); t.finish(wear=.5, brushed=0, plates=False, base_rough=.82)
def display():
    t = Tex("LabTexturueBrokenDisplay", 552, 487, "26514f", 2048, 11); t.edges(); t.plate(145, 69, 417, 367, 2.2, 8, 4); [t.bolt(x, y, 5) for x in (163, 399) for y in (87, 218, 349)]
    x0, y0, x1, y1 = 181, 117, 387, 334; W, X, Y, d = t.rrect(x0, y0, x1, y1, 6); hx, hy = 262, 205; rr = np.hypot(X - hx, Y - hy); an = np.arctan2(Y - hy, X - hx); rays = np.sort(t.rng.uniform(-math.pi, math.pi, 17)); crack = np.zeros_like(X); idx = np.searchsorted(rays, an) % 17
    for i, a in enumerate(rays):
        w = .035 * np.sin(rr / 9 + i * 2) + .02 * np.sin(rr / 3.7 + i); da = np.angle(np.exp(1j * (an - a - w))); crack = np.maximum(crack, np.exp(-(np.abs(da) * rr / .55) ** 2) * (rr < t.rng.uniform(90, 260)))
    lo, hi = rays[(idx - 1) % 17], rays[idx]; mid = np.angle(np.exp(1j * lo) + np.exp(1j * hi)); chord = rr * np.cos(an - mid)
    for q in (16, 34, 60, 95): crack = np.maximum(crack, np.exp(-((chord - q - t.rng.uniform(-5, 5, 17).astype(f32)[idx] * q / 40) / .5) ** 2) * .85)
    gone = (chord < 30 * (.5 + t.rng.random(17).astype(f32)[idx])); shard = t.rng.uniform(.75, 1.5, (17, 5)).astype(f32)[idx, np.digitize(chord, (16, 34, 60, 95))]; tilt = t.rng.uniform(-.05, .05, (17, 5)).astype(f32)[idx, np.digitize(chord, (16, 34, 60, 95))]
    glass = np.array([.035, .10, .10], f32) * (shard * (1.25 - .5 * (Y - y0) / (y1 - y0)))[..., None]; streak = np.clip(1 - np.abs((X - x0) + (Y - y0) * .7 - 95) / 22, 0, 1) * .055; glass = glass + (streak * ~gone)[..., None]; glass[gone] = (.012, .014, .016)
    for i in range(5):
        yy = hy - 14 + i * 7; glass[(np.abs(Y - yy - 2 * np.sin(X / 6 + i)) < .9) & gone] = [(.35, .1, .08), (.1, .3, .16), (.36, .3, .1), (.12, .2, .4), (.3, .3, .32)][i]
    glass = glass + (crack * ~gone * .42)[..., None] * np.array([.75, 1, .97], f32); m = np.clip(-d * t.k + .5, 0, 1); t.H[W] = t.H[W] * (1 - m) + m * (-1.2 - 1.6 * gone + X * tilt * ~gone - .3 * crack); t.R[W] += m * np.where(gone, .2, -.36); t.mul[W] *= 1 - .5 * np.exp(-(d / 1.5) ** 2)
    t.over.append((W, m, glass, None)); t.finish(wear=1.2)
walls(); furniture(); brick(); display()
