"""Paulina V2 shows untextured and frozen. Fixes:
1) Her materials (and any other character material made from the FBX import) use a plugin material
   (/InterchangeAssets/.../FBXLegacyPhongSurfaceMaterial). Plugin materials can't be marked "used with skeletal
   meshes", so in the game they fall back to the grey default. A copy is made in /Game with that flag on and the
   character material instances are moved onto it (same parameters, same textures).
2) SK_PaulinaV2 wears her school clothes (MI_PaulinaV2_Normal) in its first slot.
3) Each placed Paulina (M1, M5, M10) drops any leftover animation Blueprint class and gets her own idle and walk.
Prints what it found before changing anything. Backs up the mesh first."""
import unreal
eal = unreal.EditorAssetLibrary; mel = unreal.MaterialEditingLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "a map has unsaved changes"
ar = unreal.AssetRegistryHelpers.get_asset_registry()
P = "/Game/Characters/Paulina/V2/"
SK = P + "SK_PaulinaV2"; SCHOOL = P + "MI_PaulinaV2_Normal"
IDLE = P + "Animations/A_PaulinaV2_Idle"; WALK = P + "Animations/A_PaulinaV2_Walk"

sk = eal.load_asset(SK); skel = sk.get_editor_property("skeleton")
print("mesh skeleton:", skel.get_name() if skel else None)
for a in (IDLE, WALK):
    an = eal.load_asset(a); print(a.split("/")[-1], "skeleton:", an.get_editor_property("skeleton").get_name(), "length:", round(an.get_editor_property("sequence_length"), 2))
for i, m in enumerate(sk.get_editor_property("materials")):
    mi = m.get_editor_property("material_interface"); print("slot", i, m.get_editor_property("material_slot_name"), mi.get_path_name() if mi else None)

# 1) the parent material
mis = [a for a in ar.get_assets_by_path("/Game/Characters", True) if str(a.asset_class_path.asset_name) == "MaterialInstanceConstant"]
plugin_parent = None; moved = []
for d in mis:
    if str(d.package_name).startswith("/Game/Characters/Materials/"): continue      # the project copies made below
    mi = eal.load_asset(str(d.package_name)); par = mi.get_editor_property("parent")
    if par and par.get_path_name().startswith("/InterchangeAssets/"):
        plugin_parent = plugin_parent or par; moved.append(mi)
print("material instances on a plugin parent:", len(moved), "parent:", plugin_parent.get_path_name() if plugin_parent else None)
if plugin_parent:
    # the plugin instance sits on a plugin base material: copy both into the project, flag the base for skeletal meshes
    root = plugin_parent.get_base_material()
    BASE = "/Game/Characters/Materials/M_ImportedCharacterBase"; NEW = "/Game/Characters/Materials/MI_ImportedCharacter"
    if not eal.does_asset_exist(BASE):
        eal.duplicate_asset(root.get_path_name().split(".")[0], BASE)
    base = eal.load_asset(BASE)
    base.set_editor_property("used_with_skeletal_mesh", True)
    mel.recompile_material(base); eal.save_asset(BASE, only_if_is_dirty=False)
    if eal.does_asset_exist("/Game/Characters/Materials/M_ImportedCharacter"):
        eal.delete_asset("/Game/Characters/Materials/M_ImportedCharacter")      # half-made copy from the first try (mine)
    if not eal.does_asset_exist(NEW):
        eal.duplicate_asset(plugin_parent.get_path_name().split(".")[0], NEW)
    mid = eal.load_asset(NEW)
    if isinstance(mid, unreal.MaterialInstanceConstant):
        mel.set_material_instance_parent(mid, base); eal.save_asset(NEW, only_if_is_dirty=False)
    else:
        mid = base
    for mi in moved:
        mel.set_material_instance_parent(mi, mid); eal.save_loaded_asset(mi)
    print("base", root.get_path_name(), "-> copied; moved onto", mid.get_name(), ":", sorted(mi.get_name() for mi in moved))

# 2) school clothes on the mesh
if not eal.does_asset_exist("/Game/_Backups/PaulinaV2/SK_PaulinaV2"):
    eal.duplicate_asset(SK, "/Game/_Backups/PaulinaV2/SK_PaulinaV2"); eal.save_asset("/Game/_Backups/PaulinaV2/SK_PaulinaV2", only_if_is_dirty=False)
mats = list(sk.get_editor_property("materials")); school = eal.load_asset(SCHOOL)
m0 = mats[0]; m0.set_editor_property("material_interface", school); mats[0] = m0
sk.set_editor_property("materials", mats); print("mesh saved:", eal.save_asset(SK, only_if_is_dirty=False))

# 3) the placed Paulinas
idle = eal.load_asset(IDLE); walk = eal.load_asset(WALK)
for path, labels in (("/Game/ThirdPerson/Maps/CasperHigh/Casper_High", ("M1 Paulina NPC", "M5 Paulina")), ("/Game/ThirdPerson/Maps/NastyBurger/NastyBurger", ("M10 Paulina",))):
    les.load_level(path)
    for a in eas.get_all_level_actors():
        if a.get_actor_label() not in labels: continue
        m = a.get_editor_property("mesh")
        print(path.split("/")[-1], a.get_actor_label(), a.get_class().get_name(), "| mesh", m.get_skeletal_mesh_asset().get_name() if m.get_skeletal_mesh_asset() else None,
              "| anim class", m.get_editor_property("anim_class"), "| overrides", [o.get_name() if o else None for o in m.get_editor_property("override_materials")],
              "| idle", a.get_editor_property("idle_animation").get_name() if a.get_editor_property("idle_animation") else None)
        a.modify(); m.modify()
        m.set_editor_property("anim_class", None)
        m.set_editor_property("override_materials", [])
        m.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE); m.override_animation_data(idle, True, True, 0.0, 1.0)
        a.set_editor_property("idle_animation", idle)
        try: a.set_editor_property("walk_animation", walk)
        except Exception: pass
    print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
