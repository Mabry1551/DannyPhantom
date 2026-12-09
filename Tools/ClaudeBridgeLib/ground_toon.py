"""Open world ground: imports the ground mask and blotch textures, builds M_Ground_Toon (flat cartoon colours:
grass, bare ground on steep slopes, concrete, asphalt, road lines) and puts it on the town landscape.
The old landscape material is left alone. Safe to run again. Re-make the mask with Tools/Ground/make_ground_mask.py."""
import unreal
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if w.get_name() != "OpenWorldMap":
    assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
    les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap")
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
X0, Y0, SIZE = -77348.8, -65727.6, 69552.0
DIR = "/Game/Materials/Landscape/Toon"
SRC = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + "SourceAssets/Ground/"

def imp(name):
    t = unreal.AssetImportTask()
    t.filename = SRC + name + ".png"; t.destination_path = DIR; t.destination_name = name
    t.automated = True; t.replace_existing = True; t.save = False
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    return eal.load_asset(DIR + "/" + name)
mask = imp("T_GroundMask"); blotch = imp("T_GroundBlotch")
mask.set_editor_property("srgb", False); mask.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
mask.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP); mask.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
blotch.set_editor_property("srgb", False); blotch.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_GRAYSCALE)
for t in (mask, blotch):
    eal.save_loaded_asset(t, False)

path = DIR + "/M_Ground_Toon"
if eal.does_asset_exist(path):
    M = eal.load_asset(path); mel.delete_all_material_expressions(M)
else:
    M = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_Ground_Toon", DIR, unreal.Material, unreal.MaterialFactoryNew())
E_ = unreal
def node(cls, x, y, **props):
    n = mel.create_material_expression(M, cls, x, y)
    for k, v in props.items(): n.set_editor_property(k, v)
    return n
def link(a, out, b, inp): 
    ok = mel.connect_material_expressions(a, out, b, inp)
    if not ok: raise RuntimeError("link failed %s.%s -> %s.%s" % (a.get_name(), out, b.get_name(), inp))
def lin(hexs):
    def c(v):
        v = v / 255.0
        return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    return unreal.LinearColor(c(int(hexs[0:2], 16)), c(int(hexs[2:4], 16)), c(int(hexs[4:6], 16)), 1.0)
def colour(name, hexs, y, order):
    return node(E_.MaterialExpressionVectorParameter, -700, y, parameter_name=name, default_value=lin(hexs), group="Colours", sort_priority=order)
def sharpen(src, out, k, x, y):
    m = node(E_.MaterialExpressionMultiply, x, y, const_b=k); link(src, out, m, "A")
    s = node(E_.MaterialExpressionSubtract, x + 150, y, const_b=0.5 * k - 0.5); link(m, "", s, "A")
    sat = node(E_.MaterialExpressionSaturate, x + 300, y); link(s, "", sat, "")
    return sat
def lerp(a, b, alpha, x, y):
    l = node(E_.MaterialExpressionLinearInterpolate, x, y)
    link(a, "", l, "A"); link(b, "", l, "B"); link(alpha, "", l, "Alpha")
    return l

wp = node(E_.MaterialExpressionWorldPosition, -2200, 0)
xy = node(E_.MaterialExpressionComponentMask, -2000, 0, r=True, g=True, b=False, a=False); link(wp, "", xy, "")
origin = node(E_.MaterialExpressionConstant2Vector, -2000, 150, r=X0, g=Y0)
rel = node(E_.MaterialExpressionSubtract, -1800, 0); link(xy, "", rel, "A"); link(origin, "", rel, "B")
uv = node(E_.MaterialExpressionDivide, -1650, 0, const_b=SIZE); link(rel, "", uv, "A")
tm = node(E_.MaterialExpressionTextureSample, -1450, 0, texture=mask, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS); link(uv, "", tm, "UVs")
uv1 = node(E_.MaterialExpressionDivide, -1650, 400, const_b=6200.0); link(xy, "", uv1, "A")
uv2 = node(E_.MaterialExpressionDivide, -1650, 650, const_b=1900.0); link(xy, "", uv2, "A")
b1 = node(E_.MaterialExpressionTextureSample, -1450, 400, texture=blotch, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE); link(uv1, "", b1, "UVs")
b2 = node(E_.MaterialExpressionTextureSample, -1450, 650, texture=blotch, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE); link(uv2, "", b2, "UVs")

grass = colour("Grass", "8E9A4C", -500, 1); grass_l = colour("Grass Light", "A9AE5E", -300, 2); grass_d = colour("Grass Shade", "76843F", -100, 3)
bare = colour("Bare Ground", "B5672F", 100, 4); conc = colour("Concrete", "BDB8A8", 300, 5); asph = colour("Asphalt", "3F443A", 500, 6); lines = colour("Road Lines", "ECE9DA", 700, 7)

big = sharpen(b1, "R", 40.0, -1150, 400)            # hard-edged sunlit patches
small_m = node(E_.MaterialExpressionSubtract, -1150, 650, const_b=0.16); link(b2, "R", small_m, "A")     # fewer, smaller shade patches
small = sharpen(small_m, "", 40.0, -1000, 650)
g1 = lerp(grass, grass_l, big, -300, -400)
g2 = lerp(g1, grass_d, small, -100, -300)
vn = node(E_.MaterialExpressionVertexNormalWS, -1450, 900)
nz = node(E_.MaterialExpressionComponentMask, -1250, 900, r=False, g=False, b=True, a=False); link(vn, "", nz, "")
steep_s = node(E_.MaterialExpressionSubtract, -1100, 900, const_b=0.80); link(nz, "", steep_s, "A")
steep_m = node(E_.MaterialExpressionMultiply, -950, 900, const_b=-30.0); link(steep_s, "", steep_m, "A")
steep = node(E_.MaterialExpressionSaturate, -800, 900); link(steep_m, "", steep, "")
g3 = lerp(g2, bare, steep, 100, -200)
c1 = lerp(g3, conc, sharpen(tm, "G", 8.0, -1150, 50), 300, -100)
c2 = lerp(c1, asph, sharpen(tm, "R", 8.0, -1150, 150), 500, 0)
c3 = lerp(c2, lines, sharpen(tm, "B", 5.0, -1150, 250), 700, 100)
mel.connect_material_property(c3, "", unreal.MaterialProperty.MP_BASE_COLOR)
rough = node(E_.MaterialExpressionConstant, 700, 300, r=0.95); mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
spec = node(E_.MaterialExpressionConstant, 700, 400, r=0.05); mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
mel.recompile_material(M)
print("material nodes:", mel.get_num_material_expressions(M), "saved:", eal.save_asset(path, only_if_is_dirty=False))

WP = unreal.WorldPartitionBlueprintLibrary
WP.load_actors([d.guid for d in WP.get_actor_descs() if d.native_class and d.native_class.get_name() in ("Landscape", "LandscapeStreamingProxy")])
n = 0
for a in eas.get_all_level_actors():
    if a.get_class().get_name() in ("Landscape", "LandscapeStreamingProxy") and abs(a.get_actor_scale3d().x - 138.0) < 0.5:
        a.modify(); a.set_editor_property("landscape_material", M); n += 1
print("landscape pieces given the new material:", n)
print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
for a in eas.get_all_level_actors():
    if a.get_actor_label() in ("Landscape2", "LandscapeStreamingProxy_0_0_0") and abs(a.get_actor_scale3d().x - 138.0) < 0.5:
        print(a.get_actor_label(), "->", a.get_editor_property("landscape_material").get_name())
        for c in a.get_components_by_class(unreal.LandscapeComponent)[:1]:
            mi = c.get_material(0); print("   component material:", mi.get_name() if mi else None, "parent:", mi.get_base_material().get_name() if mi else None)
print("dirty left:", [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()][:8], len(unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()))
