"""Pass 1 (12 Dec) assets. NEEDS BUILD b860 OR LATER (stops at once, changing nothing, on an older build). Any map.
1. The 'someone can see you' eye picture for the HUD (/Game/UI/Textures/T_SeenEye).
2. Placeholder sounds for Skulker's radar beacon (only imported if no sound of that name exists yet).
3. Skulker's line when Danny goes invisible (original).
4. Niagara effects: Skulker's jet flames, his escape trail and the beacon's red blink, made from Niagara's own
   templates with a tinted glow material (/Game/FX/Skulker).
5. Stand-in loudspeaker models: a stacked rig for the park (put on BP_SpeakerStack, backed up first) and a small
   bookshelf speaker (used in Jazz's room by the level script). Safe to run again."""
import os, math, unreal
eal = unreal.EditorAssetLibrary; mel = unreal.MaterialEditingLibrary; tools = unreal.AssetToolsHelpers.get_asset_tools()
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem); sms = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
if not hasattr(unreal.DPWorldTools, "set_niagara_renderer_material") or not hasattr(unreal, "DPHouseRoutine"): raise RuntimeError("this needs build b860 first: nothing was changed")
PROJ = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
def imp(path, dest, replace=False):
    t = unreal.AssetImportTask()
    for k, v in (("filename", path), ("destination_path", dest), ("automated", True), ("save", True), ("replace_existing", replace)): t.set_editor_property(k, v)
    tools.import_asset_tasks([t]); return [str(p) for p in t.get_editor_property("imported_object_paths")]
# 1. eye
if not eal.does_asset_exist("/Game/UI/Textures/T_SeenEye"):
    imp(PROJ + "SourceAssets/UI/T_SeenEye.png", "/Game/UI/Textures")
tx = eal.load_asset("/Game/UI/Textures/T_SeenEye")
tx.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON); tx.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
tx.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI); print("eye texture:", eal.save_asset("/Game/UI/Textures/T_SeenEye", only_if_is_dirty=False))
# 2. sounds
for n in ("SFX_BeaconFire", "SFX_BeaconStick"):
    if not eal.does_asset_exist("/Game/Audio/SFX/Game/" + n): imp(os.path.join(PROJ, "SourceAssets/Audio/SFX/Game", n + ".wav"), "/Game/Audio/SFX/Game")
    print(n, eal.does_asset_exist("/Game/Audio/SFX/Game/" + n))
# 3. dialogue
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue"); before = dt.export_to_csv_string().splitlines()
row = 'Skulker_Beacon_1,"Skulker","None","Hiding, specimen? A good hunter always carries a beacon.","0.000000","None"'
if not any(l.startswith("Skulker_Beacon_1,") for l in before):
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + [row])); after = dt.export_to_csv_string().splitlines()
    if after[:len(before)] != before or len(after) != len(before) + 1:
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
    print("beacon line added:", eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))
# 4. Niagara: tinted glow material, then systems from Niagara's templates
MP = "/Game/FX/Materials/M_FXGlow"
if not eal.does_asset_exist(MP):
    m = tools.create_asset("M_FXGlow", "/Game/FX/Materials", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT); m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    for f in ("used_with_niagara_sprites", "used_with_niagara_ribbons", "used_with_particle_sprites"): m.set_editor_property(f, True)
    pc = mel.create_material_expression(m, unreal.MaterialExpressionParticleColor, -900, -100)
    col = mel.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -900, 100); col.set_editor_property("parameter_name", "Colour"); col.set_editor_property("default_value", unreal.LinearColor(1, 0.5, 0.1, 1))
    st = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -900, 260); st.set_editor_property("parameter_name", "Strength"); st.set_editor_property("default_value", 5.0)
    soft = mel.create_material_expression(m, unreal.MaterialExpressionMaterialFunctionCall, -900, 420)
    soft.set_editor_property("material_function", eal.load_asset("/Engine/Functions/Engine_MaterialFunctions01/Gradient/RadialGradientExponential"))
    a = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -600, 0); b = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -450, 120); c = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -300, 260)
    mel.connect_material_expressions(pc, "", a, "A"); mel.connect_material_expressions(col, "", a, "B")
    mel.connect_material_expressions(a, "", b, "A"); mel.connect_material_expressions(st, "", b, "B")
    mel.connect_material_expressions(b, "", c, "A"); mel.connect_material_expressions(soft, "", c, "B")
    mel.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR); mel.recompile_material(m); print("glow material:", eal.save_asset(MP, only_if_is_dirty=False))
def mi(name, colour, strength):
    p = "/Game/FX/Materials/" + name
    i = eal.load_asset(p) if eal.does_asset_exist(p) else tools.create_asset(name, "/Game/FX/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(i, eal.load_asset(MP)); mel.set_material_instance_vector_parameter_value(i, "Colour", unreal.LinearColor(*colour, 1.0)); mel.set_material_instance_scalar_parameter_value(i, "Strength", strength)
    eal.save_asset(p, only_if_is_dirty=False); return i
mats = {"Jet": mi("MI_FX_JetFlame", (1.0, 0.55, 0.15), 6.0), "Trail": mi("MI_FX_Trail", (1.0, 0.42, 0.1), 4.0), "Blink": mi("MI_FX_BeaconRed", (1.0, 0.05, 0.03), 10.0)}
templates = [a for a in eal.list_assets("/Niagara/DefaultAssets/Templates", recursive=True) if str(eal.find_asset_data(a.split(".")[0]).asset_class_path.asset_name) == "NiagaraSystem"]
print("Niagara templates found:", [t.split("/")[-1].split(".")[0] for t in templates])
def pick(*words):
    for w in words:
        for t in templates:
            if w.lower() in t.split("/")[-1].lower(): return t.split(".")[0]
    return templates[0].split(".")[0] if templates else None
for name, words, key in (("NS_SkulkerJet", ("Fountain", "Directional"), "Jet"), ("NS_SkulkerTrail", ("Ribbon", "Fountain"), "Trail"), ("NS_BeaconBlink", ("Omni", "Burst", "Simple"), "Blink")):
    dest = "/Game/FX/Skulker/" + name; src = pick(*words)
    if not src: print("no Niagara template found for", name); continue
    if not eal.does_asset_exist(dest): eal.duplicate_asset(src, dest)
    ns = eal.load_asset(dest); n = unreal.DPWorldTools.set_niagara_renderer_material(ns, mats[key])
    print(name, "from", src.split("/")[-1], "| renderers tinted:", n, "| saved:", eal.save_asset(dest, only_if_is_dirty=False))
# 5. loudspeaker models (merged from basic shapes, like the stand-in trees)
def merged(path_base, parts):
    if eal.does_asset_exist(path_base.rsplit("/", 1)[0] + "/SM_" + path_base.rsplit("/", 1)[1]): return
    actors = []
    for shape, mat, loc, size, rot in parts:
        a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(loc[0], loc[1], 50000 + loc[2]), unreal.Rotator(*rot))
        c = a.static_mesh_component; c.set_static_mesh(eal.load_asset("/Engine/BasicShapes/" + shape)); c.set_material(0, eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + mat))
        a.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0)); actors.append(a)
    o = unreal.MergeStaticMeshActorsOptions(); o.base_package_name = path_base; o.destroy_source_actors = True; o.spawn_merged_actor = False
    for k, v in (("merge_materials", False), ("merge_physics_data", False), ("pivot_point_at_zero", False)):
        try: o.mesh_merging_settings.set_editor_property(k, v)
        except Exception: pass
    sms.merge_static_mesh_actors(actors, o)
    for a in actors:
        try: eas.destroy_actor(a)
        except Exception: pass
def cabinet(x, y, z, w, d, h, tag):
    """one speaker box facing +X: cabinet, grille edge, woofer and tweeter cones with surrounds, a horn."""
    p = [("Cube", "Chalkboard", (x, y, z + h / 2), (d, w, h), (0, 0, 0)),
         ("Cube", "Metal", (x + d / 2 + 1, y, z + h / 2), (2, w * 0.92, h * 0.94), (0, 0, 0))]
    for cz, r in ((z + h * 0.3, w * 0.36), (z + h * 0.68, w * 0.2)):
        p += [("Cylinder", "Asphalt", (x + d / 2 + 3, y, cz), (r * 2.2, r * 2.2, 4), (0, -90, 0)), ("Cone", "Chalkboard", (x + d / 2 + 6, y, cz), (r * 1.8, r * 1.8, 10), (0, -90, 0)),
              ("Sphere", "Metal", (x + d / 2 + 9, y, cz), (r * 0.5, r * 0.5, r * 0.5), (0, 0, 0))]
    p.append(("Cube", "Metal", (x + d / 2 + 4, y, z + h * 0.88), (6, w * 0.5, h * 0.08), (0, 0, 0)))
    return p
stack = [("Cube", "Metal", (0, 0, 8), (120, 110, 16), (0, 0, 0))]
for i in range(3): stack += cabinet(0, 0, 16 + i * 92, 100, 80, 90, i)
stack += [("Cylinder", "Metal", (0, 0, 300), (10, 10, 60), (0, 0, 0)), ("Cube", "Chalkboard", (0, 0, 334), (50, 90, 10), (0, 0, 0))]
merged("/Game/Environment/Props/Speaker_Stack", stack)
merged("/Game/Environment/Props/Speaker_Bookshelf", cabinet(0, 0, 4, 22, 20, 34, 0) + [("Cube", "Metal", (0, 0, 2), (22, 24, 4), (0, 0, 0))])
for n in ("SM_Speaker_Stack", "SM_Speaker_Bookshelf"): print(n, eal.does_asset_exist("/Game/Environment/Props/" + n), eal.save_asset("/Game/Environment/Props/" + n, only_if_is_dirty=False) if eal.does_asset_exist("/Game/Environment/Props/" + n) else "")
print("left above the map:", len([a for a in eas.get_all_level_actors() if a.get_actor_location().z > 49000]))
BP = "/Game/Bosses/Ember/BP_SpeakerStack"; BK = "/Game/_Backups/Speakers/BP_SpeakerStack"
if not eal.does_asset_exist(BK): print("speaker blueprint backed up:", bool(eal.duplicate_asset(BP, BK)))
bp = eal.load_asset(BP); cdo = unreal.get_default_object(bp.generated_class())
mc = cdo.get_editor_property("mesh"); mc.set_static_mesh(eal.load_asset("/Game/Environment/Props/SM_Speaker_Stack")); mc.set_editor_property("override_materials", [])
mc.set_editor_property("relative_scale3d", unreal.Vector(1, 1, 1))
print("BP_SpeakerStack:", unreal.DPBlueprintGraphTools.compile_with_report(bp)[:80], eal.save_asset(BP, only_if_is_dirty=False))
