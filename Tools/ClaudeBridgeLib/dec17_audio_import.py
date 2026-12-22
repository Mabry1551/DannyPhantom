"""Dec 17: imports the converted audio in tmp/sfx/wav (made from tmp/sfx/mp3 with ffmpeg) by name:
  SFX_*         -> /Game/Audio/SFX/Game       (played by name through UGameSoundLibrary)
  Amb_*         -> /Game/Audio/Ambience       (looping; the ambience system finds them by map or area name)
  Mus_*, Sting_* -> /Game/Audio/Music          (Mus_* loop)
  anything else -> /Game/Audio/Dialogue/Voice (a dialogue row's voice clip)
Existing assets are left alone. Not while Play is running."""
import glob, os, unreal, json
eal = unreal.EditorAssetLibrary
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
d = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()) + "ClaudeBridge/tmp/sfx/wav/"
def folder(n): return "/Game/Audio/SFX/Game" if n.startswith("SFX_") else "/Game/Audio/Ambience" if n.startswith("Amb_") else "/Game/Audio/Music" if n.startswith(("Mus_", "Sting_")) else "/Game/Audio/Dialogue/Voice"
tasks = []
for f in sorted(glob.glob(d + "*.wav")):
    n = os.path.splitext(os.path.basename(f))[0]
    if eal.does_asset_exist(folder(n) + "/" + n): continue
    t = unreal.AssetImportTask(); t.filename = f; t.destination_path = folder(n); t.destination_name = n
    t.automated = True; t.replace_existing = False; t.save = True; tasks.append(t)
if tasks: unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
loops = 0
for t in tasks:
    n = t.destination_name
    if n.startswith(("Amb_", "Mus_")):
        w = eal.load_asset(folder(n) + "/" + n)
        if w: w.set_editor_property("looping", True); eal.save_asset(folder(n) + "/" + n, only_if_is_dirty=False); loops += 1
print("imported", sum(1 for t in tasks if list(t.imported_object_paths)), "of", len(tasks), "| set to loop:", loops)
