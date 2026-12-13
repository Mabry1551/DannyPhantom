"""Fenton Works map: a stand-in Ops Center drum and dome on the house roof (the open world uses the user's own top
model; this map had none). Safe to run again (folder 'OpsCenter Exterior')."""
import unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(); assert w.get_name() == "FentonWorks", w.get_name()
for a in list(eas.get_all_level_actors()):
    if str(a.get_folder_path()) == "OpsCenter Exterior": eas.destroy_actor(a)
house = next(a for a in eas.get_all_level_actors() if a.get_actor_label() == "Boolean3")
o, e = house.get_actor_bounds(False)
TT = unreal.TraceTypeQuery.TRACE_TYPE_QUERY1
h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(o.x, o.y, o.z + e.z + 500), unreal.Vector(o.x, o.y, o.z), TT, True, [], unreal.DrawDebugTrace.NONE, True).to_tuple()
roof = h[4].z if h[0] else o.z + e.z
M = lambda n: eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + n)
def piece(label, shape, c, s, mat, pitch=0.0):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*c), unreal.Rotator(0, pitch, 0))
    m = a.static_mesh_component; m.set_static_mesh(eal.load_asset("/Engine/BasicShapes/" + shape)); m.set_material(0, M(mat))
    a.set_actor_scale3d(unreal.Vector(s[0] / 100.0, s[1] / 100.0, s[2] / 100.0)); a.set_actor_label(label); a.set_folder_path("OpsCenter Exterior"); return a
x, y = o.x, o.y
piece("Ops Drum", "Cylinder", (x, y, roof + 160), (900, 900, 320), "WallInterior")
piece("Ops Drum Band", "Cylinder", (x, y, roof + 300), (920, 920, 30), "Green")
piece("Ops Dome", "Sphere", (x, y, roof + 320), (880, 880, 560), "White")
piece("Ops Dome Slot", "Cube", (x + 300, y, roof + 470), (260, 80, 240), "Chalkboard", pitch=-35.0)
piece("Ops Antenna", "Cylinder", (x - 200, y + 200, roof + 760), (14, 14, 420), "Metal")
piece("Ops Dish", "Cone", (x + 200, y - 260, roof + 640), (180, 180, 70), "White", pitch=150.0)
print("roof at z %d over (%d, %d); stand-in Ops Center placed; saved:" % (roof, x, y), unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))
