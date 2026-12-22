"""20 Dec: exports the stand-in NPC mesh (TutorialTPP, the skeleton the town walk and idle animations use) to
Saved/ClaudeBridge/tmp/TutorialTPP.fbx so the new student and citizen models can be fitted and skinned to it.
Also lists the skeleton's bones and how the 10 NPC Blueprints set up their mesh. Changes nothing."""
import unreal, json
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
eal = unreal.EditorAssetLibrary
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
proj = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
mesh = unreal.load_object(None, "/Engine/Tutorial/SubEditors/TutorialAssets/Character/TutorialTPP.TutorialTPP")
skel = mesh.get_editor_property("skeleton")
print("mesh", mesh.get_path_name(), "| skeleton", skel.get_path_name())
print("materials", [str(m.get_editor_property("material_slot_name")) for m in mesh.get_editor_property("materials")])
out = proj + "Saved/ClaudeBridge/tmp/TutorialTPP.fbx"
t = unreal.AssetExportTask(); t.object = mesh; t.filename = out; t.automated = True; t.prompt = False; t.replace_identical = True
o = unreal.FbxExportOption()
for k, v in (("ascii", False), ("level_of_detail", False), ("collision", False), ("vertex_color", True), ("export_morph_targets", False), ("export_preview_mesh", False)):
    try: o.set_editor_property(k, v)
    except Exception as e: print("opt", k, e)
t.options = o
print("export ok:", unreal.Exporter.run_asset_export_task(t), out)
info = {}
for group, n_ in (("Students", "Student"), ("Citizens", "Citizen")):
    for i in range(1, 6):
        p = f"/Game/Characters/NPCs/{group}/BP_{n_}_{i}"
        bp = eal.load_asset(p)
        for h in sds.k2_gather_subobject_data_for_blueprint(bp):
            ob = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(sds.k2_find_subobject_data_from_handle(h))
            if isinstance(ob, unreal.SkeletalMeshComponent):
                sm = ob.get_editor_property("skeletal_mesh_asset")
                info[p] = dict(mesh=sm.get_path_name() if sm else None, loc=str(ob.get_editor_property("relative_location")),
                               rot=str(ob.get_editor_property("relative_rotation")), scale=str(ob.get_editor_property("relative_scale3d")),
                               mats=[m.get_name() if m else None for m in ob.get_editor_property("override_materials")])
for p, v in info.items(): print(p.split("/")[-1], v)
anims = eal.list_assets("/Engine/Tutorial/SubEditors/TutorialAssets/Character", recursive=False)
print("folder", [a.split(".")[-1] for a in anims])
