"""A colourable copy of the user's shield material, for every main ghost's shield:
/Game/Powers/Shields/M_Shield_Tinted (settings: Colour, Opacity) and a pink one for Ember, MI_Shield_Ember.
The original ShieldMat is not changed. Safe to run again (it skips what exists)."""
import unreal
eal = unreal.EditorAssetLibrary; mel = unreal.MaterialEditingLibrary; MP = unreal.MaterialProperty
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
SRC, DST, PINK = "/Game/Powers/EctoShield/ShieldMat", "/Game/Powers/Shields/M_Shield_Tinted", "/Game/Powers/Shields/MI_Shield_Ember"
if not eal.does_asset_exist(DST):
    m = eal.duplicate_asset(SRC, DST)
    col = mel.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -900, -300); col.set_editor_property("parameter_name", "Colour"); col.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    op = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -900, 300); op.set_editor_property("parameter_name", "Opacity"); op.set_editor_property("default_value", 1.0)
    for prop, y in ((MP.MP_EMISSIVE_COLOR, -200), (MP.MP_BASE_COLOR, -500)):
        node = mel.get_material_property_input_node(m, prop)
        if not node: print("  nothing feeds", prop); continue
        out = mel.get_material_property_input_node_output_name(m, prop)
        grey = mel.create_material_expression(m, unreal.MaterialExpressionDesaturation, -600, y); one = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -750, y + 80); one.set_editor_property("r", 1.0)
        mul = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -400, y)
        print("  ", prop, "fed by", node.get_class().get_name(), "| wired:", mel.connect_material_expressions(node, out, grey, ""), mel.connect_material_expressions(one, "", grey, "Fraction"),
              mel.connect_material_expressions(grey, "", mul, "A"), mel.connect_material_expressions(col, "", mul, "B"), mel.connect_material_property(mul, "", prop))
    node = mel.get_material_property_input_node(m, MP.MP_OPACITY)
    if node:
        out = mel.get_material_property_input_node_output_name(m, MP.MP_OPACITY); mul = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -400, 300)
        print("   opacity fed by", node.get_class().get_name(), "| wired:", mel.connect_material_expressions(node, out, mul, "A"), mel.connect_material_expressions(op, "", mul, "B"), mel.connect_material_property(mul, "", MP.MP_OPACITY))
    else: print("   opacity had no input; the Opacity setting now drives it:", mel.connect_material_property(op, "", MP.MP_OPACITY))
    mel.recompile_material(m); print("tinted shield material saved:", eal.save_asset(DST, only_if_is_dirty=False))
else: print("exists:", DST)
m = eal.load_asset(DST)
print("settings:", [str(x) for x in mel.get_vector_parameter_names(m)], [str(x) for x in mel.get_scalar_parameter_names(m)])
if not eal.does_asset_exist(PINK):
    mi = unreal.AssetToolsHelpers.get_asset_tools().create_asset("MI_Shield_Ember", "/Game/Powers/Shields", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, m); mel.set_material_instance_vector_parameter_value(mi, "Colour", unreal.LinearColor(1.0, 0.18, 0.75, 1.0))
    print("pink shield for Ember saved:", eal.save_asset(PINK, only_if_is_dirty=False))
