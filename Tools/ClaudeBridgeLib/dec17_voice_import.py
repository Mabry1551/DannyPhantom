"""Dec 17: imports the Danny / Sam / Tucker voice clips in tmp/voice/dst_wav as /Game/Audio/Dialogue/Voice/<Row>
(the dialogue system plays a clip by its row name). Clips already imported are left alone. Not while Play is running."""
import glob, os, unreal
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
d = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()) + "ClaudeBridge/tmp/voice/dst_wav/"
tasks = []
for f in sorted(glob.glob(d + "*.wav")):
    name = os.path.splitext(os.path.basename(f))[0]
    if unreal.EditorAssetLibrary.does_asset_exist("/Game/Audio/Dialogue/Voice/" + name): continue
    t = unreal.AssetImportTask(); t.filename = f; t.destination_path = "/Game/Audio/Dialogue/Voice"; t.destination_name = name
    t.automated = True; t.replace_existing = False; t.save = True; tasks.append(t)
if tasks: unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
print("imported", sum(1 for t in tasks if list(t.imported_object_paths)), "of", len(tasks))
