"""22 Dec: the redrawn lab textures. Imports SourceAssets/Textures/FentonLab/T_*_D/_N/_R.png to /Game/Textures/FentonLab and points the
house's own lab materials (Material_047 and the rest) at them through one parent, M_LabPanel. The materials are backed up to
/Game/_Backups/LabTextures first; the original textures are not touched. Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary; AT = unreal.AssetToolsHelpers.get_asset_tools(); mel = unreal.MaterialEditingLibrary; E = unreal.EditorLoadingAndSavingUtils
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not E.get_dirty_map_packages(), "unsaved map"
SRC = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + "SourceAssets/Textures/FentonLab/"
D = "/Game/Textures/FentonLab"; OLD = "/Game/ThirdPerson/Maps/FentonWorks/NewFolder/"; BK = "/Game/_Backups/LabTextures/"
USE = {"LabWall": ["Material_047", "Material_048", "Material_051", "Material_052", "Material_059"], "LabWallblue2": ["Material_049", "Material_050"], "LabWall1": ["Material_056"], "LabWall2": ["Material_057"],
       "LabWall3": ["Material_058"], "LabWall5": ["Material_093"], "MetalRivited": ["Material_031", "MetalBase"], "LabTexturueBrick": ["Material_036", "Material_040"], "LabTexturueBrokenDisplay": ["screen"],
       "LabCabinets": ["Labcabinet_005", "Labcabinet_006"], "LabDrawers": ["Labcabinet", "Labcabinet_001", "Labcabinet_002", "Labcabinet_004", "Labcabinet_007", "Material_055"]}
tasks = []
for n in USE:
    for s in "DNR":
        t = unreal.AssetImportTask(); t.filename = SRC + "T_%s_%s.png" % (n, s); t.destination_path = D; t.automated = True; t.replace_existing = True; t.save = False; tasks.append(t)
AT.import_asset_tasks(tasks)
C = unreal.TextureCompressionSettings
for n in USE:
    for s in "DNR":
        x = eal.load_asset("%s/T_%s_%s" % (D, n, s)); assert x, (n, s)
        x.set_editor_property("srgb", s == "D"); x.set_editor_property("compression_settings", {"D": C.TC_DEFAULT, "N": C.TC_NORMALMAP, "R": C.TC_MASKS}[s])
        if s == "N": x.set_editor_property("flip_green_channel", False)
        eal.save_asset("%s/T_%s_%s" % (D, n, s), only_if_is_dirty=False)
P = D + "/M_LabPanel"
if not eal.does_asset_exist(P):
    m = AT.create_asset("M_LabPanel", D, unreal.Material, unreal.MaterialFactoryNew()); ST = unreal.MaterialSamplerType; MP = unreal.MaterialProperty
    for i, (nm, s, st, out, prop) in enumerate((("Colour", "D", ST.SAMPLERTYPE_COLOR, "RGB", MP.MP_BASE_COLOR), ("Normal", "N", ST.SAMPLERTYPE_NORMAL, "RGB", MP.MP_NORMAL), ("Rough", "R", ST.SAMPLERTYPE_MASKS, "R", MP.MP_ROUGHNESS))):
        e = mel.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, -500, i * 280); e.set_editor_property("parameter_name", nm); e.set_editor_property("texture", eal.load_asset(D + "/T_LabWall_" + s)); e.set_editor_property("sampler_type", st)
        assert mel.connect_material_property(e, out, prop), nm
    e = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -500, 850); e.set_editor_property("parameter_name", "Metallic"); e.set_editor_property("default_value", 0.15); mel.connect_material_property(e, "", MP.MP_METALLIC)
    mel.recompile_material(m); eal.save_asset(P, only_if_is_dirty=False)
par = eal.load_asset(P)
for n, mats in USE.items():
    for k in mats:
        if not eal.does_asset_exist(BK + k): eal.duplicate_asset(OLD + k, BK + k); eal.save_asset(BK + k, only_if_is_dirty=False)
        mi = eal.load_asset(OLD + k); mel.set_material_instance_parent(mi, par)
        ok = [mel.set_material_instance_texture_parameter_value(mi, a, eal.load_asset("%s/T_%s_%s" % (D, n, s))) for a, s in (("Colour", "D"), ("Normal", "N"), ("Rough", "R"))]
        mel.update_material_instance(mi); print(k, "->", n, mel.get_material_instance_texture_parameter_value(mi, "Colour").get_name(), eal.save_asset(OLD + k, only_if_is_dirty=False))
