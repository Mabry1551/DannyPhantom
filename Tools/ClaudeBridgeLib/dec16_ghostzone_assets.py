"""Ghost Zone assets in /Game/GhostZone: textures and meshes from SourceAssets/GhostZone (make_ghostzone_assets.py),
the sky / aurora / cosmos / rock / door materials, and the door Blueprint. Safe to run again (assets are updated in
place). The Niagara effects are made by dec16_ghostzone_fx.py."""
import unreal
eal = unreal.EditorAssetLibrary; mel = unreal.MaterialEditingLibrary; AT = unreal.AssetToolsHelpers.get_asset_tools()
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
SRC = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + "SourceAssets/GhostZone/"
G = "/Game/GhostZone"
def imp(file, dest, name):
    t = unreal.AssetImportTask(); t.filename = file; t.destination_path = dest; t.destination_name = name; t.automated = True; t.replace_existing = True; t.save = False
    AT.import_asset_tasks([t]); return eal.load_asset(dest + "/" + name)
# ---------------------------------------------------------------- textures
TEX = {}
for n in ("T_GZ_Clouds", "T_GZ_Stars", "T_GZ_Streaks"):
    t = imp(SRC + "tex/" + n + ".png", G + "/Textures", n)
    t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS); t.set_editor_property("srgb", False)
    eal.save_asset(G + "/Textures/" + n, only_if_is_dirty=False); TEX[n[5:]] = t
print("textures:", sorted(TEX))
# ---------------------------------------------------------------- meshes
sme = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
MESH = {}
for n in ("Dome", "Rock_A", "Rock_B", "Rock_C", "Island_A", "Island_B", "Island_C", "Island_D", "DoorFrame", "DoorLeaf", "DoorPanels"):
    path = G + "/Meshes/SM_GZ_" + n
    m = imp(SRC + "obj/SM_GZ_" + n + ".obj", G + "/Meshes", "SM_GZ_" + n)
    for a in eal.list_assets(G + "/Meshes", recursive=False):          # the importer's own stray materials
        if not a.split(".")[0].split("/")[-1].startswith("SM_"): eal.delete_asset(a.split(".")[0])
    sme.remove_collisions(m)
    if n.startswith("Island"):
        bs = m.get_editor_property("body_setup"); bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)       # stand on the real shape
    elif n.startswith("Rock"): sme.add_simple_collisions(m, unreal.ScriptCollisionShapeType.SPHERE)
    elif n in ("DoorFrame", "DoorLeaf"): sme.add_simple_collisions(m, unreal.ScriptCollisionShapeType.BOX)
    eal.save_asset(path, only_if_is_dirty=False); MESH[n] = m
print("meshes:", {k: (round(v.get_bounds().box_extent.x), round(v.get_bounds().box_extent.y), round(v.get_bounds().box_extent.z)) for k, v in MESH.items()})
# ---------------------------------------------------------------- materials
def new_mat(name):
    path = G + "/Materials/" + name
    m = eal.load_asset(path) if eal.does_asset_exist(path) else AT.create_asset(name, G + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(m); return m
def hlsl_mat(name, code, inputs, blend, two_sided=False):
    """An unlit material whose colour comes from one piece of shader code. inputs: {pin name: node maker}."""
    m = new_mat(name)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT); m.set_editor_property("blend_mode", blend); m.set_editor_property("two_sided", two_sided)
    cu = mel.create_material_expression(m, unreal.MaterialExpressionCustom, -500, 0)
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    pins = []
    for k in inputs:
        ci = unreal.CustomInput(); ci.set_editor_property("input_name", k); pins.append(ci)
    cu.set_editor_property("inputs", pins); cu.set_editor_property("code", code)
    for i, (k, make) in enumerate(inputs.items()):
        node, out = make(m, -900, i * 160 - 200)
        if not mel.connect_material_expressions(node, out, cu, k): raise RuntimeError("%s: could not connect %s" % (name, k))
    mel.connect_material_property(cu, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    for f in ("used_with_niagara_sprites", "used_with_niagara_mesh_particles", "used_with_static_lighting"):
        try: m.set_editor_property(f, f != "used_with_static_lighting")
        except Exception: pass
    mel.recompile_material(m); eal.save_asset(G + "/Materials/" + name, only_if_is_dirty=False); return m
def node(cls, out="", **props):
    def make(m, x, y):
        e = mel.create_material_expression(m, cls, x, y)
        for k, v in props.items(): e.set_editor_property(k, v)
        return e, out
    return make
def tex(name):
    return node(unreal.MaterialExpressionTextureObject, texture=TEX[name], sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
UV = node(unreal.MaterialExpressionTextureCoordinate); T = node(unreal.MaterialExpressionTime); PC = node(unreal.MaterialExpressionParticleColor, out="RGBA")
PP = node(unreal.MaterialExpressionParticlePositionWS); CV = node(unreal.MaterialExpressionCameraVectorWS)
ADD = unreal.BlendMode.BLEND_ADDITIVE

SKY = """
float3 d = normalize(-V);
float3 w = pow(abs(d), 6.0); w /= (w.x + w.y + w.z);
float specks = 0; float glow = 0;
for (int i = 0; i < 2; i++)
{
    float s = (i == 0) ? 1.3 : 3.1; float o = i * 0.37;
    float3 a = Texture2DSample(Stars, StarsSampler, d.yz * s + o).rgb;
    float3 b = Texture2DSample(Stars, StarsSampler, d.xz * s + o + 0.5).rgb;
    float3 c = Texture2DSample(Stars, StarsSampler, d.xy * s + o + 0.25).rgb;
    float3 st = a * w.x + b * w.y + c * w.z;
    float tw = 0.6 + 0.4 * sin(T * (1.1 + 0.7 * i) + st.b * 40.0);
    specks += st.r * tw * ((i == 0) ? 1.0 : 0.55); glow += st.g * tw * ((i == 0) ? 1.0 : 0.3);
}
float3 n = Texture2DSample(Clouds, CloudsSampler, d.yz * 0.3 + T * 0.0015).rgb * w.x + Texture2DSample(Clouds, CloudsSampler, d.xz * 0.3 - T * 0.001).rgb * w.y + Texture2DSample(Clouds, CloudsSampler, d.xy * 0.3 + T * 0.0012).rgb * w.z;
float haze = smoothstep(0.5, 0.95, n.r * 0.65 + n.g * 0.35);
float3 col = float3(0.12, 1.0, 0.28) * specks * 4.0 + float3(0.04, 0.55, 0.14) * glow * 1.2;
col += float3(0.0, 0.020, 0.008) * haze + float3(0.010, 0.0, 0.018) * smoothstep(0.55, 0.95, n.b * 0.6 + n.g * 0.4);
return col;
"""
hlsl_mat("M_GZ_Sky", SKY, {"V": CV, "T": T, "Stars": tex("Stars"), "Clouds": tex("Clouds")}, unreal.BlendMode.BLEND_OPAQUE, two_sided=True)
MOTE = """
float r = length(UV - 0.5) * 2.0;
float a = pow(saturate(1.0 - r), 2.5);
return PC.rgb * (a * PC.a);
"""
hlsl_mat("M_GZ_Mote", MOTE, {"UV": UV, "PC": PC}, ADD)
AURORA = """
float seed = frac(dot(P.xy, float2(0.00013, 0.00027)) + P.z * 0.00011);
float v = 1.0 - UV.y;
float u = UV.x;
float wave = 0.05 * sin(v * 5.0 + T * 0.25 + seed * 6.28) + 0.03 * sin(v * 11.0 - T * 0.17 + seed * 12.0);
float folds = Texture2DSample(Streaks, StreaksSampler, float2(u * 0.6 + wave + seed + T * 0.004, 0.37 + seed)).g;
float band = smoothstep(0.35, 0.75, folds);
float rays = Texture2DSample(Streaks, StreaksSampler, float2(u * 2.0 + wave * 2.0 + seed * 3.0 - T * 0.012, 0.11 + T * 0.003)).r;
float low = 0.10 + 0.30 * Texture2DSample(Streaks, StreaksSampler, float2(u * 0.5 + T * 0.004 + seed, 0.7)).b + 0.03 * sin(u * 14.0 + seed * 20.0 + T * 0.2);
float h = saturate((v - low) / (1.0 - low));
float env = smoothstep(low - 0.05, low + 0.015, v) * pow(1.0 - h, 1.8) * smoothstep(1.0, 0.8, v);
float side = smoothstep(0.0, 0.35, u) * smoothstep(1.0, 0.65, u);
float a = (0.2 + 0.8 * band) * (0.3 + 0.7 * rays) * env * side;
float3 c = lerp(float3(0.10, 1.0, 0.30), float3(0.60, 0.15, 1.0), smoothstep(0.12, 0.65, h));
return c * PC.rgb * (a * PC.a * 0.8);
"""
hlsl_mat("M_GZ_Aurora", AURORA, {"UV": UV, "PC": PC, "T": T, "Streaks": tex("Streaks"), "P": PP}, ADD, two_sided=True)
NEBULA = """
float seed = frac(dot(P.xy, float2(0.00021, 0.00013)) + P.z * 0.0001);
float r = length(UV - 0.5) * 2.0;
float n = Texture2DSample(Clouds, CloudsSampler, UV * 0.6 + seed + T * float2(0.004, 0.002)).r;
n = n * 0.6 + Texture2DSample(Clouds, CloudsSampler, UV * 1.3 - seed - T * float2(0.003, -0.005) + n * 0.1).g * 0.4;
float wisp = Texture2DSample(Clouds, CloudsSampler, UV * 2.2 + seed * 3.0 + T * 0.006).b;
float a = smoothstep(0.42, 0.85, n) * pow(saturate(1.0 - r), 1.5) * (0.6 + 0.6 * wisp);
return PC.rgb * (a * PC.a);
"""
hlsl_mat("M_GZ_Nebula", NEBULA, {"UV": UV, "PC": PC, "T": T, "Clouds": tex("Clouds"), "P": PP}, ADD, two_sided=True)
VORTEX = """
float seed = frac(dot(P.xy, float2(0.00017, 0.00029)) + P.z * 0.00007);
float2 c = (UV - 0.5) * 2.0; float r = length(c); float th = atan2(c.y, c.x);
float spin = T * 0.06 * ((seed > 0.5) ? 1.0 : -1.0);
float sw = th + spin + 2.6 * log(max(r, 0.02));
float arms = 0.5 + 0.5 * cos(sw * 3.0);
float n = Texture2DSampleLevel(Clouds, CloudsSampler, float2(sw / 6.2831853, r * 0.8 - T * 0.01), 1.0).g;
float disc = smoothstep(1.0, 0.25, r);
float core = exp(-r * r * 30.0);
float a = disc * pow(arms, 1.5) * (0.35 + 0.9 * n) + core * 1.5 + 0.15 * disc * n;
return lerp(PC.rgb * float3(0.20, 1.0, 0.38), float3(0.8, 1.0, 0.85), saturate(core)) * (a * PC.a);
"""
hlsl_mat("M_GZ_Vortex", VORTEX, {"UV": UV, "PC": PC, "T": T, "Clouds": tex("Clouds"), "P": PP}, ADD, two_sided=True)
# rock: nearly black stone with a faint green rim light, so shapes read against the dark
def lit(name, base, rough, rim, rim_power=3.0, glow=None, pulse=False):
    m = new_mat(name)
    c = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -500, -200); c.set_editor_property("constant", unreal.LinearColor(*base, 1))
    mel.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    r = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -500, -50); r.set_editor_property("r", rough); mel.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    f = mel.create_material_expression(m, unreal.MaterialExpressionFresnel, -700, 150); f.set_editor_property("exponent", rim_power); f.set_editor_property("base_reflect_fraction", 0.02)
    rc = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -700, 300); rc.set_editor_property("constant", unreal.LinearColor(*rim, 1))
    mu = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -450, 200); mel.connect_material_expressions(f, "", mu, "A"); mel.connect_material_expressions(rc, "", mu, "B")
    out = mu
    if glow:
        g = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -700, 450); g.set_editor_property("constant", unreal.LinearColor(*glow, 1)); last = g
        if pulse:
            t = mel.create_material_expression(m, unreal.MaterialExpressionTime, -1100, 600)
            s = mel.create_material_expression(m, unreal.MaterialExpressionSine, -950, 600); s.set_editor_property("period", 4.0); mel.connect_material_expressions(t, "", s, "")
            k = mel.create_material_expression(m, unreal.MaterialExpressionConstantBiasScale, -800, 600); k.set_editor_property("bias", 3.0); k.set_editor_property("scale", 0.25); mel.connect_material_expressions(s, "", k, "")
            pm = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -600, 550); mel.connect_material_expressions(g, "", pm, "A"); mel.connect_material_expressions(k, "", pm, "B"); last = pm
        ad = mel.create_material_expression(m, unreal.MaterialExpressionAdd, -300, 300); mel.connect_material_expressions(mu, "", ad, "A"); mel.connect_material_expressions(last, "", ad, "B"); out = ad
    mel.connect_material_property(out, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m); eal.save_asset(G + "/Materials/" + name, only_if_is_dirty=False); return m
lit("M_GZ_Rock", (0.030, 0.034, 0.040), 0.92, (0.03, 0.50, 0.14), 2.5)
lit("M_GZ_Pad", (0.02, 0.05, 0.03), 0.5, (0.05, 0.8, 0.2), 2.0, glow=(0.0, 0.05, 0.015))
lit("M_GZ_DoorFrame", (0.01, 0.10, 0.03), 0.4, (0.1, 1.0, 0.3), 1.5, glow=(0.05, 1.6, 0.35), pulse=True)
lit("M_GZ_DoorLeaf", (0.01, 0.16, 0.05), 0.55, (0.05, 0.6, 0.15), 2.0, glow=(0.0, 0.10, 0.03))
lit("M_GZ_DoorPanel", (0.01, 0.07, 0.02), 0.5, (0.05, 0.6, 0.15), 2.0, glow=(0.0, 0.035, 0.01))
print("materials:", sorted(a.split("/")[-1].split(".")[0] for a in eal.list_assets(G + "/Materials")))
# ---------------------------------------------------------------- the door Blueprint
exec(open(unreal.Paths.project_saved_dir() + "ClaudeBridge/lib/prop_bp.py").read())
M = G + "/Materials/"
make_bp(G + "/BP_GZ_Door", [
    {"name": "Frame", "mesh": MESH["DoorFrame"], "mat": M + "M_GZ_DoorFrame"},
    {"name": "Leaf", "mesh": MESH["DoorLeaf"], "mat": M + "M_GZ_DoorLeaf"},
    {"name": "Panels", "mesh": MESH["DoorPanels"], "mat": M + "M_GZ_DoorPanel", "collision": False},
    {"name": "Glow", "cls": unreal.PointLightComponent, "loc": (90, 0, 150), "props": {"intensity": 900.0, "light_color": unreal.Color(60, 255, 110, 255), "attenuation_radius": 900.0, "cast_shadows": False}},
    {"name": "GlowBack", "cls": unreal.PointLightComponent, "loc": (-90, 0, 150), "props": {"intensity": 900.0, "light_color": unreal.Color(60, 255, 110, 255), "attenuation_radius": 900.0, "cast_shadows": False}},
])
print("door Blueprint made")
