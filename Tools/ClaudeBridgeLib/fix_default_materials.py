"""Materials that showed as the grey default in game:
1. A black unlit material for the portal effect's mesh (the effect used the engine's BlackUnlitMaterial, which cannot carry the
   Niagara-mesh usage flag, so in game that mesh drew as the grey default). Makes /Game/Objects/Portal/PortalOpen/Material/M_PortalBlack.
2. My hit-flash material lacked the skeletal-mesh usage flag (flashes on characters drew as the default material): flag set.
3. The placeholder colours' parent lacked the Nanite usage flag: flag set.
Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary; mel = unreal.MaterialEditingLibrary
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
P = "/Game/Objects/Portal/PortalOpen/Material/M_PortalBlack"
if not eal.does_asset_exist(P):
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_PortalBlack", P.rsplit("/", 1)[0], unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    c = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -300, 0); c.set_editor_property("constant", unreal.LinearColor(0, 0, 0, 1))
    mel.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
else:
    m = eal.load_asset(P)
for f in ("used_with_niagara_mesh_particles", "used_with_niagara_sprites", "used_with_niagara_ribbons"): m.set_editor_property(f, True)
mel.recompile_material(m); print("portal black material:", eal.save_asset(P, only_if_is_dirty=False))
def flag(path, prop):
    mat = eal.load_asset(path)
    while isinstance(mat, unreal.MaterialInstance): mat = mat.get_editor_property("parent")
    if not mat.get_editor_property(prop):
        mat.set_editor_property(prop, True); mel.recompile_material(mat)
        print(mat.get_path_name().split(".")[0], prop, "set:", eal.save_asset(mat.get_path_name().split(".")[0], only_if_is_dirty=False))
    else: print(mat.get_path_name().split(".")[0], prop, "already set")
flag("/Game/Materials/Combat/M_HitFlash", "used_with_skeletal_mesh")
flag("/Game/Materials/Placeholder/MI_PH_Yellow", "used_with_nanite")
ar = unreal.AssetRegistryHelpers.get_asset_registry(); opt = unreal.AssetRegistryDependencyOptions(True, True, True, True, True)
print("Material_001 used by:", sorted(str(d) for d in ar.get_referencers("/Game/Objects/Portal/PortalOpen/Material/Material_001", opt)))
