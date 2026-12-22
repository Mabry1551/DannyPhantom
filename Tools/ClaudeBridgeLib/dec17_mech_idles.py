"""Dec 17, item 11: imports ONLY the three idle animations (Idle_5, Idle_8, Idle_10) from the owner's newer PhantomMech
export onto the existing skeleton SK_PhantomMech_Skeleton, as A_PhantomMech_Idle_5/_8/_10. Animation-only: the mesh,
the pod and the materials are untouched. The other takes in the file are imported into a temporary folder and removed
again (they already exist). If the bones do not match, the importer refuses and nothing changes. Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary; ar = unreal.AssetRegistryHelpers.get_asset_registry()
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
DEST = "/Game/Characters/PhantomMech"; TMP = "/Game/Characters/PhantomMech/_IdleImport"
want = {"Idle_5", "Idle_8", "Idle_10"}
if all(eal.does_asset_exist(DEST + "/A_PhantomMech_" + w) for w in want):
    print("idles already imported")
else:
    src = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + "SourceAssets/Characters/PhantomMechAnimated_WithIdles/PhantomMechAnimated_WithIdles.fbx"
    ui = unreal.FbxImportUI()
    for k, v in (("automated_import_should_detect_type", False), ("import_mesh", False), ("import_as_skeletal", True), ("import_animations", True),
                 ("import_materials", False), ("import_textures", False), ("create_physics_asset", False)): ui.set_editor_property(k, v)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)
    ui.set_editor_property("skeleton", eal.load_asset(DEST + "/SK_PhantomMech_Skeleton"))
    t = unreal.AssetImportTask(); t.filename = src; t.destination_path = TMP; t.automated = True; t.replace_existing = True; t.save = False; t.options = ui
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    got = [str(p) for p in t.imported_object_paths]; print("imported to temp:", len(got))
    kept = []
    for a in ar.get_assets_by_path(TMP, recursive=False):
        n = str(a.asset_name); take = next((w for w in want if n.endswith(w) or ("_" + w + "_") in n or n.endswith(w.replace("_", ""))), None)
        if take and str(a.asset_class_path.asset_name) == "AnimSequence" and not eal.does_asset_exist(DEST + "/A_PhantomMech_" + take):
            if eal.rename_asset(str(a.package_name), DEST + "/A_PhantomMech_" + take): kept.append(take); eal.save_asset(DEST + "/A_PhantomMech_" + take, only_if_is_dirty=False)
    for a in ar.get_assets_by_path(TMP, recursive=False): eal.delete_asset(str(a.package_name))      # (copies of takes the game already has)
    eal.delete_directory(TMP)
    print("kept:", kept, "| names in the file were:", [p.split("/")[-1].split(".")[0] for p in got])
for w in sorted(want): print(" ", w, eal.does_asset_exist(DEST + "/A_PhantomMech_" + w))
