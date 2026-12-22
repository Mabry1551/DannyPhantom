"""python3 run.py <Character> [--skel proxy|<fbx>] [--pose frame] [--views] : builds a character and renders previews"""
import sys, math, time, json
import numpy as np
import bpy
sys.path.insert(0, "/home/claude/npc")
import kit, build, body, chars

args = sys.argv[1:]
name = args[0]
skel = args[args.index("--skel") + 1] if "--skel" in args else "proxy"
pose = int(args[args.index("--pose") + 1]) if "--pose" in args else None
out = args[args.index("--out") + 1] if "--out" in args else f"/home/claude/npc/out/{name}"

bpy.ops.wm.read_factory_settings(use_empty=True)
t0 = time.time()
if skel == "proxy":
    bpy.ops.import_scene.fbx(filepath="/mnt/user-data/uploads/DannyPhatom/SourceAssets/Characters/Dash/Dash_Walk.fbx")
    for o in list(bpy.data.objects):
        if o.type == 'MESH': bpy.data.objects.remove(o)
    arm = [o for o in bpy.data.objects if o.type == 'ARMATURE'][0]
    sc = bpy.context.scene; sc.frame_set(0)
    act = arm.animation_data.action if arm.animation_data else None
    if arm.animation_data: arm.animation_data.action = None
    for pb in arm.pose.bones: pb.matrix_basis.identity()
    bpy.context.view_layer.update()
    J, segs0, real = kit.skeleton_from_armature(arm, kit.ROLE_FROM_MIXAMO)
else:
    bpy.ops.import_scene.fbx(filepath=skel)
    for o in list(bpy.data.objects):
        if o.type == 'MESH': bpy.data.objects.remove(o)
    arm = [o for o in bpy.data.objects if o.type == 'ARMATURE'][0]
    act = arm.animation_data.action if arm.animation_data else None
    if arm.animation_data: arm.animation_data.action = None
    for pb in arm.pose.bones: pb.matrix_basis.identity()
    bpy.context.view_layer.update()
    J, segs0, real = kit.skeleton_from_armature(arm, None)

F = J['ball_l'] - J['foot_l']; F[2] = 0; F = kit.nrm(F)
L = kit.nrm(np.cross(np.array([0, 0, 1.0]), F))
k = kit.Kit(J, {}, F, L)
k.segs = body.segments(J, k.F, k.U)
slots = chars.CHARACTERS[name](k)
cols = {"Skin": (0.95, 0.74, 0.6), "Hair": (0.24, 0.14, 0.08), "Top": (0.78, 0.14, 0.14), "Bottom": (0.22, 0.34, 0.58), "Detail": (1, 1, 1)}
cols.update(getattr(chars, "PREVIEW", {}).get(name, {}))
build.SLOT_COLOURS.update({s: tuple(c ** 2.2 for c in cols[s]) + (1,) for s in cols})
ob = build.build_mesh(k, name, slots, real)
print("parts", len(k.parts), "verts", len(ob.data.vertices), "tris", sum(len(p.vertices) - 2 for p in ob.data.polygons), "build %.1fs" % (time.time() - t0))
build.bake_ao(ob, samples=32)
build.preview_materials()
print("ao %.1fs" % (time.time() - t0))
if "--tris" in args:
    agg = {}
    for p in k.parts:
        key = p.name.rstrip("0123456789_lr-")
        agg[key] = agg.get(key, 0) + p.ntris
    print(sorted(agg.items(), key=lambda kv: -kv[1])[:25])
mod = ob.modifiers.new("arm", 'ARMATURE'); mod.object = arm; ob.parent = arm
ob.matrix_parent_inverse = arm.matrix_world.inverted()
if "--anim" in args:                                   # play an animation file on the real skeleton (bone for bone, in world space)
    have = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=args[args.index("--anim") + 1]); a2 = next(o for o in bpy.data.objects if o not in have and o.type == 'ARMATURE')
    for pb in arm.pose.bones:
        if pb.name in a2.pose.bones: c = pb.constraints.new('COPY_TRANSFORMS'); c.target = a2; c.subtarget = pb.name
    a2.hide_render = True; bpy.context.scene.frame_set(pose or 0)
elif pose is not None and act is not None:
    arm.animation_data.action = act; bpy.context.scene.frame_set(pose)
if "--export" in args:
    path = args[args.index("--export") + 1]
    arm.name = "Root"
    build.export_fbx(ob, arm, path); print("exported", path)
zc = 0.95
import os; os.makedirs(os.path.dirname(out), exist_ok=True)
views = ((20, 0), (90, 0), (200, 0))
if "--view" in args:
    vn, vz, vd, vy = args[args.index("--view") + 1].split(":")
    tiles = build.render_views((0, 0, float(vz) if float(vz) > 0 else J['head'][2] + 0.07 + float(vz) + 0.0), out + "_" + vn, views=[(float(y), 0) for y in vy.split(",")], size=(520, 620), dist=float(vd), lens=55, samples=24)
    tag = "_" + vn
elif "--upper" in args:
    tiles = build.render_views((0, 0, J['spine_03'][2] - 0.05), out + "_upper", views=((20, 0), (160, 0)), size=(560, 620), dist=1.9, lens=55, samples=24)
    args.append("--face_sheet_name_upper")
elif "--face" in args:
    tiles = build.render_views((0, 0, J['head'][2] + 0.07), out + "_face", views=((15, 0), (60, 0)), size=(500, 500), dist=1.1, lens=60, samples=24)
else:
    tiles = build.render_views((0, 0, zc), out, views=views, size=(400, 640), dist=4.4, lens=55, samples=20)
print("render %.1fs" % (time.time() - t0))
# stitch
import subprocess
from PIL import Image
ims = [Image.open(t) for t in tiles]
W = sum(i.width for i in ims); Hh = max(i.height for i in ims)
sheet = Image.new("RGB", (W, Hh)); x = 0
for i in ims: sheet.paste(i, (x, 0)); x += i.width
sheet.save(out + (tag if "--view" in args else "_face" if "--face" in args else "_upper" if "--upper" in args else "") + "_sheet.png")
print("done", out)
if "--dbg" in args:
    dg = bpy.context.evaluated_depsgraph_get(); e = ob.evaluated_get(dg).data; n = 0; W = np.array(ob.matrix_world)
    P = np.array([v.co[:] for v in e.vertices]); R = np.array([v.co[:] for v in ob.data.vertices]); P = (np.c_[P, np.ones(len(P))] @ W.T)[:, :3]; R = (np.c_[R, np.ones(len(R))] @ W.T)[:, :3]
    for p in k.parts:
        m = slice(n, n + len(p.V)); n += len(p.V)
        if p.name in ("Skirt", "Leg_l", "Leg_r", "Coat"):
            r, q = R[m], P[m]
            for z in (1.0, .9, .8, .7):
                for s in (1, -1):
                    i = (abs(r[:, 2] - z) < .03) & (r[:, 0] * s > .06) & (r[:, 0] * s < .13) & (r[:, 1] < -.03)
                    if i.any(): print(p.name, "z", z, "side", s, "front y rest %.3f posed %.3f z %.3f" % (r[i, 1].min(), q[i, 1].min(), q[i, 2].mean()), "wt", {ob.vertex_groups[g.group].name: round(g.weight, 2) for g in ob.data.vertices[m.start + int(np.nonzero(i)[0][0])].groups})
    print("thigh_l", arm.matrix_world @ arm.pose.bones['calf_l'].matrix.translation, "thigh_r", arm.matrix_world @ arm.pose.bones['calf_r'].matrix.translation)
