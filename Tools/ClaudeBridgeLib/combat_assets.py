"""Assets the combat code looks for: the glow material used for hit flashes and warnings, and two new inputs
(Dodge: gamepad B / Left Alt; Switch Target: D-pad right / Q). Any map. Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
tools = unreal.AssetToolsHelpers.get_asset_tools(); mel = unreal.MaterialEditingLibrary
# ---- glow material: unlit, see-through, one colour ----
MP = "/Game/Materials/Combat/M_HitFlash"
if not eal.does_asset_exist(MP):
    m = tools.create_asset("M_HitFlash", "/Game/Materials/Combat", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT); m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    col = mel.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -500, 0); col.set_editor_property("parameter_name", "Colour"); col.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    amt = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -500, 250); amt.set_editor_property("parameter_name", "Strength"); amt.set_editor_property("default_value", 3.0)
    mul = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -250, 100)
    mel.connect_material_expressions(col, "", mul, "A"); mel.connect_material_expressions(amt, "", mul, "B")
    print("emissive wired:", mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR))
    mel.recompile_material(m); print("flash material made, saved:", eal.save_asset(MP, only_if_is_dirty=False))
else: print("flash material exists")
# ---- inputs ----
A = "/Game/ThirdPerson/Input/Actions/"
def action(name):
    if not eal.does_asset_exist(A + name):
        a = tools.create_asset(name, A[:-1], unreal.InputAction, None); a.set_editor_property("value_type", unreal.InputActionValueType.BOOLEAN); print("made", name, eal.save_asset(A + name, only_if_is_dirty=False))
    return eal.load_asset(A + name)
dodge, switch = action("IA_Dodge"), action("IA_SwitchTarget")
def K(n):
    k = unreal.Key(); k.set_editor_property("key_name", n); return k
for path in ("/Game/ThirdPerson/Input/IMC_Default", "/Game/ThirdPerson/Input/IMC_lockedOn"):
    imc = eal.load_asset(path); ms = imc.get_editor_property("default_key_mappings").get_editor_property("mappings")
    have = {(m.get_editor_property("action").get_name() if m.get_editor_property("action") else None, str(m.get_editor_property("key").get_editor_property("key_name"))) for m in ms}
    taken = {k for _, k in have}
    for act, keys in ((dodge, ("Gamepad_FaceButton_Right", "LeftAlt")), (switch, ("Gamepad_DPad_Right", "Q"))):
        for k in keys:
            if (act.get_name(), k) in have: continue
            if k in taken: print("  ", path.split("/")[-1], ": key", k, "is already used there, left alone"); continue
            imc.map_key(act, K(k)); print("  ", path.split("/")[-1], ":", act.get_name(), "->", k)
    print(path.split("/")[-1], "saved:", eal.save_asset(path, only_if_is_dirty=False))
