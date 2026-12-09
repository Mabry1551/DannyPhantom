"""Casper High: a roof and real ceilings (Danny and the camera stay under them). They cast no shadow, so the rooms keep their light.
Safe to run again (replaces its own pieces)."""
import sys, importlib, unreal
sys.path.insert(0, unreal.Paths.project_saved_dir() + "ClaudeBridge/lib")
import school_common as S; importlib.reload(S)
from school_common import box, UX, UY, FZ, H_INT, H_EXT
w = S.world()
for a in S.eas.get_all_level_actors():
    if str(a.get_folder_path()).startswith("School/Roof"):
        S.eas.destroy_actor(a)
R = "Roof"
# what you see from outside
roofs = [box(R, 0, 56, 0, 96, H_EXT, H_EXT + 30, "Asphalt", "School Roof"),
         box(R, -0.3, 56.3, -0.3, 0.3, H_EXT, H_EXT + 90, "Trim", "Roof Edge South"), box(R, -0.3, 56.3, 95.7, 96.3, H_EXT, H_EXT + 90, "Trim", "Roof Edge North"),
         box(R, -0.3, 0.3, 0, 96, H_EXT, H_EXT + 90, "Trim", "Roof Edge West"), box(R, 55.7, 56.3, 0, 96, H_EXT, H_EXT + 90, "Trim", "Roof Edge East")]
# real ceilings: room height everywhere, gym height over the gym. They stop Danny and the camera.
ceil = [box(R, 0, 28, 0, 96, H_INT, H_INT + 20, "WallInterior", "Ceiling West"), box(R, 28, 56, 0, 46, H_INT, H_INT + 20, "WallInterior", "Ceiling South-East"),
        box(R, 28, 56, 80, 96, H_INT, H_INT + 20, "WallInterior", "Ceiling North-East"), box(R, 28, 56, 46, 80, H_EXT - 30, H_EXT - 10, "WallInterior", "Ceiling Gym")]
C = unreal.CollisionChannel
for a in ceil + roofs:
    c = a.static_mesh_component
    c.set_collision_profile_name("BlockAll")
    c.set_editor_property("cast_shadow", False)          # so the rooms stay as bright as they were with no roof
    c.set_editor_property("can_ever_affect_navigation", False)
for a in ceil:
    c = a.static_mesh_component
    print(a.get_actor_label(), "camera:", c.get_collision_response_to_channel(C.ECC_CAMERA), "pawn:", c.get_collision_response_to_channel(C.ECC_PAWN), "shadow:", c.get_editor_property("cast_shadow"))
print("roof pieces:", len(roofs), "ceiling pieces:", len(ceil))
print("saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, S.MAP))
