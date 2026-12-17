"""Imports the models added on 17 Dec 2026 from SourceAssets (FBX + four textures each):
  Vehicles/FentonAssaultVehicle  -> /Game/Objects/Vehicles/FentonAssaultVehicle   (static)
  Vehicles/TracksAndWheels       -> /Game/Objects/Vehicles/TracksAndWheels        (static: the vehicle not yet built)
  Characters/PhantomMechSuit     -> /Game/Characters/PhantomMech/Static           (static: the suit as it stands in its pod)
  Characters/PhantomMechAnimated -> /Game/Characters/PhantomMech                  (skeletal, with its nine animations)
Each gets a material instance of M_MeshyPBR. Safe to run again (a model whose mesh exists is not imported twice)."""
import unreal
eal = unreal.EditorAssetLibrary; tools = unreal.AssetToolsHelpers.get_asset_tools(); mel = unreal.MaterialEditingLibrary
ar = unreal.AssetRegistryHelpers.get_asset_registry()
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
SRC = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + "SourceAssets/"
def run(path, dest, name=None, options=None):
    t = unreal.AssetImportTask(); t.filename = path; t.destination_path = dest; t.automated = True; t.replace_existing = True; t.save = True
    if name: t.destination_name = name
    if options: t.options = options
    tools.import_asset_tasks([t]); return [str(p) for p in t.get_editor_property("imported_object_paths")]
def cls(p): return str(eal.find_asset_data(p.split(".")[0]).asset_class_path.asset_name)
def material(src, name, dest):
    tex = {}
    for kind, suffix in (("BaseColor", ""), ("Normal", "_normal"), ("Roughness", "_roughness"), ("Metallic", "_metallic")):
        tp = dest + "/T_" + name + suffix
        if not eal.does_asset_exist(tp): run(src + name + suffix + ".png", dest, "T_" + name + suffix)
        t = eal.load_asset(tp)
        if kind == "Normal": t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP); t.set_editor_property("srgb", False)
        elif kind != "BaseColor": t.set_editor_property("srgb", False)
        eal.save_asset(tp, only_if_is_dirty=False); tex[kind] = t
    mp = dest + "/MI_" + name
    mi = eal.load_asset(mp) if eal.does_asset_exist(mp) else tools.create_asset("MI_" + name, dest, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, eal.load_asset("/Game/Materials/Master/M_MeshyPBR"))
    for kind, t in tex.items(): mel.set_material_instance_texture_parameter_value(mi, kind, t)
    mel.update_material_instance(mi); eal.save_asset(mp, only_if_is_dirty=False); return mi
def static(folder, name, dest):
    src = SRC + folder + "/" + name + "/"; mp = dest + "/SM_" + name
    if not eal.does_asset_exist(mp):
        ui = unreal.FbxImportUI()
        for k, v in (("automated_import_should_detect_type", False), ("import_mesh", True), ("import_as_skeletal", False), ("import_materials", False), ("import_textures", False), ("import_animations", False)): ui.set_editor_property(k, v)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
        d = ui.get_editor_property("static_mesh_import_data"); d.set_editor_property("combine_meshes", True); d.set_editor_property("auto_generate_collision", False)
        got = run(src + name + ".fbx", dest, "SM_" + name, ui)
        if not eal.does_asset_exist(mp): raise RuntimeError("%s: no static mesh came out (%s)" % (name, got))
    m = eal.load_asset(mp); m.set_material(0, material(src, name, dest))
    m.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    eal.save_asset(mp, only_if_is_dirty=False); b = m.get_bounding_box()
    print("%s: %d triangles, box (%.0f, %.0f, %.0f) to (%.0f, %.0f, %.0f)" % (name, m.get_num_triangles(0), b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z)); return m
static("Vehicles", "FentonAssaultVehicle", "/Game/Objects/Vehicles/FentonAssaultVehicle")
static("Vehicles", "TracksAndWheels", "/Game/Objects/Vehicles/TracksAndWheels")
static("Characters", "PhantomMechSuit", "/Game/Characters/PhantomMech/Static")
# ---------------------------------------------------------------- the animated mech
dest = "/Game/Characters/PhantomMech"; name = "PhantomMechAnimated"; sk = dest + "/SK_PhantomMech"
if not eal.does_asset_exist(sk):
    ui = unreal.FbxImportUI()
    for k, v in (("automated_import_should_detect_type", False), ("import_mesh", True), ("import_as_skeletal", True), ("import_animations", True), ("import_materials", False), ("import_textures", False), ("create_physics_asset", True)): ui.set_editor_property(k, v)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    got = run(SRC + "Characters/" + name + "/" + name + ".fbx", dest, "SK_PhantomMech", ui)
    print("animated mech imported:", len(got), "assets")
mesh = eal.load_asset(sk)
mi = material(SRC + "Characters/" + name + "/", name, dest)
new = []
for m in mesh.get_editor_property("materials"):
    n = unreal.SkeletalMaterial(); n.set_editor_property("material_interface", mi); n.set_editor_property("material_slot_name", m.get_editor_property("material_slot_name"))
    try: n.set_editor_property("imported_material_slot_name", m.get_editor_property("imported_material_slot_name"))
    except Exception: pass
    new.append(n)
mesh.set_editor_property("materials", new); eal.save_asset(sk, only_if_is_dirty=False)
print("animated mech material:", [m.get_editor_property("material_interface").get_name() for m in mesh.get_editor_property("materials")])
# animations: SK_PhantomMech_Anim_<take> -> A_PhantomMech_<take>
for a in ar.get_assets_by_path(dest, recursive=False):
    n = str(a.asset_name)
    if str(a.asset_class_path.asset_name) == "AnimSequence" and not n.startswith("A_"):
        take = n.replace("SK_PhantomMech_Anim_", "").replace("SK_PhantomMech_", "").replace("mixamo.com", "Take").replace("|", "_")
        new = dest + "/A_PhantomMech_" + "".join(ch if ch.isalnum() else "_" for ch in take)
        if not eal.does_asset_exist(new): eal.rename_asset(str(a.package_name), new)
for a in ar.get_assets_by_path(dest, recursive=False): print("  ", str(a.asset_class_path.asset_name), str(a.asset_name))
b = mesh.get_bounds(); print("animated mech bounds: origin (%.0f, %.0f, %.0f) extent (%.0f, %.0f, %.0f)" % (b.origin.x, b.origin.y, b.origin.z, b.box_extent.x, b.box_extent.y, b.box_extent.z))
