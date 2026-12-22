"""Dec 17: tonight's effects rebuilt as layered Niagara systems on the effects kit (lib/fxkit.py), same paths as before
so the code finds them: the rift (and its closing burst), Technus's blink, burst and smoke, the robot spiders breaking,
the ice shattering and Ember's shield burst. Also the rift's tear material (a swirling dark core and a ragged rim that
boils). Safe to run again (each system is rebuilt from scratch)."""
import unreal
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
exec(open(unreal.Paths.project_saved_dir() + "ClaudeBridge/lib/fxkit.py").read())
M = mats()
# a lit chunk for mesh debris
CH = KIT + "/M_FX_Chunk"
if not eal.does_asset_exist(CH):
    m = AT.create_asset("M_FX_Chunk", KIT, unreal.Material, unreal.MaterialFactoryNew()); m.set_editor_property("used_with_niagara_mesh_particles", True)
    pc = mel.create_material_expression(m, unreal.MaterialExpressionParticleColor, -400, 0); mel.connect_material_property(pc, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    for v, prop, y in ((0.45, unreal.MaterialProperty.MP_ROUGHNESS, 200), (0.7, unreal.MaterialProperty.MP_METALLIC, 300)):
        c = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -400, y); c.set_editor_property("r", v); mel.connect_material_property(c, "", prop)
    mel.recompile_material(m); eal.save_asset(CH, only_if_is_dirty=False)
ice = eal.load_asset("/Game/FX/Ice/M_IceBlock")
if not ice.get_editor_property("used_with_niagara_mesh_particles"):
    ice.set_editor_property("used_with_niagara_mesh_particles", True); mel.recompile_material(ice); eal.save_asset("/Game/FX/Ice/M_IceBlock", only_if_is_dirty=False)

# ---- the tear itself: U = 0 at the middle to 1 at the rim, V = around the edge
material("M_Rift", """
float a = UV.y * 6.28318; float U = UV.x;
float2 p = float2(cos(a), sin(a)) * U;
float sw = Time * 0.35;
float2 s1 = float2(cos(sw) * p.x - sin(sw) * p.y, sin(sw) * p.x + cos(sw) * p.y);
float n1 = Texture2DSample(Clouds, CloudsSampler, s1 * 0.45 + float2(0.3, Time * 0.03)).g;
float n2 = Texture2DSample(Clouds, CloudsSampler, float2(UV.y * 3.0, U * 0.7 - Time * 0.25)).g;
float swirl = pow(saturate(n1 * 1.4 - 0.25), 2.0) * smoothstep(0.1, 0.8, U);
float rimpos = U + (n2 - 0.5) * 0.35 + 0.05 * sin(Time * 9.0 + UV.y * 40.0);
float rim = smoothstep(0.78, 0.98, rimpos);
float hot = smoothstep(0.93, 1.0, rimpos);
float flick = 0.85 + 0.15 * sin(Time * 13.0 + UV.y * 6.0);
float3 core = float3(0.01, 0.0, 0.02) + float3(0.05, 0.9, 0.22) * swirl + float3(0.25, 0.05, 0.5) * swirl * swirl * 0.6;
return (core + float3(0.3, 5.5, 1.1) * rim * flick + float3(2.5, 8.0, 3.0) * hot);""", blend="opaque", folder="/Game/FX/Rift", used=())

G = [0.35, 4.0, 0.9, 1.0]; FAR = {"EmitterState.MaxDistance": 20000.0}
def flash(size, life, col): return {"t": "SimpleSpriteBurst", "mat": "Flash", "p": {"InitializeParticle.Uniform Sprite Size": size, "InitializeParticle.Lifetime": life, "InitializeParticle.Color": col}}
def shock(size, life, col): return {"t": "SimpleSpriteBurst", "mat": "Shock", "p": {"InitializeParticle.Uniform Sprite Size": size, "InitializeParticle.Lifetime": life, "InitializeParticle.Color": col}}
def sparks(n, spd, col, life=(0.5, 1.1), grav=-900.0, cone=90.0, w=(2.0, 4.0), l=(18.0, 48.0)):
    return {"t": "DirectionalBurst", "mat": "Spark", "r": {"Alignment": "VelocityAligned"}, "p": dict(FAR, **{"SpawnBurst_Instantaneous.Spawn Count": n,
        "AddVelocity.Cone Axis": [0.0, 0.0, 1.0], "AddVelocity.Cone Angle": cone, "RandomRangeFloat001.Minimum": spd[0], "RandomRangeFloat001.Maximum": spd[1],
        "GravityForce.Gravity": [0.0, 0.0, grav], "InitializeParticle.Lifetime Min": life[0], "InitializeParticle.Lifetime Max": life[1], "InitializeParticle.Color": col,
        "InitializeParticle.Sprite Size Min": [w[0], l[0]], "InitializeParticle.Sprite Size Max": [w[1], l[1]]})}
def burst(mat, n, spd, col, size, life, drag=1.0, grav=0.0, radius=40.0):
    return {"t": "OmnidirectionalBurst", "mat": mat, "p": dict(FAR, **{"SpawnBurst_Instantaneous.Spawn Count": n, "RandomRangeFloat.Minimum": spd[0], "RandomRangeFloat.Maximum": spd[1],
        "Drag.Drag": drag, "GravityForce.Gravity": [0.0, 0.0, grav], "InitializeParticle.Color": col, "InitializeParticle.Uniform Sprite Size Min": size[0],
        "InitializeParticle.Uniform Sprite Size Max": size[1], "InitializeParticle.Lifetime Min": life[0], "InitializeParticle.Lifetime Max": life[1], "ShapeLocation.Sphere Radius": radius})}
def chunks(mesh, mat, n, scale, spd, col, life=(1.2, 2.2)):
    return {"t": "UpwardMeshBurst", "r": {"Meshes": '((Mesh="%s"))' % mesh, "bOverrideMaterials": "True", "OverrideMaterials": '((ExplicitMat="%s"))' % mat},
        "p": dict(FAR, **{"SpawnBurst_Instantaneous.Spawn Count": n, "InitializeParticle.Mesh Uniform Scale Min": scale[0], "InitializeParticle.Mesh Uniform Scale Max": scale[1],
        "RandomRangeFloat.Minimum": spd[0], "RandomRangeFloat.Maximum": spd[1], "AddVelocity.Cone Angle": 70.0, "InitializeParticle.Color": col,
        "InitializeParticle.Lifetime Min": life[0], "InitializeParticle.Lifetime Max": life[1]})}
def loop_glow(size, col, life=(1.2, 1.6)): return {"t": "SingleLoopingParticle", "mat": "Glow", "p": dict(FAR, **{"InitializeParticle.Uniform Sprite Size": size, "InitializeParticle.Color": col,
        "InitializeParticle.Lifetime Min": life[0], "InitializeParticle.Lifetime Max": life[1], "EmitterState.Loop Duration": life[0]})}
def stream(mat, rate, spd, col, size, life, grav=0.0, cone=60.0, radius=60.0, scale=(1.0, 1.0, 1.0), align=None, drag=0.25):
    l = {"t": "Fountain", "mat": mat, "p": dict(FAR, **{"SpawnRate.SpawnRate": rate, "RandomRangeFloat.Minimum": spd[0], "RandomRangeFloat.Maximum": spd[1],
        "AddVelocity.Cone Angle": cone, "GravityForce.Gravity": [0.0, 0.0, grav], "Drag.Drag": drag, "InitializeParticle.Color": col,
        "InitializeParticle.Uniform Sprite Size Min": size[0], "InitializeParticle.Uniform Sprite Size Max": size[1],
        "InitializeParticle.Lifetime Min": life[0], "InitializeParticle.Lifetime Max": life[1], "ShapeLocation.Sphere Radius": radius, "ShapeLocation.Non Uniform Scale": list(scale)})}
    if align: l["r"] = {"Alignment": align}
    return l
def motes(rate, box, col, size, life, wind):
    return {"t": "HangingParticulates", "mat": "Glow", "p": dict(FAR, **{"SpawnRate.SpawnRate": rate, "ShapeLocation.Box Size": box, "InitializeParticle.Color": col,
        "InitializeParticle.Uniform Sprite Size Min": size[0], "InitializeParticle.Uniform Sprite Size Max": size[1], "InitializeParticle.Lifetime Min": life[0],
        "InitializeParticle.Lifetime Max": life[1], "WindForce.Wind Speed": wind})}
CUBE = "/Engine/BasicShapes/Cube.Cube"; CHUNK = CH + ".M_FX_Chunk"

# ---- the rift (looping, centred on the middle of the tear)
layered("/Game/FX/Rift/NS_Rift", [
    loop_glow(620.0, [0.06, 0.9, 0.22, 0.3], (1.3, 1.7)),
    loop_glow(300.0, [0.25, 2.2, 0.6, 0.45], (0.9, 1.2)),
    motes(45.0, [80.0, 220.0, 340.0], G, (3.0, 9.0), (2.0, 4.0), [0.0, 0.0, 30.0]),
    stream("Spark", 30.0, (120.0, 380.0), [0.6, 5.0, 1.2, 1.0], (8.0, 16.0), (0.5, 1.0), grav=-250.0, cone=80.0, radius=60.0, scale=(0.3, 0.8, 2.4), align="VelocityAligned"),
    stream("Electric", 12.0, (0.0, 20.0), [0.6, 5.0, 1.4, 1.0], (70.0, 170.0), (0.1, 0.25), radius=80.0, scale=(0.4, 0.8, 1.8)),
    stream("Smoke", 7.0, (20.0, 60.0), [0.02, 0.14, 0.05, 0.55], (90.0, 180.0), (2.5, 4.0), grav=35.0, radius=70.0, scale=(0.4, 0.8, 1.6)),
    {"t": "DynamicBeam", "mat": "Beam", "p": dict(FAR, **{"BeamEmitterSetup.Beam End": [0.0, 30.0, 290.0], "InitializeParticle.Position Offset": [0.0, -15.0, -145.0],
        "Color.Color": [0.5, 5.0, 1.3, 1.0], "InitializeParticle.Lifetime": 0.18, "EmitterState.Loop Duration": 0.35})},
], warmup=2.0)
layered("/Game/FX/Rift/NS_RiftClose", [
    flash(950.0, 0.45, [1.0, 6.0, 1.6, 1.0]), shock(1500.0, 0.7, [0.5, 4.0, 1.0, 1.0]),
    sparks(140, (600.0, 1700.0), [0.6, 5.0, 1.3, 1.0], cone=180.0, grav=-600.0),
    burst("Glow", 220, (200.0, 900.0), G, (3.0, 10.0), (1.0, 2.5), drag=2.5),
    burst("Smoke", 14, (60.0, 220.0), [0.03, 0.25, 0.08, 0.7], (120.0, 260.0), (1.5, 2.5), drag=1.5, grav=60.0, radius=80.0),
    burst("Electric", 20, (60.0, 320.0), [0.6, 5.0, 1.4, 1.0], (90.0, 220.0), (0.15, 0.35), drag=3.0)])
# ---- Technus
TG = [0.3, 4.5, 1.0, 1.0]
layered("/Game/FX/Layered/NS_TechnusBlink", [
    flash(520.0, 0.3, [0.8, 5.0, 1.4, 1.0]), shock(760.0, 0.45, [0.4, 3.5, 1.0, 1.0]),
    burst("Electric", 26, (100.0, 500.0), TG, (60.0, 170.0), (0.12, 0.3), drag=3.0, radius=60.0),
    burst("Shard", 70, (300.0, 950.0), [0.3, 3.0, 0.8, 1.0], (5.0, 13.0), (0.4, 0.9), drag=3.0, radius=50.0),
    sparks(50, (400.0, 1100.0), TG, cone=180.0, grav=-300.0, life=(0.3, 0.7))])
layered("/Game/FX/Layered/NS_TechnusBurst", [
    flash(1700.0, 0.55, [1.0, 6.0, 1.6, 1.0]), shock(2600.0, 0.8, [0.4, 4.0, 1.0, 1.0]),
    sparks(260, (800.0, 2200.0), TG, cone=180.0, grav=-700.0, life=(0.6, 1.4), l=(24.0, 70.0)),
    burst("Electric", 45, (100.0, 700.0), TG, (120.0, 320.0), (0.15, 0.45), drag=2.0, radius=120.0),
    chunks(CUBE, CHUNK, 30, (0.04, 0.12), (500.0, 1300.0), [0.05, 0.06, 0.06, 1.0]),
    burst("Smoke", 26, (80.0, 400.0), [0.05, 0.22, 0.09, 0.75], (180.0, 420.0), (2.0, 3.5), drag=1.5, grav=80.0, radius=120.0),
    burst("Glow", 320, (200.0, 1400.0), TG, (4.0, 12.0), (1.2, 2.8), drag=2.0)])
layered("/Game/FX/Layered/NS_TechnusSmoke", [
    loop_glow(450.0, [0.06, 0.8, 0.2, 0.5], (1.0, 1.4)),
    stream("Smoke", 14.0, (80.0, 200.0), [0.05, 0.2, 0.08, 0.6], (140.0, 320.0), (3.0, 5.0), grav=40.0, cone=25.0, radius=90.0),
    stream("Smoke", 6.0, (40.0, 120.0), [0.02, 0.03, 0.03, 0.6], (160.0, 300.0), (3.5, 5.5), grav=40.0, cone=30.0, radius=110.0),
    stream("Spark", 14.0, (150.0, 450.0), TG, (8.0, 14.0), (0.4, 0.9), grav=-500.0, cone=50.0, radius=60.0, align="VelocityAligned"),
    stream("Electric", 4.0, (0.0, 30.0), TG, (60.0, 160.0), (0.1, 0.22), radius=90.0)], warmup=1.0)
# ---- a robot spider breaking: sparks, flying parts, a puff of smoke, a last fizz
layered("/Game/FX/Layered/NS_SpiderBreak", [
    flash(260.0, 0.22, [3.0, 2.6, 1.6, 1.0]),
    sparks(80, (400.0, 1200.0), [4.0, 2.2, 0.6, 1.0], cone=110.0, grav=-980.0, life=(0.4, 0.9)),
    chunks(CUBE, CHUNK, 14, (0.03, 0.09), (300.0, 800.0), [0.08, 0.09, 0.1, 1.0]),
    burst("Smoke", 7, (40.0, 160.0), [0.06, 0.06, 0.06, 0.7], (70.0, 150.0), (1.0, 1.8), drag=1.5, grav=60.0),
    burst("Electric", 8, (40.0, 200.0), TG, (40.0, 90.0), (0.1, 0.25), drag=3.0),
    burst("Glow", 40, (100.0, 500.0), TG, (3.0, 7.0), (0.6, 1.4), drag=2.5)])
# ---- ice shattering: a cold flash, real ice chunks, shards, glitter and frost mist
IC = [1.2, 3.2, 5.0, 1.0]
layered("/Game/FX/Layered/NS_IceShatter", [
    flash(380.0, 0.3, IC), shock(650.0, 0.5, [0.8, 2.4, 4.0, 1.0]),
    chunks("/Game/FX/Ice/SM_IceBlock.SM_IceBlock", "/Game/FX/Ice/M_IceBlock.M_IceBlock", 18, (0.1, 0.28), (350.0, 900.0), [1.0, 1.0, 1.0, 1.0], life=(1.4, 2.4)),
    sparks(60, (300.0, 900.0), IC, cone=150.0, grav=-700.0, life=(0.4, 0.9), w=(3.0, 6.0), l=(10.0, 24.0)),
    burst("Shard", 70, (250.0, 800.0), [0.9, 2.4, 3.6, 1.0], (6.0, 16.0), (0.6, 1.3), drag=1.2, grav=-500.0),
    {"t": "ConfettiBurst", "mat": "Glow", "p": dict(FAR, **{"SpawnBurst_Instantaneous.Spawn Count": 120, "RandomRangeFloat002.Minimum": 100.0, "RandomRangeFloat002.Maximum": 400.0,
        "InitializeParticle.Color": [1.5, 3.0, 4.0, 1.0], "InitializeParticle.Uniform Sprite Size Min": 1.5, "InitializeParticle.Uniform Sprite Size Max": 4.0,
        "InitializeParticle.Lifetime Min": 1.5, "InitializeParticle.Lifetime Max": 3.0})},
    burst("Smoke", 10, (40.0, 180.0), [0.3, 0.55, 0.65, 0.45], (100.0, 220.0), (1.2, 2.2), drag=1.5, grav=-20.0, radius=60.0)])
# ---- Ember's shield bursting: pink-magenta flash and ring, sparks, crackle and smoke
EP = [4.0, 0.7, 3.0, 1.0]
layered("/Game/FX/Layered/NS_EmberShieldBurst", [
    flash(1300.0, 0.5, [5.0, 1.2, 3.6, 1.0]), shock(2400.0, 0.8, [3.5, 0.6, 2.6, 1.0]),
    sparks(220, (700.0, 2000.0), EP, cone=180.0, grav=-500.0, life=(0.6, 1.3), l=(22.0, 60.0)),
    burst("Glow", 300, (300.0, 1600.0), EP, (4.0, 12.0), (1.2, 2.6), drag=2.0, radius=120.0),
    burst("Electric", 32, (100.0, 600.0), [3.5, 1.0, 4.0, 1.0], (120.0, 300.0), (0.15, 0.4), drag=2.0, radius=150.0),
    burst("Smoke", 14, (80.0, 350.0), [0.14, 0.03, 0.12, 0.6], (200.0, 420.0), (1.8, 3.0), drag=1.5, grav=60.0, radius=150.0)])
# ---- the assault vehicle's jets (looping while the boost lasts; the component points backwards)
import os
if not eal.does_directory_exist("/Game/FX/Vehicle"): eal.make_directory("/Game/FX/Vehicle")
JC = [5.0, 2.4, 0.7, 1.0]
def jet(mat, rate, spd, col, size, life, cone=8.0, grav=0.0, align=None):
    l = stream(mat, rate, spd, col, size, life, grav=grav, cone=cone, radius=12.0, align=align, drag=0.5)
    l["p"]["AddVelocity.Cone Axis"] = [1.0, 0.0, 0.0]; return l
layered("/Game/FX/Vehicle/NS_CarJet", [
    loop_glow(140.0, [1.5, 2.5, 6.0, 0.9], (0.12, 0.16)),
    jet("Glow", 140.0, (700.0, 1100.0), JC, (25.0, 55.0), (0.12, 0.25)),
    jet("Glow", 90.0, (500.0, 800.0), [1.2, 2.2, 6.0, 1.0], (12.0, 24.0), (0.08, 0.14)),
    jet("Spark", 40.0, (900.0, 1600.0), [6.0, 3.0, 1.0, 1.0], (8.0, 14.0), (0.2, 0.4), cone=20.0, grav=-300.0, align="VelocityAligned"),
    jet("Smoke", 18.0, (250.0, 450.0), [0.05, 0.05, 0.06, 0.55], (60.0, 140.0), (0.8, 1.4), cone=15.0, grav=60.0)])
# ---- Danny's dash: a burst of ghost light where he left from
DG = [0.5, 4.5, 1.6, 1.0]
layered("/Game/FX/Dash/NS_DashTrail", [
    flash(260.0, 0.25, [0.8, 4.0, 2.0, 1.0]), shock(380.0, 0.35, [0.5, 3.0, 1.6, 1.0]),
    sparks(36, (300.0, 900.0), DG, cone=180.0, grav=0.0, life=(0.25, 0.5), w=(2.0, 3.0), l=(14.0, 36.0)),
    burst("Glow", 60, (80.0, 300.0), DG, (3.0, 8.0), (0.5, 1.1), drag=3.0, radius=60.0),
    burst("Smoke", 5, (20.0, 80.0), [0.05, 0.3, 0.15, 0.35], (60.0, 120.0), (0.5, 0.9), drag=2.0, radius=40.0)])
print("done")
