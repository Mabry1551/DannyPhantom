"""Fenton Works lab, 17 Dec 2026:
 - the cryo pod that houses the Phantom mech suit: part meshes (SourceAssets/Props/make_cryopod.py), materials, a
   cold-mist effect and the Blueprint /Game/Props/CryoPod/BP_CryoPod (a DPCryoPod: sealed until the story flag
   MechSuitUnlocked is set, then its locks let go and the glass sinks into the base)
 - on the round pad: the tracks and wheels of the vehicle that is not built yet; once the story flag
   AssaultVehicleUnlocked is set the finished Fenton assault vehicle stands there instead (a DPUnlockSwap)
Only this script's own things (folder Dec17 in the map, /Game/Props/CryoPod) are replaced on a re-run."""
import math, unreal
eal = unreal.EditorAssetLibrary; mel = unreal.MaterialEditingLibrary; AT = unreal.AssetToolsHelpers.get_asset_tools(); W = unreal.DPWorldTools
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem); les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
exec(open(unreal.Paths.project_saved_dir() + "ClaudeBridge/lib/prop_bp.py").read())
P = "/Game/Props/CryoPod"; PM = P + "/Materials"; CX = 125.0
# ---------------------------------------------------------------- materials
def new_mat(name):
    path = PM + "/" + name
    m = eal.load_asset(path) if eal.does_asset_exist(path) else AT.create_asset(name, PM, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(m); m.set_editor_property("two_sided", True); return m
def done(m, name): mel.recompile_material(m); eal.save_asset(PM + "/" + name, only_if_is_dirty=False); return PM + "/" + name
def const(m, v, x, y):
    if isinstance(v, tuple):
        e = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, x, y); e.set_editor_property("constant", unreal.LinearColor(v[0], v[1], v[2], 1))
    else:
        e = mel.create_material_expression(m, unreal.MaterialExpressionConstant, x, y); e.set_editor_property("r", v)
    return e
def pbr(name, base, rough, metal, glow=None):
    m = new_mat(name)
    for v, prop, y in ((base, unreal.MaterialProperty.MP_BASE_COLOR, -200), (rough, unreal.MaterialProperty.MP_ROUGHNESS, 0), (metal, unreal.MaterialProperty.MP_METALLIC, 100)):
        mel.connect_material_property(const(m, v, -400, y), "", prop)
    if glow: mel.connect_material_property(const(m, glow, -400, 250), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return done(m, name)
def custom(m, code, inputs, out_type, x, y):
    cu = mel.create_material_expression(m, unreal.MaterialExpressionCustom, x, y); cu.set_editor_property("output_type", out_type)
    pins = []
    for k in inputs:
        ci = unreal.CustomInput(); ci.set_editor_property("input_name", k); pins.append(ci)
    cu.set_editor_property("inputs", pins); cu.set_editor_property("code", code)
    for i, (k, (cls, out, props)) in enumerate(inputs.items()):
        e = mel.create_material_expression(m, cls, x - 420, y + i * 150)
        for pk, pv in props.items(): e.set_editor_property(pk, pv)
        if not mel.connect_material_expressions(e, out, cu, k): raise RuntimeError("could not connect " + k)
    return cu
UV = (unreal.MaterialExpressionTextureCoordinate, "", {}); TIME = (unreal.MaterialExpressionTime, "", {}); FRES = (unreal.MaterialExpressionFresnel, "", {"exponent": 2.5, "base_reflect_fraction": 0.03})
CLOUDS = (unreal.MaterialExpressionTextureObject, "", {"texture": eal.load_asset("/Game/GhostZone/Textures/T_GZ_Clouds"), "sampler_type": unreal.MaterialSamplerType.SAMPLERTYPE_MASKS})
PCOL = (unreal.MaterialExpressionParticleColor, "RGBA", {})
F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3; F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
M = {}
M["Metal"] = pbr("M_CryoPod_Metal", (0.045, 0.05, 0.06), 0.34, 1.0)
M["Dark"] = pbr("M_CryoPod_Dark", (0.012, 0.013, 0.016), 0.55, 0.6)
M["White"] = pbr("M_CryoPod_White", (0.72, 0.76, 0.78), 0.28, 0.1)
M["Hose"] = pbr("M_CryoPod_Hose", (0.015, 0.015, 0.015), 0.7, 0.0)
M["Glow"] = pbr("M_CryoPod_Glow", (0.0, 0.05, 0.03), 0.4, 0.0, (0.15, 6.0, 1.8))
M["Cold"] = pbr("M_CryoPod_ColdLight", (0.0, 0.03, 0.05), 0.4, 0.0, (1.2, 5.5, 7.0))
M["Red"] = pbr("M_CryoPod_Red", (0.05, 0.0, 0.0), 0.4, 0.0, (9.0, 0.35, 0.2))
M["Green"] = pbr("M_CryoPod_Green", (0.0, 0.05, 0.0), 0.4, 0.0, (0.3, 9.0, 1.2))
m = new_mat("M_CryoPod_Glass"); m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT); m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
FROST = "float frost = Texture2DSample(Clouds, CloudsSampler, UV * float2(3.0, 2.0) + float2(0.0, T * 0.003)).g; float low = saturate(1.0 - UV.y * 1.6);\n"
mel.connect_material_property(custom(m, FROST + "return (float3(0.30, 0.95, 1.0) * (0.08 + 0.9 * F) + float3(0.7, 1.0, 1.0) * frost * 0.22 * (0.3 + low)) * 0.7;", {"F": FRES, "UV": UV, "T": TIME, "Clouds": CLOUDS}, F3, -500, -300), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.connect_material_property(custom(m, FROST + "return saturate(0.16 + 0.6 * F + 0.45 * frost * (0.3 + low));", {"F": FRES, "UV": UV, "T": TIME, "Clouds": CLOUDS}, F1, -500, 500), "", unreal.MaterialProperty.MP_OPACITY)
M["Glass"] = done(m, "M_CryoPod_Glass")
m = new_mat("M_CryoPod_Screen"); m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
SCREEN = """
float scan = 0.85 + 0.15 * sin(UV.y * 240.0 + T * 6.0);
float row = floor(UV.y * 8.0);
float len = 0.12 + 0.70 * (0.5 + 0.5 * sin(T * 0.7 + row * 1.7));
float bars = step(0.10, UV.x) * step(UV.x, len) * step(0.30, frac(UV.y * 8.0)) * step(UV.y, 0.62);
float ring = smoothstep(0.025, 0.0, abs(length(UV - float2(0.74, 0.80)) - 0.10)) + smoothstep(0.012, 0.0, abs(length(UV - float2(0.74, 0.80)) - 0.05 * (0.6 + 0.4 * sin(T * 2.0))));
float pulse = step(0.10, UV.x) * step(UV.x, 0.50) * step(0.72, UV.y) * step(UV.y, 0.88) * (0.5 + 0.5 * sin(T * 3.0 + UV.x * 40.0));
return (float3(0.05, 0.9, 0.7) * bars + float3(0.2, 1.0, 0.9) * ring + float3(0.1, 0.8, 1.0) * pulse * 0.6 + float3(0.0, 0.04, 0.05)) * scan * 2.2;
"""
mel.connect_material_property(custom(m, SCREEN, {"UV": UV, "T": TIME}, F3, -500, 0), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR); M["Screen"] = done(m, "M_CryoPod_Screen")
m = new_mat("M_CryoPod_Mist"); m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT); m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE); m.set_editor_property("used_with_niagara_sprites", True)
mel.connect_material_property(custom(m, "float r = length(UV - 0.5) * 2.0; float a = pow(saturate(1.0 - r), 1.6); return PC.rgb * (a * PC.a);", {"UV": UV, "PC": PCOL}, F3, -500, 0), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR); M["Mist"] = done(m, "M_CryoPod_Mist")
print("materials:", len(M))
# ---------------------------------------------------------------- cold mist
T = "HangingParticulates"; mist_path = P + "/NS_CryoPod_Mist"
mist = eal.load_asset(mist_path) if eal.does_asset_exist(mist_path) else W.create_niagara_system(P, "NS_CryoPod_Mist", [eal.load_asset("/Niagara/DefaultAssets/Templates/Emitters/" + T)])
for k, v in {"SpawnRate.SpawnRate": 16.0, "InitializeParticle.Lifetime Min": 4.0, "InitializeParticle.Lifetime Max": 7.0, "InitializeParticle.Uniform Sprite Size Min": 30.0, "InitializeParticle.Uniform Sprite Size Max": 75.0,
             "InitializeParticle.Color": [0.07, 0.16, 0.20, 1.0], "ShapeLocation.Box Size": [150.0, 150.0, 36.0], "WindForce.Wind Speed": [0.0, 0.0, 6.0], "EmitterState.MaxDistance": 100000.0}.items():
    if W.set_niagara_rapid_parameter(mist, "Constants.%s.%s" % (T, k), v if isinstance(v, list) else [v]) == 0: print("mist value not found:", k)
W.set_niagara_renderer_property(mist, T, "Material", M["Mist"] + ".M_CryoPod_Mist"); W.set_niagara_system_property(mist, "WarmupTime", "6"); W.compile_niagara_system(mist); eal.save_asset(mist_path, only_if_is_dirty=False)
# ---------------------------------------------------------------- the pod Blueprint
NAMES = ["Base", "BaseGlow", "Shell", "Strips", "Canopy", "CanopyFrame", "Locks", "Cap", "CapGlow", "Tanks", "Pipes", "Hoses", "Cradle", "Console", "Screen"]
for n in NAMES:          # parts that are already there are read again from their files, so a changed shape arrives
    if eal.does_asset_exist(P + "/Meshes/SM_CryoPod_" + n):
        t = unreal.AssetImportTask(); t.filename = SRC + "SM_CryoPod_" + n + ".obj"; t.destination_path = P + "/Meshes"; t.destination_name = "SM_CryoPod_" + n; t.automated = True; t.replace_existing = True; t.save = False
        AT.import_asset_tasks([t])
for a_ in eal.list_assets(P + "/Meshes", recursive=False):
    if not a_.split(".")[0].split("/")[-1].startswith("SM_"): eal.delete_asset(a_.split(".")[0])
MESH = import_parts("CryoPod", ["SM_CryoPod_" + n for n in NAMES])
def tag(*t): return [unreal.Name(x) for x in t]
def part(n, mat, collide=True, tags=()):
    d = {"name": n, "mesh": MESH["SM_CryoPod_" + n], "mat": M[mat]}
    if not collide: d["collision"] = False
    if tags: d["props"] = {"component_tags": tag(*tags)}
    return d
def light(n, loc, colour, intensity, radius, tags=()):
    pr = {"intensity": float(intensity), "light_color": unreal.Color(r=colour[0], g=colour[1], b=colour[2], a=colour[3]), "attenuation_radius": float(radius), "cast_shadows": False}
    if tags: pr["component_tags"] = tag(*tags)
    return {"name": n, "cls": unreal.PointLightComponent, "loc": loc, "props": pr}
def text(n, words, loc, colour, size, tags=(), yaw=0.0, pitch=0.0):
    pr = {"text": unreal.Text(words), "world_size": float(size), "text_render_color": unreal.Color(r=colour[0], g=colour[1], b=colour[2], a=colour[3]), "horizontal_alignment": unreal.HorizTextAligment.EHTA_CENTER, "vertical_alignment": unreal.VerticalTextAligment.EVRTA_TEXT_CENTER}
    if tags: pr["component_tags"] = tag(*tags)
    return {"name": n, "cls": unreal.TextRenderComponent, "loc": loc, "rot": (pitch, yaw, 0), "props": pr}
sk = eal.load_asset("/Game/Characters/PhantomMech/SK_PhantomMech"); pose = eal.load_asset("/Game/Characters/PhantomMech/A_PhantomMech_Jump_with_Arms_Open")
play = unreal.SingleAnimationPlayData(); play.set_editor_property("anim_to_play", pose); play.set_editor_property("saved_position", 0.0); play.set_editor_property("saved_play_rate", 0.0)
for k, v in (("saved_looping", False), ("saved_playing", False)):
    try: play.set_editor_property(k, v)
    except Exception: play.set_editor_property("b_" + k, v)
sphere = "/Engine/BasicShapes/Sphere.Sphere"
parts = [
    part("Base", "Metal"), part("BaseGlow", "Glow", False), part("Shell", "White"), part("Strips", "Cold", False),
    part("Canopy", "Glass", True, ("PodCanopy",)), part("CanopyFrame", "Metal", False, ("PodCanopy",)), part("Locks", "Dark", False, ("PodLocked",)),
    part("Cap", "Metal"), part("CapGlow", "Glow", False), part("Tanks", "White"), part("Pipes", "Metal", False), part("Hoses", "Hose", False),
    part("Cradle", "Dark", False), part("Console", "Metal"), part("Screen", "Screen", False),
    {"name": "Suit", "cls": unreal.SkeletalMeshComponent, "loc": (CX, 0, 46), "rot": (0, -90, 0), "scale": (1.15, 1.15, 1.15), "collision": False,
     "props": {"skeletal_mesh_asset": sk, "animation_mode": unreal.AnimationMode.ANIMATION_SINGLE_NODE, "animation_data": play, "component_tags": tag("PodSuit")}},
    {"name": "Mist", "cls": unreal.NiagaraComponent, "loc": (CX, 0, 62), "props": {"asset": mist}},
    {"name": "LampLocked", "mesh": sphere, "mat": M["Red"], "loc": (CX + 139, 0, 307), "scale": (0.1, 0.16, 0.07), "collision": False, "props": {"component_tags": tag("PodLocked")}},
    {"name": "LampOpen", "mesh": sphere, "mat": M["Green"], "loc": (CX + 139, 0, 307), "scale": (0.1, 0.16, 0.07), "collision": False, "props": {"component_tags": tag("PodUnlocked"), "visible": False}},
    light("LightInside", (CX + 20, 0, 262), (120, 235, 255, 255), 2600, 420, ("PodPulse",)), light("LightFeet", (CX + 40, 0, 70), (90, 220, 255, 255), 700, 300, ("PodPulse",)),
    light("LightLocked", (CX + 185, 0, 318), (255, 50, 40, 255), 260, 200, ("PodLocked",)), dict(light("LightOpen", (CX + 175, 0, 300), (60, 255, 110, 255), 1100, 480, ("PodUnlocked",)), **{}),
    light("LightScreen", (CX + 190, -178, 140), (80, 255, 220, 255), 300, 220),
    text("TextLocked", "CRYO-LOCK ENGAGED", (CX + 141, 0, 326), (255, 70, 55, 255), 13, ("PodLocked",)), text("TextOpen", "SUIT READY", (CX + 141, 0, 326), (90, 255, 130, 255), 15, ("PodUnlocked",)),
    text("TextPlate", "EXO-SUIT BAY 01", (CX + 163, -178, 60), (150, 255, 220, 255), 7),
]
for p_ in parts:          # the unlocked look starts switched off, so the editor shows the pod sealed
    if p_["name"] in ("LightOpen", "TextOpen"): p_["props"]["visible"] = False
bp = make_bp(P + "/BP_CryoPod", parts, parent_class=unreal.DPCryoPod)
cdo = unreal.get_default_object(bp.generated_class()); cdo.set_editor_property("canopy_open_offset", unreal.Vector(0, 0, -248)); cdo.set_editor_property("open_seconds", 4.5)
unreal.BlueprintEditorLibrary.compile_blueprint(bp); eal.save_asset(P + "/BP_CryoPod", only_if_is_dirty=False)
print("pod Blueprint made with", len(parts), "parts")
# ---------------------------------------------------------------- placing it all in the lab
w = ues.get_editor_world()
if w.get_name() != "FentonWorks":
    assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
    les.load_level("/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"); w = ues.get_editor_world()
for a in list(eas.get_all_level_actors()):
    if str(a.get_folder_path()).startswith("Dec17"): eas.destroy_actor(a)
def spawn(what, label, loc, rot=(0, 0, 0), scale=(1, 1, 1), folder="Dec17"):
    r = unreal.Rotator(roll=rot[2], pitch=rot[0], yaw=rot[1])
    a = eas.spawn_actor_from_class(what, unreal.Vector(*loc), r) if isinstance(what, (type, unreal.Class)) else eas.spawn_actor_from_object(what, unreal.Vector(*loc), r)
    a.set_actor_label(label); a.set_folder_path(folder); a.set_actor_scale3d(unreal.Vector(*scale)); return a
PAD = (8368.0, -3032.0, -290.0); YAW = 30.0; S = 2.7
fx, fy = math.cos(math.radians(YAW)), math.sin(math.radians(YAW)); rx, ry = -fy, fx
def on_pad(along, side, up): return (PAD[0] + fx * along + rx * side, PAD[1] + fy * along + ry * side, PAD[2] + up)
wheels = eal.load_asset("/Game/Objects/Vehicles/TracksAndWheels/SM_TracksAndWheels"); locked = []
for i, side in enumerate((-145.0, 145.0)):
    locked.append(spawn(wheels, "Unbuilt Vehicle - Tracks And Wheels %s" % "LR"[i], on_pad(0, side, 21 * S), (0, YAW, 0), (S, S, S), "Dec17/VehiclePad"))
cyl = eal.load_asset("/Engine/BasicShapes/Cylinder"); metal = eal.load_asset("/Game/Materials/Placeholder/MI_PH_Metal")
for i, (along, up) in enumerate(((-95 * S + 30, 38.0), (-12.0, 38.0), (42 * S, 57.0), (80 * S, 57.0)), 1):
    a = spawn(unreal.StaticMeshActor, "Unbuilt Vehicle - Axle %d" % i, on_pad(along, 0, up), (0, YAW, 90), (0.11, 0.11, 2.75), "Dec17/VehiclePad")
    a.static_mesh_component.set_static_mesh(cyl); a.static_mesh_component.set_material(0, metal); locked.append(a)
veh = spawn(eal.load_asset("/Game/Objects/Vehicles/FentonAssaultVehicle/SM_FentonAssaultVehicle"), "Fenton Assault Vehicle (shown once unlocked)", on_pad(0, 0, 68 * S), (0, YAW, 0), (S, S, S), "Dec17/VehiclePad")
sw = spawn(unreal.DPUnlockSwap, "Vehicle Pad Swap (flag AssaultVehicleUnlocked)", (PAD[0], PAD[1], PAD[2] + 20), folder="Dec17/VehiclePad")
sw.set_editor_property("unlock_flag", "AssaultVehicleUnlocked"); sw.set_editor_property("shown_while_locked", locked); sw.set_editor_property("shown_when_unlocked", [veh])
pod = spawn(eal.load_blueprint_class(P + "/BP_CryoPod"), "Mech Suit Cryo Pod (flag MechSuitUnlocked)", (7958.0, -2230.0, -317.0), folder="Dec17/CryoPod")
print("placed: %d pieces on the pad, the vehicle, the swap, and the pod" % len(locked))
print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
