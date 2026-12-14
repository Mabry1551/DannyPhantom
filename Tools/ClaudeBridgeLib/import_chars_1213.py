"""Imports the character models added on 13 Dec 2026 (Meshy, Mixamo-named rigs) from SourceArt/Characters1213.
Each character: the first FBX brings the mesh, skeleton, material and its animation(s); the rest are animations
on that skeleton. Assets are renamed to SK_/A_/MI_/T_ names. Paulina V2 also gets one material per outfit.
Safe to rerun: a character whose SK_ already exists is skipped (set FORCE to reimport)."""
import os, unreal

FORCE = False
eal = unreal.EditorAssetLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
ar = unreal.AssetRegistryHelpers.get_asset_registry()
SRC = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + "SourceArt/Characters1213/"

# name, destination, mesh FBX, more animation FBX
CHARS = [
    ("PaulinaV2", "/Game/Characters/Paulina/V2", "PaulinaV2_All", []),
    ("Dani", "/Game/Characters/Dani", "Dani_Walk", ["Dani_Run", "Dani_Skip", "Dani_Talk"]),
    ("DanPhantom", "/Game/Characters/DanPhantom", "DanPhantom_All", []),
    ("Johnny13", "/Game/Characters/Johnny13", "Johnny13_All", []),
    ("Kitty", "/Game/Characters/Kitty", "Kitty_Idle", ["Kitty_Walk", "Kitty_Slash"]),
    ("Skulker", "/Game/Characters/Skulker", "Skulker_Run", ["Skulker_Shoot", "Skulker_JumpHang"]),
    ("SpectraHuman", "/Game/Characters/Spectra/Human", "SpectraHuman_Idle", ["SpectraHuman_Talk"]),
    ("SpectraPhantom", "/Game/Characters/Spectra/Phantom", "SpectraPhantom_Idle", ["SpectraPhantom_Run", "SpectraPhantom_Talk"]),
    ("Star", "/Game/Characters/Star", "Star_Idle", ["Star_Walk"]),
    ("Technus", "/Game/Characters/Technus", "Technus_Idle", ["Technus_Walk", "Technus_Cast", "Technus_Cast2"]),
    ("Valerie", "/Game/Characters/Valerie", "Valerie_Idle", ["Valerie_Walk", "Valerie_Run"]),
    ("DannyRobotSuit", "/Game/Characters/danny/RobotSuit", "DannyRobotSuit_Roll", []),
]
PAULINA_OUTFITS = ["Normal", "Cheer", "Dance", "AtHome", "PhantomFan", "Base"]
out = []

def assets_in(path):
    return [a for a in ar.get_assets_by_path(path, recursive=True)]

def fbx_task(fn, dest, name, skeleton=None):
    t = unreal.AssetImportTask()
    t.filename = fn; t.destination_path = dest; t.destination_name = name
    t.automated = True; t.replace_existing = True; t.save = True
    ui = unreal.FbxImportUI()
    ui.set_editor_property("automated_import_should_detect_type", False)
    ui.set_editor_property("import_as_skeletal", True)
    ui.set_editor_property("import_animations", True)
    if skeleton is None:
        ui.set_editor_property("import_mesh", True)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
        ui.set_editor_property("import_materials", True)
        ui.set_editor_property("import_textures", True)
        ui.set_editor_property("create_physics_asset", True)
    else:
        ui.set_editor_property("import_mesh", False)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)
        ui.set_editor_property("import_materials", False)
        ui.set_editor_property("import_textures", False)
        ui.set_editor_property("skeleton", skeleton)
    t.options = ui
    at.import_asset_tasks([t])
    return [str(p) for p in t.get_editor_property("imported_object_paths")]

def tex_task(fn, dest, name):
    t = unreal.AssetImportTask()
    t.filename = fn; t.destination_path = dest; t.destination_name = name
    t.automated = True; t.replace_existing = True; t.save = True
    at.import_asset_tasks([t])
    return eal.load_asset(dest + "/" + name)

def rename(old, new):
    if old != new and eal.does_asset_exist(old) and not eal.does_asset_exist(new):
        eal.rename_asset(old, new)
        return True
    return False

def tidy(name, dest, first):
    """SK_x_Anim[_Take] -> A_x_Take, Material_0* -> MI_x / T_x_*"""
    suffix = first.split("_", 1)[1] if "_" in first else "Anim"
    for a in assets_in(dest):
        n = str(a.asset_name); p = str(a.package_name); folder = p.rsplit("/", 1)[0]
        cls = str(a.asset_class_path.asset_name)
        if cls == "AnimSequence" and n.startswith("SK_%s_Anim" % name):
            take = n[len("SK_%s_Anim" % name):].lstrip("_") or suffix
            rename(p, "%s/Animations/A_%s_%s" % (dest, name, take.replace(" ", "_")))
        elif n == "Material_0":
            rename(p, "%s/MI_%s" % (dest, name))
        elif n.startswith("Material_0_"):
            kind = {"baseColor": "D", "normal": "N", "roughness": "R", "metallic": "M"}.get(n[len("Material_0_"):], n[len("Material_0_"):])
            rename(p, "%s/Textures/T_%s_%s" % (dest, name, kind))

for name, dest, first, more in CHARS:
    sk = "%s/SK_%s" % (dest, name)
    if eal.does_asset_exist(sk) and not FORCE:
        out.append("%s: already imported, skipped" % name)
        continue
    r = fbx_task(SRC + "%s/%s.fbx" % (name, first), dest, "SK_" + name)
    skel = eal.load_asset("%s/SK_%s_Skeleton" % (dest, name))
    if not skel:
        out.append("%s: IMPORT FAILED %s" % (name, r)); continue
    for f in more:
        fbx_task(SRC + "%s/%s.fbx" % (name, f), dest + "/Animations", "A_%s_%s" % (name, f.split("_", 1)[1]), skel)
    tidy(name, dest, first)
    mesh = eal.load_asset(sk)
    b = mesh.get_bounds()
    out.append("%s: height %.0f cm, anims %s" % (name, b.box_extent.z * 2,
               sorted(str(a.asset_name) for a in assets_in(dest) if str(a.asset_class_path.asset_name) == "AnimSequence")))

# ---- Paulina V2 outfits: one material instance per outfit on the same rigged mesh ----
PDEST = "/Game/Characters/Paulina/V2"
base_mi = eal.load_asset(PDEST + "/MI_PaulinaV2")
ref_mi = eal.load_asset("/Game/Characters/Dani/MI_Dani")   # a full Meshy material (colour, normal, roughness, metallic)
if base_mi and ref_mi:
    parent = ref_mi.get_editor_property("parent")
    params = {}
    for tp in ref_mi.get_editor_property("texture_parameter_values"):
        params[str(tp.parameter_info.name)] = tp.parameter_value.get_name() if tp.parameter_value else None
    out.append("Meshy material parent %s, texture params %s" % (parent.get_path_name() if parent else None, params))
    def pname(kind):
        for k, v in params.items():
            if v and v.endswith("_" + kind):
                return k
    tdir = PDEST + "/Textures"
    tn = tex_task(SRC + "PaulinaV2/tex/T_Paulina_N.png", tdir, "T_PaulinaV2_N")
    tn.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP); tn.set_editor_property("srgb", False); eal.save_loaded_asset(tn)
    mel = unreal.MaterialEditingLibrary
    for o in PAULINA_OUTFITS:
        td = tex_task(SRC + "PaulinaV2/tex/T_Paulina_%s_D.png" % o, tdir, "T_PaulinaV2_%s_D" % o)
        tr = tex_task(SRC + "PaulinaV2/tex/T_Paulina_%s_R.png" % o, tdir, "T_PaulinaV2_%s_R" % o)
        tm = tex_task(SRC + "PaulinaV2/tex/T_Paulina_%s_M.png" % o, tdir, "T_PaulinaV2_%s_M" % o)
        for t in (tr, tm):
            t.set_editor_property("srgb", False); t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS); eal.save_loaded_asset(t)
        mi_path = "%s/MI_PaulinaV2_%s" % (PDEST, o)
        mi = eal.load_asset(mi_path) or at.create_asset("MI_PaulinaV2_" + o, PDEST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi, parent)
        for kind, tex in (("D", td), ("N", tn), ("R", tr), ("M", tm)):
            p = pname(kind)
            if p:
                mel.set_material_instance_texture_parameter_value(mi, p, tex)
        for sn in ("DiffuseColorMapWeight", "NormalMapWeight", "ShininessMapWeight"):
            mel.set_material_instance_scalar_parameter_value(mi, sn, 1.0)
        mel.set_material_instance_vector_parameter_value(mi, "SpecularColor", unreal.LinearColor(0.25, 0.25, 0.25, 1.0))
        mel.update_material_instance(mi)
        eal.save_loaded_asset(mi)
    mesh = eal.load_asset(PDEST + "/SK_PaulinaV2")
    mats = mesh.get_editor_property("materials")
    if mats:
        m0 = mats[0]; m0.set_editor_property("material_interface", eal.load_asset(PDEST + "/MI_PaulinaV2_Normal")); mats[0] = m0
        mesh.set_editor_property("materials", mats); eal.save_loaded_asset(mesh)
    out.append("Paulina V2 outfits: %s (default Normal)" % PAULINA_OUTFITS)
else:
    out.append("Paulina V2 outfits skipped: base %s ref %s" % (base_mi, ref_mi))

for name, dest, first, more in CHARS:
    unreal.EditorAssetLibrary.save_directory(dest, only_if_is_dirty=True, recursive=True)
print("\n".join(out))
