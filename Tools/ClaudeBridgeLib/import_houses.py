"""Imports the three house models from SourceAssets/Houses (FBX + four textures each) into /Game/Objects/Houses/New,
builds a material instance of M_MeshyPBR for each, and turns on Nanite and exact collision. Safe to run again
(it skips a house whose mesh already exists)."""
import unreal
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
SRC = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + "SourceAssets/Houses/"
DEST = "/Game/Objects/Houses/New/"
HOUSES = ["BlueCornerTownhouse", "BlueManor", "WeatherVaneHouse"]
RESULT = {}
def import_file(path, dest, options=None):
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", path); t.set_editor_property("destination_path", dest)
    t.set_editor_property("automated", True); t.set_editor_property("replace_existing", True); t.set_editor_property("save", True)
    if options: t.set_editor_property("options", options)
    tools.import_asset_tasks([t])
    return [str(p) for p in t.get_editor_property("imported_object_paths")]
for name in HOUSES:
    dest = DEST + name
    mesh_path = dest + "/SM_" + name
    if not eal.does_asset_exist(mesh_path):
        ui = unreal.FbxImportUI()
        ui.set_editor_property("import_mesh", True); ui.set_editor_property("import_as_skeletal", False)
        ui.set_editor_property("import_materials", False); ui.set_editor_property("import_textures", False); ui.set_editor_property("import_animations", False)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
        d = ui.get_editor_property("static_mesh_import_data")
        d.set_editor_property("combine_meshes", True); d.set_editor_property("auto_generate_collision", False)
        try: d.set_editor_property("build_nanite", True)
        except Exception as e: print("build_nanite option skipped:", e)
        got = import_file(SRC + name + "/" + name + ".fbx", dest, ui)
        print(name, "imported:", got)
        src_mesh = next((g for g in got if eal.find_asset_data(g.split(".")[0]).asset_class_path.asset_name == "StaticMesh"), None) if got else None
        if not src_mesh: raise RuntimeError("no static mesh came out of " + name)
        if src_mesh.split(".")[0] != mesh_path:
            eal.rename_asset(src_mesh.split(".")[0], mesh_path)
    mesh = eal.load_asset(mesh_path)
    tex = {}
    for kind, suffix in (("BaseColor", ""), ("Normal", "_normal"), ("Roughness", "_roughness"), ("Metallic", "_metallic")):
        tp = dest + "/T_" + name + suffix
        if not eal.does_asset_exist(tp):
            got = import_file(SRC + name + "/" + name + suffix + ".png", dest)
            if got and got[0].split(".")[0] != tp: eal.rename_asset(got[0].split(".")[0], tp)
        t = eal.load_asset(tp)
        if kind == "Normal":
            t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP); t.set_editor_property("srgb", False)
        elif kind != "BaseColor":
            t.set_editor_property("srgb", False)
        eal.save_asset(tp, only_if_is_dirty=True)
        tex[kind] = t
    mi_path = dest + "/MI_" + name
    mi = eal.load_asset(mi_path) if eal.does_asset_exist(mi_path) else tools.create_asset("MI_" + name, dest, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, eal.load_asset("/Game/Materials/Master/M_MeshyPBR"))
    for kind, t in tex.items():
        mel.set_material_instance_texture_parameter_value(mi, kind, t)
    eal.save_asset(mi_path, only_if_is_dirty=False)
    mesh.set_material(0, mi)
    ns = mesh.get_editor_property("nanite_settings"); ns.set_editor_property("enabled", True); mesh.set_editor_property("nanite_settings", ns)
    bs = mesh.get_editor_property("body_setup")
    bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    eal.save_asset(mesh_path, only_if_is_dirty=False)
    b = mesh.get_bounding_box()
    RESULT[name] = (b.min, b.max)
    print(name, "triangles:", mesh.get_num_triangles(0), "materials:", [m.material_interface.get_name() if m.material_interface else None for m in mesh.static_materials],
          "box min (%.0f, %.0f, %.0f) max (%.0f, %.0f, %.0f)" % (b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z))
