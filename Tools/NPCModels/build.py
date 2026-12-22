"""bpy side: parts -> one skinned mesh with material slots, AO in vertex colours, preview renders, FBX export."""
import math
import numpy as np
import bpy, bmesh

SLOT_COLOURS = {}          # slot name -> preview RGBA (set by the character file)


def _part_mesh(p):
    """base mesh of a part, normals made consistent, then Catmull-Clark if asked; returns (V, F lists)"""
    me = bpy.data.meshes.new(p.name)
    me.from_pydata(p.V.tolist(), [], [list(f) for f in p.F])
    me.validate(clean_customdata=False)
    bm = bmesh.new(); bm.from_mesh(me)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me); bm.free()
    if p.subdiv:
        ob = bpy.data.objects.new(p.name, me); bpy.context.scene.collection.objects.link(ob)
        m = ob.modifiers.new("sd", 'SUBSURF'); m.levels = m.render_levels = p.subdiv
        dg = bpy.context.evaluated_depsgraph_get()
        me2 = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
        bpy.data.objects.remove(ob); bpy.data.meshes.remove(me); me = me2
    V = np.array([v.co[:] for v in me.vertices]); F = [list(pl.vertices) for pl in me.polygons]
    bpy.data.meshes.remove(me)
    return V, F


def build_mesh(kit, name, slots, real=None):
    """slots: ordered list of material slot names. real: role -> real bone name for the vertex groups."""
    allV, allF, mats, sharpf, groups, vcs = [], [], [], [], {}, []
    off = 0
    for p in kit.parts:
        V, F = _part_mesh(p)
        p.V = V; p.ntris = sum(len(f) - 2 for f in F)
        W = kit.weights(p)
        for b, w in W.items():
            g = groups.setdefault(real.get(b, b) if real else b, ([], []))
            idx = np.nonzero(w > 0)[0]
            g[0].extend((idx + off).tolist()); g[1].extend(w[idx].tolist())
        allV.append(V); allF += [[i + off for i in f] for f in F]; vcs.append(np.tile(np.array(p.vc[:3], float), (len(V), 1)))
        mats += [slots.index(p.mat)] * len(F); sharpf += [p.sharp] * len(F)
        off += len(V)
    V = np.concatenate(allV)
    me = bpy.data.meshes.new(name); me.from_pydata(V.tolist(), [], allF)
    me.polygons.foreach_set("material_index", mats)
    for s in slots:
        m = bpy.data.materials.get(s) or bpy.data.materials.new(s)
        m.use_nodes = True
        bsdf = m.node_tree.nodes.get("Principled BSDF")
        c = SLOT_COLOURS.get(s, (0.7, 0.7, 0.7, 1))
        bsdf.inputs["Base Color"].default_value = c[:3] + (1,)
        bsdf.inputs["Roughness"].default_value = c[4] if len(c) > 4 else 0.6
        me.materials.append(m)
    me.shade_smooth()
    bm = bmesh.new(); bm.from_mesh(me)
    for e in bm.edges:
        if len(e.link_faces) == 2 and all(sharpf[f.index] for f in e.link_faces) and e.calc_face_angle(0) > math.radians(38):
            e.smooth = False
    bm.to_mesh(me); bm.free()
    ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob)
    ob["vc"] = np.concatenate(vcs).ravel().tolist()
    for g, (idx, w) in groups.items():
        vg = ob.vertex_groups.new(name=g)
        for i, ww in zip(idx, w):
            vg.add([i], ww, 'REPLACE')
    return ob


def bake_ao(ob, samples=48, distance=0.12):
    sc = bpy.context.scene
    sc.render.engine = 'CYCLES'; sc.cycles.samples = samples; sc.cycles.device = 'CPU'
    attr = ob.data.color_attributes.new("AO", 'BYTE_COLOR', 'CORNER')
    ob.data.color_attributes.active_color = attr
    if sc.world is None:
        sc.world = bpy.data.worlds.new("w")
    sc.world.light_settings.distance = distance
    for o in sc.objects: o.select_set(False)
    bpy.context.view_layer.objects.active = ob; ob.select_set(True)
    sc.render.bake.target = 'VERTEX_COLORS'
    bpy.ops.object.bake(type='AO')
    # lift the floor of the AO a little so creases read without going black
    a = np.zeros(len(attr.data) * 4); attr.data.foreach_get("color", a); a = a.reshape(-1, 4)
    ao = 0.3 + 0.7 * a[:, :3]
    vc = np.array(ob["vc"]).reshape(-1, 3)
    corner_v = np.zeros(len(ob.data.loops), int); ob.data.loops.foreach_get("vertex_index", corner_v)
    col = ob.data.color_attributes.new("Col", 'BYTE_COLOR', 'CORNER')
    out = np.ones((len(corner_v), 4)); out[:, :3] = np.clip(np.power(np.clip(vc[corner_v], 0, 1), 2.2) * ao, 0, 1)      # vc given as display colours
    col.data.foreach_set("color", out.ravel())
    ob.data.color_attributes.remove(ob.data.color_attributes["AO"])
    ob.data.color_attributes.active_color = ob.data.color_attributes["Col"]
    return col


def preview_materials(detail="Detail"):
    """what the game material does: slot colour x vertex colour (Detail: vertex colour alone)"""
    for m in bpy.data.materials:
        if not m.use_nodes: continue
        nt = m.node_tree; bsdf = nt.nodes.get("Principled BSDF")
        if bsdf is None or "aomul" in nt.nodes: continue
        col = nt.nodes.new("ShaderNodeVertexColor"); col.layer_name = "Col"
        mul = nt.nodes.new("ShaderNodeMix"); mul.name = "aomul"; mul.data_type = 'RGBA'; mul.blend_type = 'MULTIPLY'
        mul.inputs[0].default_value = 1.0
        mul.inputs[6].default_value = (1, 1, 1, 1) if m.name == detail else bsdf.inputs["Base Color"].default_value[:]
        nt.links.new(col.outputs[0], mul.inputs[7]); nt.links.new(mul.outputs[2], bsdf.inputs["Base Color"])


def render_views(target, out, views=((25, 0.0), (90, 0.0), (180, 0.0)), size=(420, 640), samples=24, height=1.0, dist=3.4, lens=55):
    """renders each (yaw degrees, extra pitch) view of the scene around target point and puts them side by side"""
    sc = bpy.context.scene
    sc.render.engine = 'CYCLES'; sc.cycles.samples = samples; sc.cycles.device = 'CPU'
    try: sc.cycles.use_denoising = True
    except Exception: pass
    sc.render.resolution_x, sc.render.resolution_y = size
    sc.render.film_transparent = False
    if sc.world is None: sc.world = bpy.data.worlds.new("w")
    sc.world.use_nodes = True; bg = sc.world.node_tree.nodes['Background']
    bg.inputs[0].default_value = (0.32, 0.34, 0.38, 1); bg.inputs[1].default_value = 0.9
    if "key" not in bpy.data.objects:
        for nm, en, rot in (("key", 3.2, (50, 0, -35)), ("rim", 2.0, (60, 0, 150))):
            l = bpy.data.objects.new(nm, bpy.data.lights.new(nm, 'SUN')); l.data.energy = en
            l.rotation_euler = tuple(math.radians(x) for x in rot); sc.collection.objects.link(l)
    cam = bpy.data.objects.get("cam")
    if cam is None:
        cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); sc.collection.objects.link(cam)
    sc.camera = cam; cam.data.lens = lens
    import os
    tiles = []
    for k, (yaw, pitch) in enumerate(views):
        a = math.radians(yaw - 90)          # yaw 0 = looking at the character's face (character faces -Y)
        t = np.asarray(target, float)
        cam.location = (t[0] + dist * math.cos(a), t[1] + dist * math.sin(a), t[2] + height * 0 + dist * math.sin(math.radians(pitch)))
        d = t - np.array(cam.location)
        cam.rotation_euler = (math.atan2(math.hypot(d[0], d[1]), -d[2]), 0, math.atan2(d[1], d[0]) - math.pi / 2)
        p = f"{out}_{k}.png"; sc.render.filepath = p; bpy.ops.render.render(write_still=True); tiles.append(p)
    return tiles


def export_fbx(ob, arm, path):
    """skinned mesh + its armature to FBX for Unreal (bind pose = the armature's rest pose)"""
    for o in bpy.context.scene.objects: o.select_set(False)
    ob.select_set(True); arm.select_set(True); bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={'ARMATURE', 'MESH'}, add_leaf_bones=False, bake_anim=False,
                             mesh_smooth_type='FACE', use_armature_deform_only=False, apply_unit_scale=True, apply_scale_options='FBX_SCALE_NONE',
                             axis_forward='-Z', axis_up='Y', primary_bone_axis='Y', secondary_bone_axis='X', colors_type='LINEAR',
                             armature_nodetype='NULL', use_mesh_modifiers=False, use_tspace=False)
