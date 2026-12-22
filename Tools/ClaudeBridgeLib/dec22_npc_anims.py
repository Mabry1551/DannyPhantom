"""22 Dec: townspeople get their own walk and idle. The tutorial pair they used (Tutorial_Walk_Fwd, Tutorial_Idle) is a rifle stance.
Imports SourceAssets/Characters/NPCs/Animations/A_NPC_*.fbx and swaps every walk/idle slot in every map and cutscene. Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary; AT = unreal.AssetToolsHelpers.get_asset_tools(); E = unreal.EditorLoadingAndSavingUtils; AR = unreal.AssetRegistryHelpers.get_asset_registry()
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not E.get_dirty_map_packages(), "unsaved map"
SK = unreal.load_object(None, "/Engine/Tutorial/SubEditors/TutorialAssets/Character/TutorialTPP_Skeleton.TutorialTPP_Skeleton"); D = "/Game/Characters/NPCs/Animations"
SRC = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + "SourceAssets/Characters/NPCs/Animations/"
for n in ("A_NPC_Walk", "A_NPC_Idle"):
    ui = unreal.FbxImportUI()
    for k, v in (("import_mesh", False), ("import_as_skeletal", False), ("import_animations", True), ("import_materials", False), ("import_textures", False), ("create_physics_asset", False), ("skeleton", SK), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION), ("automated_import_should_detect_type", False)): ui.set_editor_property(k, v)
    t = unreal.AssetImportTask(); t.filename = SRC + n + ".fbx"; t.destination_path = D; t.destination_name = n; t.automated = True; t.replace_existing = True; t.save = False; t.options = ui; AT.import_asset_tasks([t])
    got = [str(x).split(".")[0] for x in t.imported_object_paths]
    if not eal.does_asset_exist(D + "/" + n) and len(got) == 1: assert eal.rename_asset(got[0], D + "/" + n)      # (the importer adds the take's name)
    a = eal.load_asset(D + "/" + n); assert isinstance(a, unreal.AnimSequence), (n, [str(x) for x in t.imported_object_paths]); print(n, "length %.2f" % a.get_play_length(), "skeleton ok", a.get_editor_property("skeleton") == SK, eal.save_asset(D + "/" + n, only_if_is_dirty=False))
NEW = {"Tutorial_Walk_Fwd": eal.load_asset(D + "/A_NPC_Walk"), "Tutorial_Idle": eal.load_asset(D + "/A_NPC_Idle")}
def swap(a):
    n = 0
    for p in ("walk_animation", "idle_animation", "walk_anim", "idle_anim", "run_animation"):
        try: v = a.get_editor_property(p)
        except Exception: continue
        if v and v.get_name() in NEW and v.get_path_name().startswith("/Engine/"): a.modify(); a.set_editor_property(p, NEW[v.get_name()]); n += 1
    return n
for m in ("Beach/Beach", "CasperHigh/Casper_High", "NastyBurger/NastyBurger", "VladsMansion/VladsMansion", "OpenWorld/OpenWorldMap"):
    assert les.load_level("/Game/ThirdPerson/Maps/" + m)
    if "OpenWorld" in m:
        W = unreal.WorldPartitionBlueprintLibrary; W.load_actors([d.guid for d in W.get_actor_descs() if d.native_class and d.native_class.get_name().startswith("DP")])
    print(m, "slots swapped", sum(swap(a) for a in eas.get_all_level_actors()), "saved", E.save_dirty_packages(True, False))
for s in AR.get_assets_by_class(unreal.TopLevelAssetPath("/Script/LevelSequence", "LevelSequence")):
    if not str(s.package_name).startswith("/Game/") or "_Backups" in str(s.package_name): continue
    q = s.get_asset(); n = 0
    for b in q.get_bindings():
        for tr in b.get_tracks():
            for sec in tr.get_sections():
                if isinstance(sec, unreal.MovieSceneSkeletalAnimationSection):
                    p = sec.get_editor_property("params"); v = p.get_editor_property("animation")
                    if v and v.get_name() in NEW and v.get_path_name().startswith("/Engine/"): p.set_editor_property("animation", NEW[v.get_name()]); sec.set_editor_property("params", p); n += 1
    if n: print(s.asset_name, "sections", n, eal.save_asset(str(s.package_name), only_if_is_dirty=False))
o = unreal.AssetRegistryDependencyOptions()
AR.scan_paths_synchronous(["/Game"], True)
for k in NEW: print("still using", k, [str(x) for x in AR.get_referencers("/Engine/Tutorial/SubEditors/TutorialAssets/Character/" + k, o) or [] if str(x).startswith("/Game") and "_Backups" not in str(x)][:8])
