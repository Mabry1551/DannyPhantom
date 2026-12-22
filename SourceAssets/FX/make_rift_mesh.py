"""Writes SM_RiftTear.obj (centimetres, Z up) into SourceAssets/FX/obj: a tall jagged tear standing in the YZ plane,
320 cm high and about 110 cm wide at the middle, bottom at z=0. A fan from the centre: U is 0 at the centre and 1 at
the ragged edge (M_Rift uses it for the dark core and the bright rim), V runs around the edge. Run with python3."""
import math, os, random
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "obj"); os.makedirs(OUT, exist_ok=True)
random.seed(11)
H = 320.0; W = 55.0; N = 64
rim = []
for i in range(N):
    a = 2 * math.pi * i / N
    s = math.sin(a); c = math.cos(a)
    z = H / 2 + c * H / 2
    width = W * abs(s) ** 0.8 * (1.0 - 0.35 * (c ** 2))          # a lens, narrow at the ends
    jag = random.uniform(0.55, 1.25) if i % 2 else random.uniform(0.9, 1.15)
    rim.append((0.0, s * width * jag, min(H, max(0.0, z + random.uniform(-6, 6)))))
centre = (0.0, 0.0, H / 2)
with open(os.path.join(OUT, "SM_RiftTear.obj"), "w") as f:
    f.write("o SM_RiftTear\n")
    f.write("v %.3f %.3f %.3f\n" % centre)
    for v in rim: f.write("v %.3f %.3f %.3f\n" % v)
    f.write("vt 0.0 0.5\n")
    for i in range(N): f.write("vt 1.0 %.4f\n" % (i / N))
    f.write("vn 1 0 0\n")
    for i in range(N):
        a, b = 2 + i, 2 + (i + 1) % N
        f.write("f 1/1/1 %d/%d/1 %d/%d/1\n" % (a, a, b, b))
print("SM_RiftTear", N, "triangles")
