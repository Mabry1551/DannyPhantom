"""Effects kit (17 Dec): particle materials in /Game/FX/Kit drawn by HLSL (each reads the particle's colour, its age
0..1 and a per-particle random, so one material gives a whole family of looks), and layered(), which builds a Niagara
system out of several engine emitter templates at once and tunes every layer by number.
  M_FX_Glow       soft glow with a hot core (additive)              M_FX_Flash     a bright flash that swells and dies
  M_FX_Shock      an expanding shock ring (grows with age)          M_FX_Spark     a streak with a white-hot middle
  M_FX_Smoke      billowing, breaking-up smoke (translucent)        M_FX_Shard     a faceted shard with lit edges
  M_FX_Electric   a flickering jagged arc (sprites)                 M_FX_Beam      a crackling beam (ribbons)
  M_FX_Debris     a dark broken chip with a hot edge (translucent)
Use: exec this file, then call mats() once and layered(path, [layer, ...])."""
import unreal
eal = unreal.EditorAssetLibrary; AT = unreal.AssetToolsHelpers.get_asset_tools(); mel = unreal.MaterialEditingLibrary; W = unreal.DPWorldTools
KIT = "/Game/FX/Kit"; TPL = "/Niagara/DefaultAssets/Templates/Emitters/"
F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1; F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
IN = {"UV": (unreal.MaterialExpressionTextureCoordinate, "", {}), "PC": (unreal.MaterialExpressionParticleColor, "RGBA", {}),
      "T": (unreal.MaterialExpressionParticleRelativeTime, "", {}), "R": (unreal.MaterialExpressionParticleRandom, "", {}),
      "Time": (unreal.MaterialExpressionTime, "", {}),
      "Clouds": (unreal.MaterialExpressionTextureObject, "", {"texture": eal.load_asset("/Game/GhostZone/Textures/T_GZ_Clouds"), "sampler_type": unreal.MaterialSamplerType.SAMPLERTYPE_MASKS})}
def _custom(m, code, names, out_type, x, y):
    cu = mel.create_material_expression(m, unreal.MaterialExpressionCustom, x, y); cu.set_editor_property("output_type", out_type)
    pins = []
    for k in names:
        ci = unreal.CustomInput(); ci.set_editor_property("input_name", k); pins.append(ci)
    cu.set_editor_property("inputs", pins); cu.set_editor_property("code", code)
    for i, k in enumerate(names):
        cls, out, props = IN[k]; e = mel.create_material_expression(m, cls, x - 400, y + i * 120)
        for pk, pv in props.items(): e.set_editor_property(pk, pv)
        if not mel.connect_material_expressions(e, out, cu, k): raise RuntimeError("could not connect " + k)
    return cu
def material(name, emissive, opacity=None, blend="add", folder=KIT, used=("sprites", "ribbons", "mesh")):
    """emissive / opacity: HLSL bodies (they may use UV, PC (rgba), T (age 0..1), R (random 0..1), Time, Clouds)."""
    path = folder + "/" + name
    if eal.does_asset_exist(path): return path + "." + name      # made already (clearing a material that is in use crashes the editor)
    m = AT.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT); m.set_editor_property("two_sided", True)
    m.set_editor_property("blend_mode", {"add": unreal.BlendMode.BLEND_ADDITIVE, "trans": unreal.BlendMode.BLEND_TRANSLUCENT, "opaque": unreal.BlendMode.BLEND_OPAQUE}[blend])
    for u in used: m.set_editor_property({"sprites": "used_with_niagara_sprites", "ribbons": "used_with_niagara_ribbons", "mesh": "used_with_niagara_mesh_particles"}[u], True)
    names = [k for k in IN if k in emissive or (opacity and k in opacity)]
    mel.connect_material_property(_custom(m, emissive, [k for k in names if k in emissive], F3, -500, -300), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if opacity: mel.connect_material_property(_custom(m, opacity, [k for k in names if k in opacity], F1, -500, 400), "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(m); eal.save_asset(path, only_if_is_dirty=False); return path + "." + name

def mats():
    M = {}
    R_ = "float2 q = UV - 0.5; float r = length(q) * 2.0;\n"
    M["Glow"] = material("M_FX_Glow", R_ + "float a = pow(saturate(1.0 - r), 2.2) + 2.5 * pow(saturate(1.0 - r * 2.2), 3.0); return PC.rgb * a * PC.a;")
    M["Flash"] = material("M_FX_Flash", R_ + "float s = 0.45 + 0.55 * sqrt(T); float a = pow(saturate(1.0 - r / s), 3.0) * pow(1.0 - T, 2.0) * 3.0; return (PC.rgb + 0.6 * dot(PC.rgb, 0.33)) * a * PC.a;")
    M["Shock"] = material("M_FX_Shock", R_ + "float g = 1.0 - pow(1.0 - T, 3.0); float rad = 0.08 + 0.86 * g; float w = 0.05 * (1.0 - T) + 0.012; float ring = exp(-pow((r - rad) / w, 2.0)); float fill = 0.12 * saturate(1.0 - r / max(rad, 0.01)) * (1.0 - T); return PC.rgb * (ring * 2.0 + fill) * pow(1.0 - T, 1.3) * PC.a;")
    M["Spark"] = material("M_FX_Spark", "float x = abs(UV.x - 0.5) * 2.0; float a = pow(saturate(1.0 - x), 2.0) * pow(saturate(sin(3.14159 * UV.y)), 0.6); float hot = pow(saturate(1.0 - x * 2.5), 3.0); return (PC.rgb * a + hot * a * dot(PC.rgb, 0.4)) * PC.a * (1.0 - 0.6 * T);")
    M["Smoke"] = material("M_FX_Smoke",
        R_ + "float n = Texture2DSample(Clouds, CloudsSampler, UV * 0.55 + float2(R * 7.3, R * 3.1) + float2(0.0, -T * 0.12)).g; return PC.rgb * (0.55 + 0.7 * n);",
        R_ + "float n = Texture2DSample(Clouds, CloudsSampler, UV * 0.55 + float2(R * 7.3, R * 3.1) + float2(0.0, -T * 0.12)).g; float n2 = Texture2DSample(Clouds, CloudsSampler, UV * 1.3 + float2(R * 2.1, -T * 0.3)).g; float shape = saturate(1.0 - r - (1.0 - n) * 0.55 + n2 * 0.15); float life = saturate(T * 6.0) * pow(1.0 - T, 1.4); return saturate(pow(shape, 1.6) * life * PC.a * 1.4);", blend="trans")
    M["Shard"] = material("M_FX_Shard", "float2 q = abs(UV - 0.5) * 2.0; float d = q.x * 1.9 + q.y; float inside = step(d, 1.0); float edge = smoothstep(0.62, 1.0, d) * inside; float facet = step(0.5, frac((UV.x + UV.y * 0.6 + R) * 2.0)) * 0.35; return PC.rgb * inside * (0.45 + facet + 2.2 * edge) * PC.a * (1.0 - 0.5 * T);")
    M["Debris"] = material("M_FX_Debris", "float2 q = abs(UV - 0.5) * 2.0; float d = max(q.x * 1.3 + q.y * 0.4, q.y * 1.2 + q.x * 0.3 * R); float edge = smoothstep(0.7, 1.0, d); return lerp(float3(0.02, 0.02, 0.025), PC.rgb * 3.0, edge * (1.0 - T));",
        "float2 q = abs(UV - 0.5) * 2.0; float d = max(q.x * 1.3 + q.y * 0.4, q.y * 1.2 + q.x * 0.3 * R); return step(d, 1.0) * PC.a * saturate((1.0 - T) * 4.0);", blend="trans")
    ARC = ("float k = floor(Time * 16.0 + R * 13.0); float j = frac(sin(k * 12.9898 + R * 78.233) * 43758.5453);\n"
           "float v = UV.y; float x0 = 0.5 + 0.16 * sin(v * 11.0 + R * 40.0 + k * 3.1) + 0.07 * sin(v * 29.0 + R * 13.0 + k * 7.7) + 0.03 * sin(v * 71.0 + k * 1.3);\n"
           "float core = exp(-pow((UV.x - x0) / 0.022, 2.0)); float halo = exp(-pow((UV.x - x0) / 0.12, 2.0)) * 0.35; float ends = pow(saturate(sin(3.14159 * v)), 0.7); float on = step(0.28, j);\n")
    M["Electric"] = material("M_FX_Electric", ARC + "return (PC.rgb * (core + halo) + core * 0.6 * dot(PC.rgb, 0.4)) * ends * on * PC.a * 2.0;")
    M["Beam"] = material("M_FX_Beam", "float k = floor(Time * 20.0); float j = frac(sin(k * 12.9898) * 43758.5453); float y = abs(UV.y - 0.5) * 2.0; float wob = 0.15 * sin(UV.x * 40.0 + k * 5.0); float core = exp(-pow((y + wob * 0.3) / 0.18, 2.0)); float halo = exp(-pow(y / 0.7, 2.0)) * 0.3; return PC.rgb * (core * (0.7 + 0.6 * j) + halo) * 2.0;")
    return M

def layered(path, layers, warmup=None):
    """layers: dicts with t (template), mat (kit name or material path), p (module values, keys like 'SpawnRate.SpawnRate'),
    r (renderer properties, e.g. {'Alignment': 'VelocityAligned'}), e (emitter properties, e.g. {'bLocalSpace': 'True'}).
    The system is rebuilt from scratch every run."""
    folder, name = path.rsplit("/", 1)
    want = set(); cnt = {}
    for l in layers:
        k = cnt.get(l["t"], 0); cnt[l["t"]] = k + 1; want.add(l["t"] if k == 0 else "%s%03d" % (l["t"], k))
    s = None
    if eal.does_asset_exist(path):
        old = eal.load_asset(path)
        have_now = {str(x).split("|")[0] for x in W.get_niagara_rapid_parameters(old)} - {"System"}
        if have_now == want: s = old              # same layers: tune it in place (no delete: deleting a loaded effect can stall the editor)
        else: eal.delete_asset(path)
    if s is None: s = W.create_niagara_system(folder, name, [eal.load_asset(TPL + l["t"]) for l in layers])
    rows = [str(x) for x in W.get_niagara_rapid_parameters(s)]
    have = {x.split("|")[0] for x in rows}
    seen = {}; report = []
    for l in layers:
        k = seen.get(l["t"], 0); seen[l["t"]] = k + 1
        em = l["t"] if k == 0 else "%s%03d" % (l["t"], k)
        if em not in have: report.append("!! no emitter " + em); continue
        missed = [key for key, v in l.get("p", {}).items() if W.set_niagara_rapid_parameter(s, "Constants.%s.%s" % (em, key), v if isinstance(v, (list, tuple)) else [v]) == 0]
        mat = l.get("mat")
        if mat:
            mp = mat if "/" in mat else "%s/M_FX_%s.M_FX_%s" % (KIT, mat, mat)
            W.set_niagara_renderer_property(s, em, "Material", mp)
        bad = [pk for pk, pv in l.get("r", {}).items() if W.set_niagara_renderer_property(s, em, pk, pv) == 0]
        bad += [pk for pk, pv in l.get("e", {}).items() if not W.set_niagara_emitter_property(s, em, pk, pv)]
        report.append("%s:%s%s" % (em, mat, (" missed " + str(missed + bad)) if (missed or bad) else ""))
    if warmup: W.set_niagara_system_property(s, "WarmupTime", str(warmup))
    W.compile_niagara_system(s); eal.save_asset(path, only_if_is_dirty=False)
    print(name, "|", " ; ".join(report)); return s
