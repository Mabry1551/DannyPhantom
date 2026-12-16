"""The 13 Dec models' meshes point their first material slot at a material that was never made ("Material"), so they
show grey. Each folder has its own MI_<name>: put it in the empty slot. Backs up each mesh first."""
import unreal
eal = unreal.EditorAssetLibrary
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
ar = unreal.AssetRegistryHelpers.get_asset_registry()
for d in ar.get_assets_by_path("/Game/Characters", True):
    if str(d.asset_class_path.asset_name) != "SkeletalMesh": continue
    p = str(d.package_name); folder = p.rsplit("/", 1)[0]; name = p.rsplit("/", 1)[1][3:] if p.rsplit("/", 1)[1].startswith("SK_") else None
    if not name: continue
    sk = eal.load_asset(p); mats = list(sk.get_editor_property("materials"))
    if not mats or mats[0].get_editor_property("material_interface"): continue
    mi_path = "%s/MI_%s" % (folder, name)
    if not eal.does_asset_exist(mi_path): print("no material for", p); continue
    bk = "/Game/_Backups/ModelSlots/SK_%s" % name
    if not eal.does_asset_exist(bk): eal.duplicate_asset(p, bk); eal.save_asset(bk, only_if_is_dirty=False)
    m0 = mats[0]; m0.set_editor_property("material_interface", eal.load_asset(mi_path)); mats[0] = m0
    sk.set_editor_property("materials", mats); print(p, "->", "MI_" + name, "saved:", eal.save_asset(p, only_if_is_dirty=False))
