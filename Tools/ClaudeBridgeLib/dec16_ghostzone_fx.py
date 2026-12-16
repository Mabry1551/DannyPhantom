"""Ghost Zone Niagara effects in /Game/GhostZone/FX, built from the engine's emitter templates and tuned by
number (DPWorldTools.set_niagara_rapid_parameter), each drawing with one of the M_GZ_ materials:
  NS_GZ_Specks        drifting green specks (made to follow the camera by DPCameraFollowFX)
  NS_GZ_Stream        a stream of ecto dust blowing one way
  NS_GZ_Aurora        northern-lights curtains, green below and violet above, slowly folding
  NS_GZ_Nebula / NS_GZ_NebulaViolet   big slow clouds of glowing gas
  NS_GZ_Vortex        a huge slowly turning spiral
Safe to run again: the effects are updated in place."""
import unreal
eal = unreal.EditorAssetLibrary; W = unreal.DPWorldTools
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
FX = "/Game/GhostZone/FX"; E = "/Niagara/DefaultAssets/Templates/Emitters/"; M = "/Game/GhostZone/Materials/"
def make(name, template, material, params, warmup=0.0):
    path = FX + "/" + name
    s = eal.load_asset(path) if eal.does_asset_exist(path) else W.create_niagara_system(FX, name, [eal.load_asset(E + template)])
    missed = []
    for k, v in params.items():
        if W.set_niagara_rapid_parameter(s, "Constants.%s.%s" % (template, k), v if isinstance(v, (list, tuple)) else [v]) == 0: missed.append(k)
    n = W.set_niagara_renderer_property(s, template, "Material", "%s%s.%s" % (M, material, material))
    W.set_niagara_system_property(s, "WarmupTime", str(warmup))
    W.compile_niagara_system(s); eal.save_asset(path, only_if_is_dirty=False)
    print("%s: %d values set%s, material on %d renderer(s)" % (name, len(params) - len(missed), (" (NOT FOUND: %s)" % missed) if missed else "", n))
    return s
FAR = {"EmitterState.MaxDistance": 10000000.0}
make("NS_GZ_Specks", "HangingParticulates", "M_GZ_Mote", dict(FAR, **{
    "SpawnRate.SpawnRate": 420.0, "InitializeParticle.Lifetime Min": 10.0, "InitializeParticle.Lifetime Max": 16.0,
    "InitializeParticle.Uniform Sprite Size Min": 5.0, "InitializeParticle.Uniform Sprite Size Max": 16.0,
    "InitializeParticle.Color": [0.6, 5.0, 1.4, 1.0], "ShapeLocation.Box Size": [9000.0, 9000.0, 6000.0], "WindForce.Wind Speed": [14.0, 6.0, 3.0]}), warmup=8.0)
make("NS_GZ_Stream", "HangingParticulates", "M_GZ_Mote", dict(FAR, **{
    "SpawnRate.SpawnRate": 45.0, "InitializeParticle.Lifetime Min": 14.0, "InitializeParticle.Lifetime Max": 20.0,
    "InitializeParticle.Uniform Sprite Size Min": 8.0, "InitializeParticle.Uniform Sprite Size Max": 40.0,
    "InitializeParticle.Color": [0.5, 4.0, 1.6, 1.0], "ShapeLocation.Box Size": [500.0, 500.0, 500.0], "WindForce.Wind Speed": [260.0, 0.0, 30.0]}), warmup=15.0)
make("NS_GZ_Aurora", "HangingParticulates", "M_GZ_Aurora", dict(FAR, **{
    "SpawnRate.SpawnRate": 0.9, "InitializeParticle.Lifetime Min": 26.0, "InitializeParticle.Lifetime Max": 36.0,
    "InitializeParticle.Uniform Sprite Size Min": 5500.0, "InitializeParticle.Uniform Sprite Size Max": 8500.0,
    "InitializeParticle.Sprite Rotation Angle Min": 0.0, "InitializeParticle.Sprite Rotation Angle Max": 0.0,
    "InitializeParticle.Color": [1.0, 1.0, 1.0, 1.0], "ShapeLocation.Box Size": [13000.0, 700.0, 500.0], "WindForce.Wind Speed": [25.0, 0.0, 0.0]}), warmup=30.0)
NEB = dict(FAR, **{"SpawnRate.SpawnRate": 0.28, "InitializeParticle.Lifetime Min": 40.0, "InitializeParticle.Lifetime Max": 60.0,
    "InitializeParticle.Uniform Sprite Size Min": 4000.0, "InitializeParticle.Uniform Sprite Size Max": 9000.0,
    "ShapeLocation.Box Size": [9000.0, 9000.0, 3500.0], "WindForce.Wind Speed": [15.0, 8.0, 0.0]})
make("NS_GZ_Nebula", "HangingParticulates", "M_GZ_Nebula", dict(NEB, **{"InitializeParticle.Color": [0.30, 1.30, 0.60, 1.0]}), warmup=45.0)
make("NS_GZ_NebulaViolet", "HangingParticulates", "M_GZ_Nebula", dict(NEB, **{"InitializeParticle.Color": [0.70, 0.25, 1.40, 1.0]}), warmup=45.0)
make("NS_GZ_Vortex", "SingleLoopingParticle", "M_GZ_Vortex", dict(FAR, **{
    "InitializeParticle.Uniform Sprite Size": 14000.0, "InitializeParticle.Sprite Size Min": [14000.0, 14000.0], "InitializeParticle.Sprite Size Max": [14000.0, 14000.0],
    "InitializeParticle.Color": [0.25, 1.0, 0.40, 1.0], "InitializeParticle.Lifetime Min": 100000.0, "InitializeParticle.Lifetime Max": 100000.0,
    "EmitterState.Loop Duration": 100000.0}), warmup=1.0)
