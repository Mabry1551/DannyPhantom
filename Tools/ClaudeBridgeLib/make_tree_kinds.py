"""Makes five stand-in tree models (one mesh each, so a real model can replace each later by swapping the mesh):
/Game/Environment/Trees/SM_Tree_Round, _Pine, _Bushy, _Tall, _Palm. Any map. Safe to run again (it skips ones that exist)."""
import math, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
sms = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
BASE = "/Game/Environment/Trees/"
O = unreal.Vector(0, 0, 50000.0)          # built high above the map, then cleaned up
def part(shape, mat, loc, size, pitch=0.0, roll=0.0):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(O.x + loc[0], O.y + loc[1], O.z + loc[2]), unreal.Rotator(roll, pitch, 0))
    c = a.static_mesh_component; c.set_static_mesh(eal.load_asset("/Engine/BasicShapes/" + shape)); c.set_material(0, eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + mat))
    a.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0)); return a
KINDS = {
 "Round": lambda: [part("Cylinder", "Bark", (0, 0, 220), (60, 60, 440)), part("Sphere", "Leaves", (0, 0, 560), (480, 480, 440))],
 "Pine":  lambda: [part("Cylinder", "Bark", (0, 0, 150), (45, 45, 300))] + [part("Cone", "Green", (0, 0, 330 + i * 190), (420 - i * 100, 420 - i * 100, 330)) for i in range(3)],
 "Bushy": lambda: [part("Cylinder", "Bark", (0, 0, 160), (70, 70, 320)), part("Sphere", "Leaves", (-110, 40, 400), (380, 380, 330)), part("Sphere", "Green", (130, -30, 440), (360, 360, 320)), part("Sphere", "Leaves", (10, 60, 580), (330, 330, 300))],
 "Tall":  lambda: [part("Cylinder", "Bark", (0, 0, 200), (40, 40, 400)), part("Sphere", "Green", (0, 0, 680), (240, 240, 820))],
 "Palm":  lambda: [part("Cylinder", "Bark", (25, 0, 300), (38, 38, 610), pitch=-5.0)] + [part("Cone", "Leaves", (50 + math.cos(i / 6.0 * 2 * math.pi) * 150, math.sin(i / 6.0 * 2 * math.pi) * 150, 590), (90, 90, 330), pitch=-105.0 * math.cos(i / 6.0 * 2 * math.pi), roll=105.0 * math.sin(i / 6.0 * 2 * math.pi)) for i in range(6)] + [part("Sphere", "Bark", (50, 0, 610), (70, 70, 60))],
}
for name, make in KINDS.items():
    path = BASE + "SM_Tree_" + name
    if eal.does_asset_exist(path): print("exists:", path); continue
    parts = make()
    o = unreal.MergeStaticMeshActorsOptions(); o.base_package_name = BASE + "Tree_" + name;   # the merge tool adds "SM_" itself
    o.base_package_name = o.base_package_name; o.destroy_source_actors = True; o.spawn_merged_actor = False
    s = o.mesh_merging_settings
    for k, v in (('merge_materials', False), ('merge_physics_data', False), ('pivot_point_at_zero', False)):
        try: s.set_editor_property(k, v)
        except Exception: pass
    sms.merge_static_mesh_actors(parts, o)
    for p in parts:
        try: eas.destroy_actor(p)
        except Exception: pass
    m = eal.load_asset(path)
    b = m.get_bounds()
    bs = m.get_editor_property("body_setup"); bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    print(name, "origin", [round(v) for v in (b.origin.x, b.origin.y, b.origin.z)], "half", [round(v) for v in (b.box_extent.x, b.box_extent.y, b.box_extent.z)], "mats", len(m.static_materials), "saved:", eal.save_asset(path, only_if_is_dirty=False))
