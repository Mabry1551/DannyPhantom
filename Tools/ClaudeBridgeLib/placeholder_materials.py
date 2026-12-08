import unreal
eal = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
MASTER = "/Game/Materials/Master/M_Placeholder"
if not eal.does_asset_exist(MASTER):
    m = at.create_asset("M_Placeholder", "/Game/Materials/Master", unreal.Material, unreal.MaterialFactoryNew())
    col = MEL.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -500, -100)
    col.set_editor_property("parameter_name", "Color"); col.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1))
    rough = MEL.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -500, 150)
    rough.set_editor_property("parameter_name", "Roughness"); rough.set_editor_property("default_value", 0.8)
    metal = MEL.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -500, 300)
    metal.set_editor_property("parameter_name", "Metallic"); metal.set_editor_property("default_value", 0.0)
    MEL.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
    MEL.recompile_material(m)
    eal.save_asset(MASTER, only_if_is_dirty=False)
master = eal.load_asset(MASTER)
COLORS = {
    "Brick": ((0.36, 0.09, 0.06), 0.9, 0), "Trim": ((0.85, 0.80, 0.68), 0.8, 0), "Locker": ((0.10, 0.22, 0.55), 0.4, 0.3),
    "FloorTile": ((0.62, 0.62, 0.58), 0.35, 0), "WallInterior": ((0.80, 0.76, 0.62), 0.9, 0), "GymWood": ((0.55, 0.33, 0.14), 0.4, 0),
    "Grass": ((0.12, 0.30, 0.07), 1.0, 0), "Asphalt": ((0.05, 0.05, 0.055), 0.95, 0), "Concrete": ((0.45, 0.45, 0.43), 0.9, 0),
    "Curtain": ((0.45, 0.02, 0.04), 0.9, 0), "Metal": ((0.55, 0.56, 0.58), 0.35, 1), "White": ((0.9, 0.9, 0.9), 0.6, 0),
    "Leaves": ((0.08, 0.25, 0.05), 1.0, 0), "Bark": ((0.20, 0.12, 0.06), 1.0, 0), "Green": ((0.15, 0.85, 0.25), 0.5, 0),
    "Chalkboard": ((0.05, 0.15, 0.08), 0.8, 0), "Desk": ((0.45, 0.30, 0.16), 0.6, 0), "Glass": ((0.4, 0.55, 0.7), 0.1, 0.2),
    "Door": ((0.32, 0.18, 0.08), 0.7, 0), "Yellow": ((0.9, 0.7, 0.05), 0.6, 0),
}
made = []
for name, (rgb, rough, metal) in COLORS.items():
    path = "/Game/Materials/Placeholder/MI_PH_" + name
    mi = eal.load_asset(path) if eal.does_asset_exist(path) else at.create_asset("MI_PH_" + name, "/Game/Materials/Placeholder", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, master)
    MEL.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1))
    MEL.set_material_instance_scalar_parameter_value(mi, "Roughness", rough)
    MEL.set_material_instance_scalar_parameter_value(mi, "Metallic", metal)
    MEL.update_material_instance(mi)
    eal.save_asset(path, only_if_is_dirty=False)
    made.append(name)
print("placeholder colors:", len(made), made)
