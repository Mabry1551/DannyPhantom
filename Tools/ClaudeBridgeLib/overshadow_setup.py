"""Overshadow set-up: the IA_Overshadow input (controller Y / keyboard R) in IMC_Default, a cut-down IMC_Overshadow used while
Danny is inside someone (move, look, sprint, pause, map, Overshadow only), and the two placeholder sounds.
Backs up the mapping contexts first. Safe to run again."""
import os, unreal
eal = unreal.EditorAssetLibrary
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
I = "/Game/ThirdPerson/Input/"; BK = "/Game/_Backups/Overshadow/"
for n in ("IMC_Default", "IMC_lockedOn"):
    if not eal.does_asset_exist(BK + n): print("backup", n, bool(eal.duplicate_asset(I + n, BK + n)), eal.save_asset(BK + n, only_if_is_dirty=False))
A = I + "Actions/IA_Overshadow"
if not eal.does_asset_exist(A):
    a = unreal.AssetToolsHelpers.get_asset_tools().create_asset("IA_Overshadow", I + "Actions", unreal.InputAction, None)
    a.set_editor_property("value_type", unreal.InputActionValueType.BOOLEAN); print("made IA_Overshadow", eal.save_asset(A, only_if_is_dirty=False))
act = eal.load_asset(A)
def K(n):
    k = unreal.Key(); k.set_editor_property("key_name", n); return k
def mappings(imc): return imc.get_editor_property("default_key_mappings").get_editor_property("mappings")
imc = eal.load_asset(I + "IMC_Default")
have = {(m.get_editor_property("action").get_name() if m.get_editor_property("action") else None, str(m.get_editor_property("key").get_editor_property("key_name"))) for m in mappings(imc)}
taken = {k for _, k in have}
for k in ("Gamepad_FaceButton_Top", "R"):
    if ("IA_Overshadow", k) in have: continue
    if k in taken: raise RuntimeError("key %s is already used in IMC_Default" % k)
    imc.map_key(act, K(k)); print("IMC_Default: IA_Overshadow ->", k)
print("IMC_Default saved:", eal.save_asset(I + "IMC_Default", only_if_is_dirty=False))
# the cut-down context: a copy of IMC_Default (keeps the stick and WASD set-up) with everything else taken out
O = I + "IMC_Overshadow"
if eal.does_asset_exist(O): eal.delete_asset(O)        # (my own asset, rebuilt from the current IMC_Default)
only = eal.duplicate_asset(I + "IMC_Default", O)
KEEP = {"IA_Move", "IA_Look", "IA_Sprint", "IA_Pause", "IA_Map", "IA_Overshadow"}
gone = sorted({m.get_editor_property("action").get_name() for m in mappings(only) if m.get_editor_property("action") and m.get_editor_property("action").get_name() not in KEEP})
for m in list(mappings(only)):
    a = m.get_editor_property("action")
    if a and a.get_name() not in KEEP: only.unmap_all_keys_from_action(a)
print("IMC_Overshadow keeps:", sorted({m.get_editor_property("action").get_name() for m in mappings(only) if m.get_editor_property("action")}), "| took out:", gone, "| saved:", eal.save_asset(O, only_if_is_dirty=False))
# sounds (a placeholder is only imported when no asset of that name exists, so your own replacements are never overwritten)
src = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir() + "SourceAssets/Audio/SFX/Game"); dest = "/Game/Audio/SFX/Game"; tasks = []
for f in ("SFX_OvershadowEnter.wav", "SFX_OvershadowExit.wav"):
    if eal.does_asset_exist(dest + "/" + f[:-4]): continue
    t = unreal.AssetImportTask(); t.set_editor_property("filename", os.path.join(src, f)); t.set_editor_property("destination_path", dest)
    t.set_editor_property("automated", True); t.set_editor_property("save", True); t.set_editor_property("replace_existing", False); tasks.append(t)
if tasks: unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
print("sounds:", [eal.does_asset_exist(dest + "/" + n) for n in ("SFX_OvershadowEnter", "SFX_OvershadowExit")])
print("dirty:", [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages() + unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()])
