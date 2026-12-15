"""Makes the simple models for the furniture in Casper High, and the text file that puts them in the school.

From the project folder:   python Tools/SchoolModels/make_school_models.py
It writes  GameEdits/Models/School/School_<Name>.glb   (one small model file per kind of furniture)
and        GameEdits/Maps/Casper_High/School models.txt   (only if that file is not there yet; add --text to rewrite it).
Game Edits imports the model files the next time the editor is open (see GameEdits/START HERE.txt).

The models are built from plain boxes, tubes and balls in flat colours, at the exact sizes of the grey blocks the
school was first built from (Tools/ClaudeBridgeLib/school_b_furniture.py), so each one stands where its block stood.
Nothing here needs Unreal or any extra Python package.

How a model is laid out (so Game Edits can tell its front from its back without being told):
  * measured in centimetres, Z up
  * a model with a front (a locker, a desk) has its back face on X = 0, its front towards +X, its middle on Y = 0
  * a model with no front (a table, a bench) is centred on X = 0, Y = 0
  * every model stands on Z = 0
The file itself is glTF (Y up, metres): a point (x, y, z) here is written as (x, z, y) / 100.
"""
import json
import math
import os
import random
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.normpath(os.path.join(HERE, "..", ".."))
OUT = os.path.join(PROJECT, "GameEdits", "Models", "School")
TEXT = os.path.join(PROJECT, "GameEdits", "Maps", "Casper_High", "School models.txt")

# name: (colour as the eye sees it, roughness, metal)
COLOURS = {
    "Locker": ("4F86A6", 0.55, 0.3), "LockerDoor": ("5E97B8", 0.5, 0.3), "Dark": ("2B333A", 0.8, 0.0),
    "Silver": ("C8CCD0", 0.35, 0.9), "Steel": ("B4BBC1", 0.4, 0.8), "MetalDark": ("5F676E", 0.5, 0.7),
    "Paper": ("F1EEE2", 0.9, 0.0), "White": ("ECECEC", 0.7, 0.0), "Black": ("1E1E1E", 0.6, 0.0),
    "Wood": ("9A6B3F", 0.75, 0.0), "WoodDark": ("6E4A2A", 0.8, 0.0), "DeskTop": ("D0AE7C", 0.6, 0.0),
    "Chalk": ("2F5D45", 0.95, 0.0), "Cork": ("B98B5E", 0.95, 0.0), "Red": ("B3202A", 0.7, 0.0),
    "Gold": ("D9A520", 0.3, 0.9), "Blue": ("2F5DA8", 0.7, 0.0), "Green": ("3E7D4B", 0.7, 0.0),
    "Yellow": ("E8C22A", 0.6, 0.0), "YellowDark": ("C29A12", 0.6, 0.0), "Purple": ("6B4A8C", 0.7, 0.0),
    "Orange": ("E3661B", 0.65, 0.0), "Cardboard": ("B58B58", 0.9, 0.0), "Fabric": ("8C3B3B", 0.95, 0.0),
    "FabricLight": ("A65050", 0.95, 0.0), "FabricDark": ("6A2A2A", 0.95, 0.0), "Blanket": ("5FA7A0", 0.95, 0.0),
    "Screen": ("9FD8FF", 0.2, 0.0), "GhostScreen": ("39FF6A", 0.2, 0.0), "Beige": ("D8CFB8", 0.6, 0.0),
    "Mirror": ("C9DDE6", 0.1, 0.8), "Seat": ("3F5E8C", 0.6, 0.0), "Water": ("7FA3B5", 0.2, 0.0),
    "Glass": ("DCEFF5", 0.15, 0.0),
}
BOOKS = ("Red", "Blue", "Green", "Yellow", "Purple", "WoodDark", "Paper", "Orange")


# ---------------------------------------------------------------------------------------------- building blocks

class Model(object):
    def __init__(self, name):
        self.name = name
        self.faces = []            # (colour, [points], normal)

    def poly(self, colour, points, outward):
        """A flat face. outward is any arrow pointing roughly away from the solid; the true normal is worked out."""
        a, b, c = points[0], points[1], points[2]
        u = (b[0] - a[0], b[1] - a[1], b[2] - a[2])
        v = (c[0] - a[0], c[1] - a[1], c[2] - a[2])
        n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
        length = math.sqrt(n[0] ** 2 + n[1] ** 2 + n[2] ** 2)
        if length < 1e-9:
            return
        n = (n[0] / length, n[1] / length, n[2] / length)
        if n[0] * outward[0] + n[1] * outward[1] + n[2] * outward[2] < 0:
            n = (-n[0], -n[1], -n[2])
        self.faces.append((colour, [tuple(float(q) for q in p) for p in points], n))

    def box(self, x0, x1, y0, y1, z0, z1, colour):
        x0, x1 = min(x0, x1), max(x0, x1)
        y0, y1 = min(y0, y1), max(y0, y1)
        z0, z1 = min(z0, z1), max(z0, z1)
        if x1 - x0 < 1e-6 or y1 - y0 < 1e-6 or z1 - z0 < 1e-6:
            return
        self.poly(colour, [(x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1)], (1, 0, 0))
        self.poly(colour, [(x0, y0, z0), (x0, y1, z0), (x0, y1, z1), (x0, y0, z1)], (-1, 0, 0))
        self.poly(colour, [(x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)], (0, 1, 0))
        self.poly(colour, [(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)], (0, -1, 0))
        self.poly(colour, [(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)], (0, 0, 1))
        self.poly(colour, [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)], (0, 0, -1))

    def tube(self, cx, cy, r, z0, z1, colour, sides=10, r_top=None):
        """An upright tube (r_top makes it a cone or a cup)."""
        r_top = r if r_top is None else r_top
        ring0 = [(cx + r * math.cos(2 * math.pi * i / sides), cy + r * math.sin(2 * math.pi * i / sides), z0) for i in range(sides)]
        ring1 = [(cx + r_top * math.cos(2 * math.pi * i / sides), cy + r_top * math.sin(2 * math.pi * i / sides), z1) for i in range(sides)]
        for i in range(sides):
            j = (i + 1) % sides
            mid = 2 * math.pi * (i + 0.5) / sides
            self.poly(colour, [ring0[i], ring0[j], ring1[j], ring1[i]], (math.cos(mid), math.sin(mid), 0))
        if r > 1e-6:
            self.poly(colour, ring0, (0, 0, -1))
        if r_top > 1e-6:
            self.poly(colour, ring1, (0, 0, 1))

    def ball(self, cx, cy, cz, r, colour, around=8, rings=5):
        def at(i, k):
            lat = math.pi * k / rings - math.pi / 2
            lon = 2 * math.pi * i / around
            return (cx + r * math.cos(lat) * math.cos(lon), cy + r * math.cos(lat) * math.sin(lon), cz + r * math.sin(lat))
        for k in range(rings):
            for i in range(around):
                pts = [at(i, k), at(i + 1, k), at(i + 1, k + 1), at(i, k + 1)]
                if k == 0:
                    pts = [pts[0], pts[2], pts[3]]
                elif k == rings - 1:
                    pts = [pts[0], pts[1], pts[2]]
                mx = sum(p[0] for p in pts) / len(pts) - cx
                my = sum(p[1] for p in pts) / len(pts) - cy
                mz = sum(p[2] for p in pts) / len(pts) - cz
                self.poly(colour, pts, (mx, my, mz))

    def turn(self):
        """Quarter turn about the upright axis: what ran along X now runs along Y."""
        self.faces = [(c, [(-p[1], p[0], p[2]) for p in pts], (-n[1], n[0], n[2])) for c, pts, n in self.faces]

    def bounds(self):
        xs = [p[0] for _, pts, _ in self.faces for p in pts]
        ys = [p[1] for _, pts, _ in self.faces for p in pts]
        zs = [p[2] for _, pts, _ in self.faces for p in pts]
        return (min(xs), min(ys), min(zs)), (max(xs), max(ys), max(zs))

    def settle(self, fronted):
        """Back face on X = 0 (or centred, for a model with no front), middle on Y = 0, standing on Z = 0."""
        lo, hi = self.bounds()
        dx = -lo[0] if fronted else -(lo[0] + hi[0]) / 2.0
        dy = -(lo[1] + hi[1]) / 2.0
        dz = -lo[2]
        self.faces = [(c, [(p[0] + dx, p[1] + dy, p[2] + dz) for p in pts], n) for c, pts, n in self.faces]


def srgb_to_linear(hex6):
    out = []
    for i in (0, 2, 4):
        v = int(hex6[i:i + 2], 16) / 255.0
        out.append(v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4)
    return out


def write_glb(model, path):
    """One mesh, one part per colour. Points go out as (x, z, y) / 100; each triangle is wound to agree with its normal."""
    def g(p):
        return (p[0] / 100.0, p[2] / 100.0, p[1] / 100.0)
    def gn(n):
        return (n[0], n[2], n[1])
    order = []
    for colour, _, _ in model.faces:
        if colour not in order:
            order.append(colour)
    blob = bytearray()
    views, accessors, prims, materials = [], [], [], []
    def add_view(data, target):
        while len(blob) % 4:
            blob.append(0)
        views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": len(data), "target": target})
        blob.extend(data)
        return len(views) - 1
    for colour in order:
        pos, nor, idx = [], [], []
        for c, pts, n in model.faces:
            if c != colour:
                continue
            base = len(pos)
            gp = [g(p) for p in pts]
            n2 = gn(n)
            pos += gp
            nor += [n2] * len(gp)
            for i in range(1, len(gp) - 1):
                a, b, d = gp[0], gp[i], gp[i + 1]
                u = (b[0] - a[0], b[1] - a[1], b[2] - a[2])
                v = (d[0] - a[0], d[1] - a[1], d[2] - a[2])
                cr = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
                if cr[0] * n2[0] + cr[1] * n2[1] + cr[2] * n2[2] >= 0:
                    idx += [base, base + i, base + i + 1]
                else:
                    idx += [base, base + i + 1, base + i]
        big = len(pos) > 65535
        v_pos = add_view(b"".join(struct.pack("<3f", *p) for p in pos), 34962)
        v_nor = add_view(b"".join(struct.pack("<3f", *n) for n in nor), 34962)
        v_idx = add_view(struct.pack("<%d%s" % (len(idx), "I" if big else "H"), *idx), 34963)
        lo = [min(p[k] for p in pos) for k in range(3)]
        hi = [max(p[k] for p in pos) for k in range(3)]
        accessors.append({"bufferView": v_pos, "componentType": 5126, "count": len(pos), "type": "VEC3", "min": lo, "max": hi})
        accessors.append({"bufferView": v_nor, "componentType": 5126, "count": len(nor), "type": "VEC3"})
        accessors.append({"bufferView": v_idx, "componentType": 5125 if big else 5123, "count": len(idx), "type": "SCALAR"})
        hex6, rough, metal = COLOURS[colour]
        materials.append({"name": "School_" + colour, "pbrMetallicRoughness": {
            "baseColorFactor": srgb_to_linear(hex6) + [1.0], "metallicFactor": metal, "roughnessFactor": rough}})
        prims.append({"attributes": {"POSITION": len(accessors) - 3, "NORMAL": len(accessors) - 2},
                      "indices": len(accessors) - 1, "material": len(materials) - 1, "mode": 4})
    while len(blob) % 4:
        blob.append(0)
    doc = {"asset": {"version": "2.0", "generator": "Danny Phantom school models"},
           "scene": 0, "scenes": [{"name": model.name, "nodes": [0]}],
           "nodes": [{"name": model.name, "mesh": 0}],
           "meshes": [{"name": model.name, "primitives": prims}],
           "materials": materials, "accessors": accessors, "bufferViews": views, "buffers": [{"byteLength": len(blob)}]}
    text = json.dumps(doc, separators=(",", ":")).encode("utf-8")
    text += b" " * ((4 - len(text) % 4) % 4)
    total = 12 + 8 + len(text) + 8 + len(blob)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(struct.pack("<4sII", b"glTF", 2, total))
        f.write(struct.pack("<I4s", len(text), b"JSON"))
        f.write(text)
        f.write(struct.pack("<I4s", len(blob), b"BIN\x00"))
        f.write(bytes(blob))


# ---------------------------------------------------------------------------------------------- the furniture

def locker(m, D=50.0, W=56.0, H=190.0, doors=1):
    w = W / doors
    m.box(2, D - 4, -W / 2 + 1, W / 2 - 1, 0, 8, "Dark")
    m.box(0, D - 2, -W / 2, W / 2, 8, H, "Locker")
    for i in range(doors):
        y0 = -W / 2 + i * w
        yc = y0 + w / 2
        m.box(D - 2, D - 0.8, y0 + 1.5, y0 + w - 1.5, 12, H - 5, "LockerDoor")
        for k in range(4):
            m.box(D - 0.8, D, yc - w * 0.3, yc + w * 0.3, H - 30 + k * 5, H - 28 + k * 5, "Dark")
            m.box(D - 0.8, D, yc - w * 0.3, yc + w * 0.3, 20 + k * 5, 22 + k * 5, "Dark")
        m.box(D - 0.8, D + 1.2, y0 + w - 9, y0 + w - 6, 92, 108, "Silver")
        m.box(D - 0.8, D - 0.2, yc - 5, yc + 5, H - 42, H - 37, "Paper")


def trophy_case(m, D=60.0, W=360.0, H=200.0):
    m.box(4, D - 4, -W / 2 + 3, W / 2 - 3, 0, 8, "Dark")
    m.box(0, D, -W / 2, W / 2, 8, 50, "Wood")
    m.box(0, D, -W / 2, W / 2, H - 12, H, "Wood")
    m.box(0, 3, -W / 2, W / 2, 50, H - 12, "WoodDark")
    for s in (-1, 1):
        m.box(3, D - 4, s * W / 2, s * (W / 2 - 2), 50, H - 12, "WoodDark")
        m.box(D - 4, D, s * W / 2, s * (W / 2 - 4), 50, H - 12, "Wood")
        m.box(D - 3, D, s * 60 - 1.5, s * 60 + 1.5, 50, H - 12, "Wood")
    for z in (97, 147):                                   # the loose trophies stand on the lower shelf (top at 100)
        m.box(3, D - 4, -W / 2 + 2, W / 2 - 2, z, z + 3, "Glass")
    for y in (-120, 0, 120):                              # plaques on the upper shelf
        m.box(6, 9, y - 13, y + 13, 150, 174, "WoodDark")
        m.box(9, 9.5, y - 9, y + 9, 155, 169, "Gold")
    m.box(D, D + 0.5, -60, 60, H - 10, H - 2, "Red")


def trophy(m):
    m.box(-11, 11, -11, 11, 0, 5, "WoodDark")
    m.box(-8, 8, -8, 8, 5, 8, "Gold")
    m.tube(0, 0, 2.5, 8, 18, "Gold", 8)
    m.tube(0, 0, 5, 18, 36, "Gold", 10, r_top=10.5)
    for s in (-1, 1):
        m.box(-1, 1, s * 10, s * 14, 26, 28, "Gold")
        m.box(-1, 1, s * 12.5, s * 14, 20, 28, "Gold")


def counter(m, D, W, H, body, top, doors=True, door_colour=None, band=None):
    m.box(5, D - 5, -W / 2 + 3, W / 2 - 3, 0, 8, "Dark")
    m.box(2, D - 2, -W / 2, W / 2, 8, H - 4, body)
    m.box(0, D, -W / 2, W / 2, H - 4, H, top)
    n = max(1, int(round(W / 60.0)))
    w = W / n
    for i in range(n):
        y0 = -W / 2 + i * w
        if doors:
            m.box(D - 2, D - 1.2, y0 + 2, y0 + w - 2, 12, H - 10, door_colour or body)
            m.box(D - 1.2, D - 0.2, y0 + w - 8, y0 + w - 6, H - 30, H - 18, "Silver")
        elif i:
            m.box(D - 2, D - 1.5, y0 - 0.8, y0 + 0.8, 12, H - 10, "WoodDark")
    if band:
        m.box(D - 2, D - 1.3, -W / 2 + 6, W / 2 - 6, H - 30, H - 18, band)


def reception_counter(m, D=70.0, W=500.0, H=110.0):
    counter(m, D, W, H, "Wood", "DeskTop", doors=False, band="Red")
    m.tube(D - 20, -60, 4, H, H + 3, "Gold", 8)
    m.tube(D - 20, -60, 1, H + 3, H + 5, "Gold", 6)
    m.box(D - 36, D - 12, 40, 62, H, H + 1, "Paper")
    m.box(8, 30, -200, -150, H, H + 12, "WoodDark")        # a letter tray
    m.box(10, 28, -198, -152, H + 12, H + 12.6, "Paper")


def library_desk(m, D=80.0, W=300.0, H=100.0):
    counter(m, D, W, H, "Wood", "DeskTop", doors=False, band="Green")
    for i, c in enumerate(("Red", "Blue", "Green", "Purple")):   # a pile of returned books
        m.box(D - 44 + i, D - 20 + i, 70, 104, H + i * 4, H + i * 4 + 4, c)
    m.box(14, 40, -120, -80, H, H + 1, "Paper")


def lab_counter(m, D=75.0, W=800.0, H=95.0):
    counter(m, D, W, H, "Wood", "Black", doors=True, door_colour="DeskTop")
    for y in (-200.0, 200.0):
        m.box(D / 2 - 16, D / 2 + 16, y - 22, y + 22, H, H + 0.6, "Steel")
        m.tube(8, y, 1.6, H, H + 28, "Silver", 8)
        m.box(8, 24, y - 1.5, y + 1.5, H + 26, H + 28.5, "Silver")
    for y, c in ((-320, "GhostScreen"), (-80, "Blue"), (60, "GhostScreen"), (310, "Red")):   # flasks
        m.tube(D / 2, y, 6, H, H + 9, "Glass", 8, r_top=2)
        m.tube(D / 2, y, 2, H + 9, H + 15, "Glass", 8)
        m.tube(D / 2, y, 4.5, H + 0.2, H + 4, c, 8, r_top=3.2)


def serving_counter(m, D=100.0, W=800.0, H=100.0):
    m.box(5, 73, -W / 2 + 3, W / 2 - 3, 0, 8, "Dark")
    m.box(2, 78, -W / 2, W / 2, 8, H - 4, "Steel")
    m.box(0, 80, -W / 2, W / 2, H - 4, H, "Steel")
    for x in (84, 90, 96):                                  # the tray rail
        m.box(x, x + 2, -W / 2, W / 2, H - 12, H - 10, "Silver")
    food = ("Red", "Yellow", "Green", "Orange", "Paper")
    for i in range(5):
        y0 = -W / 2 + 30 + i * (W - 60) / 5.0
        y1 = y0 + (W - 60) / 5.0 - 20
        m.box(14, 66, y0, y1, H, H + 0.6, "Dark")
        m.box(18, 62, y0 + 4, y1 - 4, H + 0.6, H + 2.5, food[i])
    for i in range(5):
        y = -W / 2 + 4 + i * (W - 10) / 4.0
        m.box(78, 98, y - 1.5, y + 1.5, H - 14, H - 12, "Silver")
        m.box(70, 72, y - 1, y + 1, H, H + 36, "Silver")
    m.box(58, 74, -W / 2, W / 2, H + 36, H + 38, "Silver")  # the shelf over the food


def stoves(m, D=120.0, W=1200.0, H=90.0, units=6):
    w = W / units
    for i in range(units):
        y0 = -W / 2 + i * w
        yc = y0 + w / 2
        m.box(6, D - 10, y0 + 4, y0 + w - 4, 0, 8, "Dark")
        m.box(0, D - 4, y0 + 1, y0 + w - 1, 8, H - 3, "Steel")
        m.box(0, D - 2, y0 + 1, y0 + w - 1, H - 3, H, "Black")
        m.box(0, 5, y0 + 1, y0 + w - 1, H, H + 25, "Steel")
        for x in (34, 84):
            for y in (yc - 45, yc + 45):
                m.tube(x, y, 15, H, H + 1.2, "MetalDark", 10)
        m.box(D - 4, D - 2.5, y0 + 12, y0 + w - 12, 18, H - 24, "Black")
        m.box(D - 2.5, D, y0 + 18, y0 + w - 18, H - 24, H - 21, "Silver")
        for k in range(4):
            m.box(D - 4, D - 2.4, yc - 60 + k * 36, yc - 52 + k * 36, H - 15, H - 8, "Dark")


def sinks(m, D=60.0, W=400.0, H=85.0, basins=4):
    m.box(5, D - 5, -W / 2 + 3, W / 2 - 3, 0, 8, "Dark")
    m.box(2, D - 2, -W / 2, W / 2, 8, H - 4, "White")
    m.box(0, D, -W / 2, W / 2, H - 4, H, "White")
    w = W / basins
    for i in range(basins):
        yc = -W / 2 + (i + 0.5) * w
        m.box(16, D - 8, yc - w * 0.32, yc + w * 0.32, H, H + 0.6, "Steel")
        m.tube(8, yc, 1.5, H, H + 18, "Silver", 8)
        m.box(8, 24, yc - 1.5, yc + 1.5, H + 16, H + 18.5, "Silver")
    m.box(0, 1.2, -W / 2 + 10, W / 2 - 10, 112, 178, "Mirror")
    m.box(0, 1.6, -W / 2 + 8, W / 2 - 8, 110, 112, "Silver")


def desk(m, D, W, H, apple=False):
    """An office desk. The front (+X) is the side a visitor sees; the drawers are on the back, where its owner sits."""
    ped = min(55.0, W * 0.24)
    m.box(0, D, -W / 2, W / 2, H - 4, H, "DeskTop")
    drawer = (H - 14) / 3.0
    for s in (-1, 1):
        y0, y1 = sorted((s * (W / 2 - 4), s * (W / 2 - 4 - ped)))
        m.box(4, D - 4, y0, y1, 0, H - 4, "Wood")
        for k in range(3):
            z0 = 6 + k * drawer
            m.box(3.2, 4, y0 + 3, y1 - 3, z0, z0 + drawer - 3, "WoodDark")
            m.box(2.2, 3.2, (y0 + y1) / 2 - 6, (y0 + y1) / 2 + 6, z0 + drawer / 2 - 2, z0 + drawer / 2, "Silver")
    m.box(D - 8, D - 6, -W / 2 + 4 + ped, W / 2 - 4 - ped, 18, H - 4, "Wood")
    m.box(D * 0.3, D * 0.3 + 30, -42, -20, H, H + 0.8, "Paper")
    m.box(D * 0.3 + 4, D * 0.3 + 28, 18, 36, H, H + 3.5, "Red")
    m.box(D * 0.3 + 5, D * 0.3 + 27, 19, 35, H + 3.5, H + 6.5, "Blue")
    m.box(D - 11, D - 8, -14, 14, H, H + 6, "Black")
    m.box(D - 8, D - 7.6, -12, 12, H + 1, H + 5, "Gold")
    if apple:
        m.ball(D * 0.3 + 16, 60, H + 4, 4, "Red", 8, 4)
        m.box(D * 0.3 + 15.6, D * 0.3 + 16.4, 59.6, 60.4, H + 7.5, H + 9.5, "WoodDark")


def student_desk(m, D=70.0, W=90.0, H=75.0):
    """Desk at the front (+X), its chair behind it: the student faces +X."""
    half = W / 2 - 2
    m.box(36, D, -half, half, H - 4, H, "DeskTop")
    m.box(38, D - 2, -half + 2, half - 2, H - 16, H - 14, "MetalDark")
    for s in (-1, 1):
        m.box(D - 5, D - 2, s * (half - 1), s * (half - 4), 0, H - 4, "MetalDark")
        m.box(37, 40, s * (half - 1), s * (half - 4), 0, H - 4, "MetalDark")
        m.box(4, 7, s * 19, s * 16, 0, 43, "MetalDark")
        m.box(28, 31, s * 19, s * 16, 0, 43, "MetalDark")
        m.box(1.5, 4, s * 19, s * 16, 43, 62, "MetalDark")
    m.box(3, 33, -21, 21, 43, 46, "Seat")
    m.box(0, 3, -21, 21, 60, 82, "Seat")
    m.box(D * 0.62, D * 0.62 + 18, -30, -8, H, H + 0.6, "Paper")
    m.box(D * 0.66, D * 0.66 + 1.2, 6, 20, H, H + 1.2, "Yellow")      # a pencil


def chalkboard(m, D=10.0, W=700.0, H=140.0):
    m.box(0, 4, -W / 2, W / 2, 0, H, "Wood")
    m.box(4, 5, -W / 2 + 6, W / 2 - 6, 9, H - 6, "Chalk")
    m.box(4, D, -W / 2 + 6, W / 2 - 6, 4, 8, "Silver")
    for y in (-200, -60, 150):
        m.box(6, 8, y, y + 9, 8, 9.6, "White")
    m.box(6, 9.5, 230, 246, 8, 12, "WoodDark")                        # the eraser
    rnd = random.Random(7)
    for row in range(3):                                              # a few lines of "writing"
        y = -W / 2 + 60
        while y < -40:
            n = rnd.uniform(20, 70)
            m.box(5, 5.3, y, y + n, H - 34 - row * 20, H - 31 - row * 20, "White")
            y += n + rnd.uniform(8, 16)


def shelves(m, D, W, H, frame, fill, seed, double=False, open_frame=False, levels=5, bay=110.0):
    """A shelf unit. fill: books, boxes or sports. double = books on both faces (a library stack)."""
    rnd = random.Random(seed)
    t = 3.0
    bays = max(1, int(round(W / bay)))
    edges = [-W / 2 + i * (W - t) / bays for i in range(bays + 1)]
    floor = 10.0
    step = (H - floor - t) / levels
    tops = [floor + k * step for k in range(levels)]       # where things stand
    if open_frame:
        for y in edges:
            for x in (0, D - t):
                m.box(x, x + t, y, y + t, 0, H, frame)
        for z in tops + [H - t + 2]:
            m.box(0.3, D - 0.3, -W / 2 + 0.3, W / 2 - 0.3, z - 2, z, frame)
    else:
        m.box(2, D - 2, -W / 2 + 2, W / 2 - 2, 0, floor - 2, "Dark")
        for y in edges:
            m.box(0, D, y, y + t, floor - 2, H, frame)
        m.box(0, D, -W / 2, W / 2, H - t, H, frame)
        for z in tops:
            m.box(0.5, D - 0.5, -W / 2 + t, W / 2 - t, z - 2, z, frame)
        if double:
            m.box(D / 2 - 1, D / 2 + 1, -W / 2 + t, W / 2 - t, floor, H - t, "WoodDark")
        else:
            m.box(0, 2, -W / 2 + t, W / 2 - t, floor, H - t, "WoodDark")
    clear = step - 4
    for z in tops:
        for b in range(bays):
            y, end = edges[b] + t + 1.5, edges[b + 1] - 1.5
            while y < end - 6:
                if fill == "books":
                    n = min(rnd.uniform(8, 26), end - y)
                    if rnd.random() < 0.12:
                        y += n
                        continue
                    h = min(32.0, clear) * rnd.uniform(0.62, 0.98)
                    colour = rnd.choice(BOOKS)
                    if double:
                        m.box(D - 2 - min(17, D / 2 - 4), D - 2, y, y + n, z, z + h, colour)
                        h2 = min(32.0, clear) * rnd.uniform(0.62, 0.98)
                        m.box(2, 2 + min(17, D / 2 - 4), y, y + n, z, z + h2, rnd.choice(BOOKS))
                    else:
                        m.box(max(3.0, D - 22), D - 2, y, y + n, z, z + h, colour)
                    y += n + 0.6
                elif fill == "boxes":
                    n = min(rnd.uniform(24, 46), end - y)
                    if n < 14 or rnd.random() < 0.18:
                        y += max(n, 14)
                        continue
                    pick = rnd.random()
                    if pick < 0.6:
                        m.box(5, D - 5, y, y + n, z, z + min(clear, rnd.uniform(16, 30)), rnd.choice(("Cardboard", "Cardboard", "White", "Blue")))
                    else:
                        r = min(7.0, n / 4.5)
                        for k in range(int(n // (2 * r + 1.5))):
                            m.tube(D / 2, y + r + k * (2 * r + 1.5), r, z, z + min(clear, 20), rnd.choice(("Steel", "Red", "Yellow", "Green")), 8)
                    y += n + 3
                else:   # sports
                    n = min(rnd.uniform(60, 110), end - y)
                    if n < 26:
                        break
                    pick = rnd.random()
                    r = min(12.0, D / 2 - 6, clear / 2 - 1)
                    if pick < 0.55:
                        colour = rnd.choice(("Orange", "Orange", "White", "Red"))
                        for k in range(int(n // (2 * r + 2))):
                            m.ball(D / 2, y + r + k * (2 * r + 2), z + r, r, colour, 8, 5)
                    elif pick < 0.8:
                        for k in range(int(n // 22)):
                            m.tube(D / 2, y + 10 + k * 22, 9, z, z + min(clear, 26), "Orange", 8, r_top=2)
                    else:
                        m.box(6, D - 6, y, y + n * 0.8, z, z + min(clear, 22), "Cardboard")
                    y += n + 4


def cots(m, length=400.0, width=120.0, H=60.0):
    bed = (length - 20) / 2.0
    for s in (-1, 1):
        x0 = s * 10 if s > 0 else -10 - bed
        x1 = x0 + bed
        head = x1 if s > 0 else x0                           # pillows at the outer ends
        for x in (x0, x1 - 4):
            for y in (-width / 2 + 8, width / 2 - 12):
                m.box(x, x + 4, y, y + 4, 0, 30, "Steel")
        m.box(x0, x1, -width / 2 + 8, width / 2 - 8, 28, 33, "Steel")
        m.box(x0 + 1, x1 - 1, -width / 2 + 9, width / 2 - 9, 33, 46, "White")
        hx0, hx1 = (head - 38, head - 6) if s > 0 else (head + 6, head + 38)
        m.box(hx0, hx1, -32, 32, 46, 54, "Paper")
        bx0, bx1 = (x0 + 1, head - 48) if s > 0 else (head + 48, x1 - 1)
        m.box(bx0, bx1, -width / 2 + 8.5, width / 2 - 8.5, 46, 47.5, "Blanket")
        rail = head - 3 if s > 0 else head
        m.box(rail, rail + 3, -width / 2 + 8, width / 2 - 8, 30, H, "Steel")


def couch(m, D=100.0, W=400.0, H=70.0):
    for x in (4, D - 12):
        for y in (-W / 2 + 4, W / 2 - 10):
            m.box(x, x + 6, y, y + 6, 0, 8, "Dark")
    m.box(0, D - 2, -W / 2, W / 2, 8, 28, "FabricDark")
    m.box(0, 24, -W / 2 + 14, W / 2 - 14, 28, H + 8, "Fabric")
    for s in (-1, 1):
        m.box(0, D - 2, s * W / 2, s * (W / 2 - 14), 28, 58, "Fabric")
    n = max(1, int(round((W - 28) / 95.0)))
    w = (W - 28) / n
    for i in range(n):
        y0 = -W / 2 + 14 + i * w
        m.box(24, D, y0 + 1, y0 + w - 1, 28, 44, "FabricLight")
        m.box(24, 36, y0 + 2, y0 + w - 2, 44, H + 4, "FabricLight")


def table(m, L, S, H, top, leg, shelf=False):
    """A table with its long side along X. L long, S across."""
    m.box(-L / 2, L / 2, -S / 2, S / 2, H - 4, H, top)
    inset, t = 8.0, 5.0
    xs = [-L / 2 + inset, L / 2 - inset - t] + ([-t / 2] if L > 380 else [])
    for x in xs:
        for y in (-S / 2 + inset, S / 2 - inset - t):
            m.box(x, x + t, y, y + t, 0, H - 4, leg)
    for y in (-S / 2 + inset + 1, S / 2 - inset - t + 1):
        m.box(-L / 2 + inset + t, L / 2 - inset - t, y, y + 3, H - 12, H - 4, leg)
    for x in (-L / 2 + inset + 1, L / 2 - inset - t + 1):
        m.box(x, x + 3, -S / 2 + inset + t, S / 2 - inset - t, H - 12, H - 4, leg)
    if shelf:
        m.box(-L / 2 + inset + 1, L / 2 - inset - 1, -S / 2 + inset + 1, S / 2 - inset - 1, 18, 21, leg)


def bench(m, L, S, H, seat, leg):
    m.box(-L / 2, L / 2, -S / 2, S / 2, H - 4, H, seat)
    for x in (-L / 2 + 25, -2.5, L / 2 - 30):
        m.box(x, x + 5, -S / 2 + 3, S / 2 - 3, 0, H - 4, leg)
    m.box(-L / 2 + 30, L / 2 - 30, -2, 2, 12, 15, leg)


def lunch_table(m):
    table(m, 450, 120, 75, "White", "MetalDark")
    for x, y in ((-150, -25), (20, 28), (160, -20)):          # a few trays
        m.box(x - 20, x + 20, y - 14, y + 14, 75, 76.2, "Orange")
        m.tube(x - 6, y, 9, 76.2, 77.2, "Paper", 8)
        m.tube(x + 12, y + 4, 3.2, 76.2, 84, "Red", 8)


def art_table(m):
    table(m, 600, 120, 75, "White", "MetalDark")
    rnd = random.Random(11)
    for i in range(7):
        x, y = -260 + i * 85 + rnd.uniform(-10, 10), rnd.uniform(-30, 30)
        m.box(x - 15, x + 15, y - 11, y + 11, 75, 75.5, rnd.choice(("Paper", "Yellow", "Blue", "Red", "Green")))
    for i, c in enumerate(("Red", "Blue", "Yellow", "Green", "Purple")):
        m.tube(-40 + i * 14, 44, 4, 75, 85, c, 8)


def newspaper_table(m):
    table(m, 600, 150, 75, "DeskTop", "Wood")
    rnd = random.Random(5)
    for i in range(6):
        x, y = -240 + i * 95, rnd.uniform(-40, 40)
        m.box(x - 20, x + 20, y - 14, y + 14, 75, 75 + rnd.uniform(1, 9), "Paper")
    m.box(-30, 30, -60, -40, 75, 77, "Black")                 # a keyboard
    m.box(-28, 28, -30, -27, 75, 115, "Beige")                # and an old monitor
    m.box(-34, 34, -40, -8, 79, 121, "Beige")
    m.box(-28, 28, -41, -40, 86, 116, "Screen")


def lounge_table(m):
    table(m, 400, 200, 75, "DeskTop", "Wood")
    for x, y, c in ((-120, 40, "White"), (60, -50, "Blue"), (130, 30, "Red")):
        m.tube(x, y, 4.5, 75, 85, c, 8)
    m.box(-40, -8, -20, 4, 75, 76, "Paper")
    m.box(-30, 2, -8, 14, 76, 77, "Yellow")


def prep_table(m):
    table(m, 400, 200, 90, "Steel", "Steel", shelf=True)
    m.box(-150, -90, -40, 10, 90, 92, "DeskTop")              # a chopping board
    m.tube(80, 30, 22, 90, 104, "Steel", 10)                  # a big pot
    m.tube(80, 30, 19, 104, 104.6, "MetalDark", 10)
    for i in range(3):
        m.tube(-30 + i * 22, 60, 7, 90, 108, "White", 8)


def mop_bucket(m):
    m.tube(0, 0, 17, 4, 32, "Yellow", 10, r_top=21)
    m.tube(0, 0, 22, 32, 34, "YellowDark", 10)
    m.tube(0, 0, 17, 29, 29.6, "Water", 10)
    m.box(4, 22, -16, 16, 34, 46, "YellowDark")
    for x in (-13, 9):
        for y in (-13, 9):
            m.box(x, x + 4, y, y + 4, 0, 4, "Dark")
    m.tube(-8, 0, 1.4, 12, 98, "Wood", 6)


def monitor(m):
    """A flat screen with its keyboard and mouse in front of it."""
    m.box(0, 10, -11, 11, 0, 2, "Dark")
    m.box(3, 6, -3, 3, 2, 10, "Dark")
    m.box(4, 7, -24, 24, 8, 40, "Dark")
    m.box(7, 7.5, -22, 22, 11, 38, "Screen")
    m.box(15, 29, -20, 14, 0, 2, "Beige")
    m.box(17, 26, 18, 24, 0, 2.5, "Beige")


def corkboard(m, D=5.0, W=600.0, H=100.0):
    m.box(0, 3, -W / 2, W / 2, 0, H, "Wood")
    m.box(3, 4, -W / 2 + 5, W / 2 - 5, 5, H - 5, "Cork")
    m.box(4, 4.6, -90, 90, H - 22, H - 9, "Red")              # the paper's name across the top
    rnd = random.Random(3)
    y = -W / 2 + 16
    while y < W / 2 - 40:
        w, h = rnd.uniform(20, 34), rnd.uniform(24, 40)
        z = rnd.uniform(9, H - 30 - h) if abs(y + w / 2) < 100 else rnd.uniform(9, H - 9 - h)
        m.box(4, 4.5, y, y + w, z, z + h, rnd.choice(("Paper", "Paper", "Yellow", "White", "Blue")))
        y += w + rnd.uniform(5, 14)


def band_chair(m):
    for s in (-1, 1):
        m.box(0, 3, s * 22, s * 19, 0, 80, "MetalDark")
        m.box(44, 47, s * 22, s * 19, 0, 43, "MetalDark")
    m.box(3, 50, -23, 23, 43, 46, "Black")
    m.box(0.5, 3.5, -19, 19, 58, 80, "Black")


def piano(m):
    """A small grand piano, keys and stool on the front (+X)."""
    for x, y in ((8, -60), (8, 54), (98, -60), (98, 54)):
        m.box(x, x + 7, y, y + 7, 0, 60, "Black")
    m.box(0, 110, -75, 75, 60, 90, "Black")
    m.box(-1, 111, -76, 76, 90, 92.5, "Black")
    m.box(110, 129, -70, 70, 60, 68, "Black")
    m.box(111, 128, -64, 64, 68, 69.5, "White")
    for i in range(18):
        y = -60 + i * 7 + (2 if i % 7 in (2, 6) else 0)
        if i % 7 in (2, 6):
            continue
        m.box(111, 121, y, y + 3.4, 69.5, 71, "Black")
    m.box(100, 103, -32, 32, 92.5, 114, "Black")
    m.box(103, 103.5, -24, 24, 96, 112, "Paper")
    for y in (-28, 24):
        m.box(134, 138, y, y + 4, 0, 44, "Black")
        m.box(146, 150, y, y + 4, 0, 44, "Black")
    m.box(132, 150, -32, 32, 44, 49, "Fabric")


def backboard(m, D=10.0, W=180.0, H=120.0):
    m.box(0, 3, -W / 2, W / 2, 0, H, "White")
    for s in (-1, 1):
        m.box(3, 3.5, s * W / 2, s * (W / 2 - 4), 0, H, "Red")
        m.box(3, 3.5, s * 30, s * 27, 16, 61, "Orange")
    m.box(3, 3.5, -W / 2 + 4, W / 2 - 4, H - 4, H, "Red")
    m.box(3, 3.5, -W / 2 + 4, W / 2 - 4, 0, 4, "Red")
    m.box(3, 3.5, -27, 27, 58, 61, "Orange")
    m.box(3, 3.5, -27, 27, 16, 19, "Orange")
    m.box(3, 12, -6, 6, 9, 15, "Orange")
    cx, r, sides = 12 + 23, 23.0, 12
    for i in range(sides):                                     # the rim
        a0, a1 = 2 * math.pi * i / sides, 2 * math.pi * (i + 1) / sides
        p0 = (cx + r * math.cos(a0), r * math.sin(a0))
        p1 = (cx + r * math.cos(a1), r * math.sin(a1))
        q0 = (cx + (r - 2) * math.cos(a0), (r - 2) * math.sin(a0))
        q1 = (cx + (r - 2) * math.cos(a1), (r - 2) * math.sin(a1))
        mid = ((p0[0] + p1[0]) / 2 - cx, (p0[1] + p1[1]) / 2)
        top = [(p0[0], p0[1], 14), (p1[0], p1[1], 14), (q1[0], q1[1], 14), (q0[0], q0[1], 14)]
        bot = [(p[0], p[1], 12) for p in top]
        m.poly("Orange", top, (0, 0, 1))
        m.poly("Orange", bot, (0, 0, -1))
        m.poly("Orange", [bot[0], bot[1], top[1], top[0]], (mid[0], mid[1], 0))
        m.poly("Orange", [bot[3], bot[2], top[2], top[3]], (-mid[0], -mid[1], 0))


def computer(m):
    """An old desktop computer with a glowing green screen (for the haunted computers of mission 11)."""
    m.box(4, 46, -23, 23, 0, 13, "Beige")
    m.box(46, 46.5, -19, -3, 4, 6, "Dark")
    m.box(46, 46.5, 12, 15, 4, 7, "GhostScreen")
    m.box(8, 40, -19, 19, 13, 16, "Beige")
    m.box(6, 42, -21, 21, 16, 52, "Beige")
    m.box(0, 6, -15, 15, 20, 46, "Beige")
    m.box(42, 44, -21, 21, 16, 52, "Beige")
    m.box(44, 44.6, -17, 17, 21, 48, "GhostScreen")
    m.box(50, 64, -21, 21, 0, 3, "Beige")
    m.box(52, 62, 25, 31, 0, 3, "Beige")


# name, the things in the school that get it, which way its front goes, how it is built, has a front
MODELS = [
    ("School_Locker", ["Locker", "Danny's Locker"], "open side", lambda m: locker(m), True),
    ("School_LockerBank", ["* Locker Bank"], "open side", lambda m: locker(m, 50, 650, 190, doors=13), True),
    ("School_TrophyCase", ["Trophy Case"], "open side", trophy_case, True),
    ("School_Trophy", ["Trophy"], None, trophy, False),
    ("School_ReceptionCounter", ["Reception Counter"], "open side", reception_counter, True),
    ("School_OfficeDesk", ["Principal Ishiyama's Desk", "Mr. Lancer's Desk", "Guidance Desk", "Mrs. Tetslaff's Desk"],
     "open side", lambda m: desk(m, 80, 250, 78), True),
    ("School_TeacherDesk", ["* Teacher Desk"], "away from Chalkboard", lambda m: desk(m, 140, 200, 80, apple=True), True),
    ("School_StudentDesk", ["* Student Desk"], "toward Chalkboard", student_desk, True),
    ("School_Chalkboard", ["* Chalkboard"], "open side", chalkboard, True),
    ("School_LibraryBookshelf", ["Bookshelf"], None, lambda m: (shelves(m, 50, 700, 220, "Wood", "books", 21, double=True), m.turn()), False),
    ("School_OfficeBookshelf", ["Mr. Lancer's Bookshelf"], "open side", lambda m: shelves(m, 40, 450, 200, "Wood", "books", 22), True),
    ("School_JanitorShelves", ["Janitor Shelves"], "open side", lambda m: shelves(m, 60, 500, 200, "MetalDark", "boxes", 23, open_frame=True, levels=4), True),
    ("School_PantryShelves", ["Pantry Shelves"], "open side", lambda m: shelves(m, 70, 1200, 220, "Steel", "boxes", 24, open_frame=True, levels=4), True),
    ("School_EquipmentShelf", ["Equipment Shelf"], "open side", lambda m: shelves(m, 50, 800, 200, "MetalDark", "sports", 25, open_frame=True, levels=4), True),
    ("School_NurseCots", ["Nurse's Cot"], None, cots, False),
    ("School_GuidanceCouch", ["Guidance Couch"], "open side", lambda m: couch(m, 100, 400, 70), True),
    ("School_LoungeCouch", ["Lounge Couch"], "open side", lambda m: couch(m, 100, 600, 70), True),
    ("School_LoungeTable", ["Lounge Table"], None, lounge_table, False),
    ("School_ArtTable", ["Art Table"], None, art_table, False),
    ("School_LunchTable", ["Lunch Table"], None, lunch_table, False),
    ("School_NewspaperTable", ["Newspaper Table"], None, newspaper_table, False),
    ("School_PrepTable", ["Prep Table"], None, prep_table, False),
    ("School_ComputerTable", ["Computer Table"], None, lambda m: table(m, 800, 80, 75, "White", "MetalDark"), False),
    ("School_CafeteriaBench", ["Bench"], None, lambda m: bench(m, 450, 40, 45, "Steel", "MetalDark"), False),
    ("School_LockerRoomBench", ["Boys' Bench", "Girls' Bench"], None, lambda m: bench(m, 400, 40, 45, "DeskTop", "MetalDark"), False),
    ("School_Sinks", ["Sinks *"], "open side", sinks, True),
    ("School_LabCounter", ["Lab Counter"], "open side", lab_counter, True),
    ("School_ServingCounter", ["Serving Counter"], "west", serving_counter, True),
    ("School_Stoves", ["Stoves"], "open side", stoves, True),
    ("School_LibraryDesk", ["Library Desk"], "open side", library_desk, True),
    ("School_MopBucket", ["Mop Bucket"], None, mop_bucket, False),
    ("School_Monitor", ["Monitor"], "north", monitor, True),
    ("School_Corkboard", ["Hi-Lites Corkboard"], "open side", corkboard, True),
    ("School_BandChair", ["Band Chair"], "north", band_chair, True),
    ("School_Piano", ["Piano"], "open side", piano, True),
    ("School_Backboard", ["Backboard"], "toward Backboard", backboard, True),
    ("School_Computer", [], None, computer, True),
]

TEXT_HEAD = """# The models for the furniture in Casper High.
#
# The school was first built from plain grey blocks. Each block below gives every thing with that name the model on
# its "model" line. The models are the small files in GameEdits/Models/School.
#
# To change one:
#   model = ...        any model's name (the names are in Lists/Things I can add.txt)
#   turn = 90          turn it a quarter (90), a half (180) or three quarters (270) if it faces the wrong way
#   front = ...        which way its front goes: open side (away from the nearest wall), north, south, east, west,
#                      a number (0 to 360), "toward Something" or "away from Something" (the name of a thing in the map)
#   model size = 1.2   make it bigger or smaller
#   fit = yes          stretch it to fill the space of the block it replaces exactly
# To get a plain block back, delete its block here. Delete this whole file and the school goes back to the blocks.
# A star (*) in a name stands for anything: "* Student Desk" is the student desks of every classroom.
"""

TEXT_TAIL = """
# The three haunted computers of mission 11 still use the speaker model as a stand-in.
# Take the # off these three lines to give them the old computer with the green screen.
#[Swap M11 Haunted Computer*]
#model = School_Computer
#model size = 2
"""


def write_text(path):
    lines = [TEXT_HEAD]
    for name, labels, front, _, _ in MODELS:
        for label in labels:
            lines.append("[Swap %s]" % label)
            lines.append("model = %s" % name)
            if front:
                lines.append("front = %s" % front)
            lines.append("")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\r\n") as f:
        f.write("\n".join(lines) + TEXT_TAIL)


def build(name):
    for n, _, _, make, fronted in MODELS:
        if n == name:
            m = Model(n)
            make(m)
            m.settle(fronted)
            return m
    raise KeyError(name)


def main(argv):
    out = OUT
    for a in argv:
        if a.startswith("--out="):
            out = a[6:]
    for name, _, _, _, _ in MODELS:
        m = build(name)
        write_glb(m, os.path.join(out, name + ".glb"))
        lo, hi = m.bounds()
        print("%-26s %5d faces   %4.0f x %4.0f x %4.0f cm" % (name, len(m.faces), hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]))
    if "--text" in argv or not os.path.isfile(TEXT):
        write_text(TEXT)
        print("wrote", os.path.relpath(TEXT, PROJECT))


if __name__ == "__main__":
    main(sys.argv[1:])
