"""Five kinds of townsperson and five kinds of student, all Blueprint children of one parent (BP_NPC_Base, a DP Citizen).
Each kind has its own mesh slot, colour and size; until real models arrive they share the stand-in mesh.
To give a kind its real model: open its Blueprint, pick the Mesh component, set the Skeletal Mesh and materials.
Safe to run again (existing Blueprints are kept, only missing ones are made)."""
import unreal
eal = unreal.EditorAssetLibrary; mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
D = "/Game/Characters/NPCs"
mesh = unreal.load_object(None, "/Engine/Tutorial/SubEditors/TutorialAssets/Character/TutorialTPP.TutorialTPP")
slots = len(mesh.get_editor_property("materials"))

mp = D + "/Materials/M_NPC_StandIn"
if not eal.does_asset_exist(mp):
    M = tools.create_asset("M_NPC_StandIn", D + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
    M.set_editor_property("used_with_skeletal_mesh", True)
    c = mel.create_material_expression(M, unreal.MaterialExpressionVectorParameter, -400, 0)
    c.set_editor_property("parameter_name", "Tint"); c.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1))
    mel.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    r = mel.create_material_expression(M, unreal.MaterialExpressionConstant, -400, 250); r.set_editor_property("r", 0.85)
    mel.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(M); eal.save_asset(mp, only_if_is_dirty=False)
M = eal.load_asset(mp)

def srgb(h):
    f = lambda v: (v / 255.0 / 12.92) if v / 255.0 <= 0.04045 else ((v / 255.0 + 0.055) / 1.055) ** 2.4
    return unreal.LinearColor(f(int(h[0:2], 16)), f(int(h[2:4], 16)), f(int(h[4:6], 16)), 1.0)
def mesh_template(bp):
    for h in sds.k2_gather_subobject_data_for_blueprint(bp):
        o = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(sds.k2_find_subobject_data_from_handle(h))
        if isinstance(o, unreal.SkeletalMeshComponent): return o
    raise RuntimeError("no mesh component in " + bp.get_name())
def make_bp(name, folder, parent):
    path = folder + "/" + name
    if eal.does_asset_exist(path): return eal.load_asset(path), False
    f = unreal.BlueprintFactory(); f.set_editor_property("parent_class", parent)
    return tools.create_asset(name, folder, unreal.Blueprint, f), True

base, new = make_bp("BP_NPC_Base", D, unreal.DPCitizen)
if new:
    t = mesh_template(base)
    t.set_editor_property("skeletal_mesh_asset", mesh)
    t.set_editor_property("relative_rotation", unreal.Rotator(0, 0, -90))      # the stand-in faces +Y
    unreal.BlueprintEditorLibrary.compile_blueprint(base); eal.save_asset(D + "/BP_NPC_Base", only_if_is_dirty=False)
KINDS = {
    "Citizens": [("BP_Citizen_1", "2F7F86", 1.00), ("BP_Citizen_2", "C9A23A", 1.05), ("BP_Citizen_3", "A6452F", 0.97), ("BP_Citizen_4", "4F6491", 1.08), ("BP_Citizen_5", "7B7F66", 0.95)],
    "Students": [("BP_Student_1", "D23B3B", 0.90), ("BP_Student_2", "4FA8E0", 0.93), ("BP_Student_3", "8A55C7", 0.88), ("BP_Student_4", "F08A2B", 0.95), ("BP_Student_5", "4DAA57", 0.91)],
}
made = {}
for group, kinds in KINDS.items():
    made[group] = []
    for name, colour, size in kinds:
        mi_path = D + "/Materials/MI_" + name[3:]
        if not eal.does_asset_exist(mi_path):
            mi = tools.create_asset("MI_" + name[3:], D + "/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
            mi.set_editor_property("parent", M)
            mel.set_material_instance_vector_parameter_value(mi, "Tint", srgb(colour))
            eal.save_asset(mi_path, only_if_is_dirty=False)
        mi = eal.load_asset(mi_path)
        bp, new = make_bp(name, D + "/" + group, base.generated_class())
        if new:
            t = mesh_template(bp)
            if not t.get_editor_property("skeletal_mesh_asset"): t.set_editor_property("skeletal_mesh_asset", mesh)
            t.set_editor_property("relative_rotation", unreal.Rotator(0, 0, -90))
            t.set_editor_property("override_materials", [mi] * slots)
            t.set_editor_property("relative_scale3d", unreal.Vector(size, size, size))
            unreal.BlueprintEditorLibrary.compile_blueprint(bp); eal.save_asset(D + "/" + group + "/" + name, only_if_is_dirty=False)
        t = mesh_template(bp)
        print(name, "new" if new else "kept", "| mesh:", t.get_editor_property("skeletal_mesh_asset").get_name() if t.get_editor_property("skeletal_mesh_asset") else None, "| material:", [m.get_name() for m in t.get_editor_property("override_materials")][:1], "| yaw:", t.get_editor_property("relative_rotation").yaw)
        made[group].append(bp.generated_class())
CITIZENS, STUDENTS = made["Citizens"], made["Students"]
