"""20 Dec: the new student and townsperson models. Imports SourceAssets/Characters/NPCs/<Model>/SK_NPC_<Model>.fbx
(made by Tools/NPCModels/run.py) onto the stand-in's skeleton (TutorialTPP), so the town walk and idle animations
play on them unchanged. One lit cartoon material (M_NPC_Toon: slot colour x the baked shading in the vertex colours)
and an instance per slot per Blueprint, so the 10 Blueprints share 4 models in different colours.
Backs up each Blueprint to /Game/_Backups/NPCModels first. Safe to run again (new exports replace the meshes)."""
import unreal
eal = unreal.EditorAssetLibrary; AT = unreal.AssetToolsHelpers.get_asset_tools(); mel = unreal.MaterialEditingLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); ELS = unreal.EditorLoadingAndSavingUtils
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
_mine = [p.get_name() for p in list(ELS.get_dirty_map_packages()) + list(ELS.get_dirty_content_packages()) if not p.get_name().startswith("/Game/Props/Jumpsuit/")]
assert not _mine, "unsaved packages: %s" % _mine
proj = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
STAND = unreal.load_object(None, "/Engine/Tutorial/SubEditors/TutorialAssets/Character/TutorialTPP.TutorialTPP")
SKEL = STAND.get_editor_property("skeleton")
D = "/Game/Characters/NPCs/Models"; MD = "/Game/Characters/NPCs/Materials"
MODELS = ["StudentA", "StudentB", "CitizenA", "CitizenB"]

# ---------------------------------------------------------------- meshes
meshes = {}
for name in MODELS:
    src = proj + f"SourceAssets/Characters/NPCs/{name}/SK_NPC_{name}.fbx"
    ui = unreal.FbxImportUI()
    for k, v in (("import_mesh", True), ("import_as_skeletal", True), ("import_animations", False), ("import_materials", False),
                 ("import_textures", False), ("create_physics_asset", False), ("skeleton", SKEL),
                 ("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)):
        ui.set_editor_property(k, v)
    smd = ui.get_editor_property("skeletal_mesh_import_data")
    for k, v in (("import_morph_targets", False), ("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE),
                 ("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS), ("update_skeleton_reference_pose", False),
                 ("use_t0_as_ref_pose", False), ("convert_scene", True)):
        try: smd.set_editor_property(k, v)
        except Exception as e: print("option", k, e)
    t = unreal.AssetImportTask()
    for k, v in (("filename", src), ("destination_path", D + "/" + name), ("destination_name", "SK_NPC_" + name), ("automated", True),
                 ("replace_existing", True), ("save", False), ("options", ui)):
        t.set_editor_property(k, v)
    AT.import_asset_tasks([t])
    got = [str(p).split(".")[0] for p in t.get_editor_property("imported_object_paths")]
    path = D + f"/{name}/SK_NPC_{name}"
    assert eal.does_asset_exist(path), f"{name} did not import: {got}"
    m = eal.load_asset(path); meshes[name] = m
    sk = m.get_editor_property("skeleton")
    b = m.get_bounds()
    print(name, "| skeleton", sk.get_name() if sk else None, "| same as stand-in:", sk == SKEL, "| size", b.box_extent, "| origin", b.origin,
          "| slots", [str(s.get_editor_property("material_slot_name")) for s in m.get_editor_property("materials")])
    for extra in got:
        if extra != path and eal.does_asset_exist(extra) and "PhysicsAsset" in extra: eal.delete_asset(extra)

# ---------------------------------------------------------------- material
P = MD + "/M_NPC_Toon"
if not eal.does_asset_exist(P):
    M = AT.create_asset("M_NPC_Toon", MD, unreal.Material, unreal.MaterialFactoryNew())
    M.set_editor_property("used_with_skeletal_mesh", True)
    col = mel.create_material_expression(M, unreal.MaterialExpressionVectorParameter, -900, -200)
    col.set_editor_property("parameter_name", "Colour"); col.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    vc = mel.create_material_expression(M, unreal.MaterialExpressionVertexColor, -900, 0)
    gp = mel.create_material_expression(M, unreal.MaterialExpressionScalarParameter, -900, 150)
    gp.set_editor_property("parameter_name", "VCPower"); gp.set_editor_property("default_value", 0.4545)
    pw = mel.create_material_expression(M, unreal.MaterialExpressionPower, -650, 0)
    mel.connect_material_expressions(vc, "", pw, "Base"); mel.connect_material_expressions(gp, "", pw, "Exp")
    mul = mel.create_material_expression(M, unreal.MaterialExpressionMultiply, -450, -100)
    mel.connect_material_expressions(col, "", mul, "A"); mel.connect_material_expressions(pw, "", mul, "B")
    mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    r = mel.create_material_expression(M, unreal.MaterialExpressionScalarParameter, -450, 100)
    r.set_editor_property("parameter_name", "Roughness"); r.set_editor_property("default_value", 0.62)
    mel.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    sp = mel.create_material_expression(M, unreal.MaterialExpressionScalarParameter, -450, 220)
    sp.set_editor_property("parameter_name", "Specular"); sp.set_editor_property("default_value", 0.35)
    mel.connect_material_property(sp, "", unreal.MaterialProperty.MP_SPECULAR)
    fr = mel.create_material_expression(M, unreal.MaterialExpressionFresnel, -650, 360); fr.set_editor_property("exponent", 3.0)
    rim = mel.create_material_expression(M, unreal.MaterialExpressionScalarParameter, -650, 480)
    rim.set_editor_property("parameter_name", "Rim"); rim.set_editor_property("default_value", 0.08)
    m1 = mel.create_material_expression(M, unreal.MaterialExpressionMultiply, -450, 400); mel.connect_material_expressions(fr, "", m1, "A"); mel.connect_material_expressions(rim, "", m1, "B")
    m2 = mel.create_material_expression(M, unreal.MaterialExpressionMultiply, -250, 400); mel.connect_material_expressions(m1, "", m2, "A"); mel.connect_material_expressions(mul, "", m2, "B")
    mel.connect_material_property(m2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(M); eal.save_asset(P, only_if_is_dirty=False)
M = eal.load_asset(P)

def srgb(h):
    f = lambda v: (v / 255.0 / 12.92) if v / 255.0 <= 0.04045 else ((v / 255.0 + 0.055) / 1.055) ** 2.4
    return unreal.LinearColor(f(int(h[0:2], 16)), f(int(h[2:4], 16)), f(int(h[4:6], 16)), 1.0)

def mi(name, colour, rough):
    p = MD + "/" + name
    x = eal.load_asset(p) if eal.does_asset_exist(p) else AT.create_asset(name, MD, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(x, M)
    mel.set_material_instance_vector_parameter_value(x, "Colour", srgb(colour))
    mel.set_material_instance_scalar_parameter_value(x, "Roughness", rough)
    eal.save_asset(p, only_if_is_dirty=False); return x

DETAIL = mi("MI_NPC_Detail", "FFFFFF", 0.5)
ROUGH = {"Skin": 0.55, "Hair": 0.45, "Top": 0.8, "Bottom": 0.75}
# Blueprint -> (model, {slot: colour})
LOOKS = {
    "Students/BP_Student_1": ("StudentA", dict(Top="D23B3B", Bottom="39598C", Hair="3B2416", Skin="F2BE9A")),
    "Students/BP_Student_2": ("StudentB", dict(Top="2E5A3C", Bottom="4A4F72", Hair="A35A26", Skin="F7D2B6")),
    "Students/BP_Student_3": ("StudentA", dict(Top="4FA8E0", Bottom="2B3A55", Hair="D9B45C", Skin="E8B48E")),
    "Students/BP_Student_4": ("StudentB", dict(Top="7A2338", Bottom="5A5F68", Hair="1E1A1A", Skin="8D5A3B")),
    "Students/BP_Student_5": ("StudentA", dict(Top="8A55C7", Bottom="9C8A62", Hair="231A14", Skin="C68B62")),
    "Citizens/BP_Citizen_1": ("CitizenA", dict(Top="4C5461", Bottom="454B55", Hair="5A4636", Skin="EAB892")),
    "Citizens/BP_Citizen_2": ("CitizenB", dict(Top="C9A873", Bottom="33333D", Hair="33201A", Skin="B07D5A")),
    "Citizens/BP_Citizen_3": ("CitizenA", dict(Top="2B3657", Bottom="2B3242", Hair="A7A49E", Skin="F0C6A6")),
    "Citizens/BP_Citizen_4": ("CitizenB", dict(Top="A6452F", Bottom="222228", Hair="E0C27A", Skin="F3CFB3")),
    "Citizens/BP_Citizen_5": ("CitizenA", dict(Top="6E5240", Bottom="4A3E34", Hair="1C1816", Skin="6B4430")),
}
first = {}
for bp_rel, (model, cols) in LOOKS.items():
    bp_name = bp_rel.split("/")[-1]; m = meshes[model]
    mats = {s: mi(f"MI_{bp_name[3:]}_{s}", c, ROUGH[s]) for s, c in cols.items()}; mats["Detail"] = DETAIL
    order = [str(s.get_editor_property("material_slot_name")) for s in m.get_editor_property("materials")]
    ov = [mats.get(s, DETAIL) for s in order]
    first.setdefault(model, ov)
    p = "/Game/Characters/NPCs/" + bp_rel; bk = "/Game/_Backups/NPCModels/" + bp_name
    if not eal.does_asset_exist(bk): eal.duplicate_asset(p, bk)
    bp = eal.load_asset(p)
    tmpl = None
    for h in sds.k2_gather_subobject_data_for_blueprint(bp):
        o = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(sds.k2_find_subobject_data_from_handle(h))
        if isinstance(o, unreal.SkeletalMeshComponent): tmpl = o; break
    assert tmpl, "no mesh component in " + bp_name
    tmpl.set_editor_property("skeletal_mesh_asset", m)
    tmpl.set_editor_property("override_materials", ov)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp); eal.save_asset(p, only_if_is_dirty=False)
    print(bp_name, "->", model, "| scale", tmpl.get_editor_property("relative_scale3d"), "| yaw", tmpl.get_editor_property("relative_rotation").yaw)

# each model shows its first Blueprint's colours by itself, and gets lower-detail versions for distance
smes = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
for name, m in meshes.items():
    sl = m.get_editor_property("materials")
    for i, s in enumerate(sl): s.set_editor_property("material_interface", first[name][i])
    m.set_editor_property("materials", sl)
    try:
        ok = smes.regenerate_lod(m, 3, False, False)
        print(name, "LODs regenerated:", ok, "| LOD count", smes.get_lod_count(m))
    except Exception as e:
        print(name, "LODs not made:", e)
    eal.save_asset(D + f"/{name}/SK_NPC_{name}", only_if_is_dirty=False)
print("done")
