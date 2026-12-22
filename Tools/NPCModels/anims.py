"""Town walk and idle for the NPC skeleton (TutorialTPP), made from scratch: the tutorial's own pair hold a rifle. The walk is one second
a cycle at about 130 cm/s, legs placed by two-bone IK. python3 anims.py <any fbx with the skeleton> <outdir>"""
import bpy, sys, math, numpy as np
from mathutils import Matrix as M, Vector as V, Quaternion as Q
src, out = sys.argv[1], sys.argv[2]; R = lambda ax, d: M.Rotation(math.radians(d), 4, ax)
def make(name, idle):
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=src); sc = bpy.context.scene; sc.render.fps = 30
    for o in list(bpy.data.objects):
        if o.type == 'MESH': bpy.data.objects.remove(o)
    arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE'); act = arm.animation_data.action; f0, f1 = (int(round(x)) for x in act.frame_range); bones = list(arm.data.bones); rest = {b.name: b.matrix_local.copy() for b in bones}
    N = 120 if idle else 30; frames = range(0, N + 1); new = bpy.data.actions.new(name); arm.animation_data.action = new
    if hasattr(arm.animation_data, "action_slot") and not arm.animation_data.action_slot: arm.animation_data.action_slot = new.slots.new('OBJECT', arm.name)
    A = 39.0; ST = .6                              # half a step (cm) and the share of the cycle a foot is on the ground
    def foot(ph):                                  # phase 0 = heel strike -> (forward of the hip, lift, pitch: + toes down)
        ph %= 1.0
        if ph < ST:
            u = ph / ST; y = A - 2 * A * u; p = -17 * max(0, 1 - u / .16) + 34 * max(0, (u - .62) / .38) ** 1.5; return y, 0.0, p
        u = (ph - ST) / (1 - ST); e = u * u * (3 - 2 * u); return -A + 2 * A * e, 9.5 * math.sin(math.pi * u) ** 1.2 * (1 - .25 * u), 34 * (1 - u) ** 2 * (1 - u * .3) - 17 * u ** 1.6
    for f in frames:
        P = {}; t = f / N * 2 * math.pi; ph = f / N; s = 0 if idle else -math.cos(t - .15)       # s = 1: the right foot is ahead (the left strikes at frame 0)
        br = math.sin(t * 2) if idle else 0; look = (6 * math.sin(t) + 3 * math.sin(2 * t + 1)) if idle else 0
        for b in bones:
            n = b.name; par = P[b.parent.name] if b.parent else None; base = par @ rest[b.parent.name].inverted() @ rest[n] if par else rest[n].copy(); W = None; sd = 1 if n.endswith('_l') else -1; k = n[:-2]
            if n == 'pelvis' and not idle:
                P[n] = R('Z', s * 5) @ R('Y', 2.2 * math.sin(t)) @ rest[n]; P[n].translation = rest[n].translation + V((1.6 * math.sin(t), 0, -3.4 - 1.7 * math.cos(2 * t - .5))); arm.pose.bones[n].matrix_basis = base.inverted() @ P[n]
            elif k in ('thigh', 'calf', 'foot', 'ball') and not idle:
                y, lift, pitch = foot(ph + (0 if sd > 0 else .5)); hip = P.get('thigh_' + n[-1], base).translation; an0, ba0 = rest['foot_' + n[-1]].translation, rest['ball_' + n[-1]].translation
                heel = max(0, pitch); piv = V((0, ba0.y, 0)); rel = R('X', pitch) @ (V((0, an0.y - piv.y, an0.z))) if heel else V((0, an0.y - piv.y, an0.z))       # the heel lifts round the ball of the foot
                if pitch < 0: h = V((0, an0.y + 5, 0)); rel = R('X', pitch) @ V((0, an0.y - h.y, an0.z)) + (h - piv)
                tgt = V((0, piv.y + rel.y - y, max(rel.z, 5) + lift)); d = tgt - hip; d.x = 0; kn0 = rest['calf_' + n[-1]].translation; th0 = rest['thigh_' + n[-1]].translation; v1 = kn0 - th0; v2 = an0 - kn0; l1, l2 = math.hypot(v1.y, v1.z), math.hypot(v2.y, v2.z)
                L = min(math.hypot(d.y, d.z), (l1 + l2) * .998); ang = lambda y_, z_: math.degrees(math.atan2(y_, -z_)); dir_ = ang(d.y, d.z); bend = math.degrees(math.acos(max(-1, min(1, (l1 * l1 + L * L - l2 * l2) / (2 * l1 * L))))); a1 = dir_ - bend; ky, kz = l1 * math.sin(math.radians(a1)), -l1 * math.cos(math.radians(a1))
                a2 = ang(L * math.sin(math.radians(dir_)) - ky, -L * math.cos(math.radians(dir_)) - kz); W = R('X', {'thigh': a1 - ang(v1.y, v1.z), 'calf': a2 - ang(v2.y, v2.z), 'foot': pitch, 'ball': pitch - heel * .85}[k])
                rr = (W.to_3x3() @ rest[n].to_3x3()).to_4x4(); rr.translation = base.translation; P[n] = rr; arm.pose.bones[n].matrix_basis = base.inverted() @ P[n]
            elif k in ('thigh', 'calf', 'foot', 'ball') or n == 'pelvis' or n.startswith('ik_'): P[n] = base; arm.pose.bones[n].matrix_basis = M()
            else:
                if n.startswith('spine'): i = int(n[-1]); W = R('Z', (-1 if not idle else 0) * -s * 2.2 * i) @ R('X', (1.6 if not idle else -.3) + br * .5 * (i > 1))
                elif n == 'neck_01': W = R('Z', look * .4) @ R('X', 2)
                elif n == 'head': W = R('Z', look) @ R('X', -1 + br * .4)
                elif k == 'clavicle': W = R('Y', sd * (3 + br * .6))
                elif k.startswith('upperarm'): W = R('X', -s * sd * 21 + (3 if not idle else 1)) @ R('Y', sd * (74 + br * .5))
                elif k.startswith('lowerarm') or k == 'hand': W = R('X', -s * sd * 25 - (17 if not idle else 11) - (4 if k == 'hand' else 0)) @ R('Y', sd * (83 if k != 'hand' else 86))
                elif k[:-3] in ('index', 'middle', 'ring', 'pinky'): W = P['hand_' + n[-1]] @ rest['hand_' + n[-1]].inverted() @ R('Y', sd * (14 + 13 * int(k[-1]) + {'index': 0, 'middle': 3, 'ring': 6, 'pinky': 9}[k[:-3]]))
                if W is None: P[n] = base
                else: rr = (W.to_3x3() @ rest[n].to_3x3()).to_4x4(); rr.translation = base.translation; P[n] = rr
                arm.pose.bones[n].matrix_basis = base.inverted() @ P[n]
            pb = arm.pose.bones[n]; pb.rotation_mode = 'QUATERNION'; pb.keyframe_insert('rotation_quaternion', frame=f); pb.keyframe_insert('location', frame=f)
    sc.frame_start, sc.frame_end = frames[0], frames[-1]; arm.name = "Root"
    for o in sc.objects: o.select_set(o == arm)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(filepath=f"{out}/{name}.fbx", use_selection=True, object_types={'ARMATURE'}, add_leaf_bones=False, bake_anim=True, bake_anim_use_all_bones=True, bake_anim_use_nla_strips=False, bake_anim_use_all_actions=False, bake_anim_simplify_factor=0, use_armature_deform_only=False, apply_scale_options='FBX_SCALE_NONE', axis_forward='-Z', axis_up='Y', primary_bone_axis='Y', secondary_bone_axis='X', armature_nodetype='NULL')
make("A_NPC_Walk", False); make("A_NPC_Idle", True)
