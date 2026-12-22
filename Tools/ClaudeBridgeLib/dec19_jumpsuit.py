"""19 Dec: the Fenton jumpsuit for the M2 locker. Imports SourceAssets/Props/Jumpsuit/SM_Jumpsuit.obj (made by
make_jumpsuit.py beside it) as /Game/Props/Jumpsuit/SM_Jumpsuit, gives it its own materials (white suit, black collar,
belt, gloves and boots, grey zipper and hanger, dark soles) and puts it on the "M2 Jumpsuit" prop in FentonWorks in
place of the white cube, hanging from the locker rail. Safe to run again (a new export replaces the mesh)."""
import unreal
eal = unreal.EditorAssetLibrary; AT = unreal.AssetToolsHelpers.get_asset_tools(); mel = unreal.MaterialEditingLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem); ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
ELS = unreal.EditorLoadingAndSavingUtils
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
D = "/Game/Props/Jumpsuit"; TMP = D + "/_Import"; SRC = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + "SourceAssets/Props/Jumpsuit/SM_Jumpsuit.obj"
# ---- mesh
t = unreal.AssetImportTask(); t.filename = SRC; t.destination_path = TMP; t.automated = True; t.replace_existing = True; t.save = False
AT.import_asset_tasks([t])
got = [str(p).split(".")[0] for p in t.imported_object_paths]; print("imported:", got)
mesh_tmp = next((p for p in got if p.split("/")[-1] == "SM_Jumpsuit"), None)
assert mesh_tmp, "the OBJ did not import"
if eal.does_asset_exist(D + "/SM_Jumpsuit"):
    old = eal.load_asset(D + "/SM_Jumpsuit"); new = eal.load_asset(mesh_tmp)
    eal.consolidate_assets(old, [new])             # (keep the asset the map already points at; take the new shape)
else:
    assert eal.rename_asset(mesh_tmp, D + "/SM_Jumpsuit")
for a in eal.list_assets(TMP, recursive=True): eal.delete_asset(a.split(".")[0])
eal.delete_directory(TMP)
mesh = eal.load_asset(D + "/SM_Jumpsuit")
unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).remove_collisions(mesh)
# ---- materials: one lit parent with colour, roughness and metal; an instance per part
P = D + "/M_Jumpsuit"
if not eal.does_asset_exist(P):
    m = AT.create_asset("M_Jumpsuit", D, unreal.Material, unreal.MaterialFactoryNew()); m.set_editor_property("two_sided", True)
    c = mel.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -500, -200); c.set_editor_property("parameter_name", "Colour"); c.set_editor_property("default_value", unreal.LinearColor(0.85, 0.85, 0.88, 1))
    r = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -500, 0); r.set_editor_property("parameter_name", "Roughness"); r.set_editor_property("default_value", 0.75)
    t_ = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -500, 120); t_.set_editor_property("parameter_name", "Metallic"); t_.set_editor_property("default_value", 0.0)
    f = mel.create_material_expression(m, unreal.MaterialExpressionFresnel, -700, 300); f.set_editor_property("exponent", 3.0)
    sh = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -700, 450); sh.set_editor_property("parameter_name", "Sheen"); sh.set_editor_property("default_value", 0.06)
    mul = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -350, 330); mel.connect_material_expressions(f, "", mul, "A"); mel.connect_material_expressions(sh, "", mul, "B")
    mul2 = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -200, 330); mel.connect_material_expressions(mul, "", mul2, "A"); mel.connect_material_expressions(c, "", mul2, "B")
    mel.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR); mel.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(t_, "", unreal.MaterialProperty.MP_METALLIC); mel.connect_material_property(mul2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m); eal.save_asset(P, only_if_is_dirty=False)
LOOK = {"White": ((0.86, 0.87, 0.9), 0.78, 0.0, 0.10), "Black": ((0.018, 0.018, 0.022), 0.42, 0.0, 0.04),
        "Trim": ((0.55, 0.57, 0.6), 0.3, 1.0, 0.0), "Sole": ((0.06, 0.06, 0.065), 0.6, 0.0, 0.0)}
MI = {}
for k, (col, rough, metal, sheen) in LOOK.items():
    p = D + "/MI_Jumpsuit_" + k
    mi = eal.load_asset(p) if eal.does_asset_exist(p) else AT.create_asset("MI_Jumpsuit_" + k, D, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, eal.load_asset(P))
    mel.set_material_instance_vector_parameter_value(mi, "Colour", unreal.LinearColor(col[0], col[1], col[2], 1))
    for n, v in (("Roughness", rough), ("Metallic", metal), ("Sheen", sheen)): mel.set_material_instance_scalar_parameter_value(mi, n, v)
    eal.save_asset(p, only_if_is_dirty=False); MI[k] = mi
slots = []
for i, sm in enumerate(mesh.get_editor_property("static_materials")):
    name = str(sm.get_editor_property("material_slot_name")); key = next((k for k in LOOK if k.lower() in name.lower()), None); slots.append((i, name, key))
    if key: mesh.set_material(i, MI[key])
print("slots:", slots); eal.save_asset(D + "/SM_Jumpsuit", only_if_is_dirty=False)
b = mesh.get_bounding_box(); print("bounds", b.min, b.max)
# ---- on the M2 jumpsuit prop in Fenton Works, hanging from the locker rail
came = ues.get_editor_world().get_path_name().split(".")[0]
assert not ELS.get_dirty_map_packages(), "unsaved map"
les.load_level("/Game/ThirdPerson/Maps/FentonWorks/FentonWorks")
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
jp = acts["M2 Jumpsuit"]; rail = acts.get("Suit Locker Rail")
prop = jp.get_editor_property("prop"); jp.modify(); prop.modify()
prop.set_static_mesh(mesh)
for i in range(prop.get_num_materials()): prop.set_material(i, mesh.get_material(i))
rail_z = rail.get_actor_location().z if rail else jp.get_actor_location().z + 90.0
prop.set_editor_property("relative_scale3d", unreal.Vector(1, 1, 1)); prop.set_editor_property("relative_rotation", unreal.Rotator(0, 0, 0))
prop.set_editor_property("relative_location", unreal.Vector(0, 0, rail_z - jp.get_actor_location().z - 1.0))      # hook on the rail
print("suit on the prop; hook at z %.0f (rail %.0f)" % (jp.get_actor_location().z + rail_z - jp.get_actor_location().z - 1.0, rail_z))
import sys, importlib
sys.path.insert(0, unreal.Paths.project_saved_dir() + "ClaudeBridge/lib"); import snap; importlib.reload(snap)
l = jp.get_actor_location()
print(snap.shots([("jumpsuit_locker", (l.x - 260, l.y - 60, l.z + 40), (l.x, l.y, l.z)), ("jumpsuit_close", (l.x - 150, l.y + 40, l.z + 10), (l.x, l.y, l.z))], bias=1.5))
print("saved:", les.save_current_level())
les.load_level(came)
