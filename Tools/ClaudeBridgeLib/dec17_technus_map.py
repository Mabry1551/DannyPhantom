"""Dec 17, stage C: Casper High gets the real Technus. The old stand-in wave is retired (renamed, moved to a Retired
folder, its tag changed so nothing starts it; not deleted), the three haunted computers are tagged TechnusSpawn (they
turn into his spiders), ADPTechnusBoss stands where the wave was, and six TechnusSpot points are traced out around him
so his blinks stay inside the gym. Returns to the map that was open. Safe to run again."""
import math, unreal
eal = unreal.EditorAssetLibrary; eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
came_from = ues.get_editor_world().get_path_name().split(".")[0]
MAP = "/Game/ThirdPerson/Maps/CasperHigh/Casper_High"; F = "Missions/M11"
assert les.load_level(MAP)
w = ues.get_editor_world(); A = list(eas.get_all_level_actors())
prop = lambda a, k: str(a.get_editor_property(k))
waves = [a for a in A if isinstance(a, unreal.DPGhostWave) and prop(a, "wave_tag") in ("M11_Boss", "Retired_M11_Boss")]
assert waves, "no M11 Technus wave found"
wave = waves[0]; at = wave.get_actor_location()
wave.set_editor_property("wave_tag", "Retired_M11_Boss"); wave.set_actor_label("M11 Technus (stand-in, retired)"); wave.set_folder_path(F + "/Retired")
comps = [a for a in A if isinstance(a, unreal.DPHitTarget) and prop(a, "report_tag") == "M11_Terminal"]
for c in comps:
    if "TechnusSpawn" not in [str(t) for t in c.tags]: c.tags = list(c.tags) + ["TechnusSpawn"]
print("computers tagged:", [c.get_actor_label() for c in comps])
FZ = -174.45
old = [a for a in A if a.get_actor_label().startswith("M11 Technus Spot") or a.get_actor_label() == "M11 Technus"]
for a in old: eas.destroy_actor(a)
boss = eas.spawn_actor_from_class(unreal.DPTechnusBoss, unreal.Vector(at.x, at.y, FZ + 110.0), unreal.Rotator(0, 0, 0))
boss.set_actor_label("M11 Technus"); boss.set_folder_path(F)
# blink spots: trace out from him at chest height, stop short of any wall, check there is floor under the spot
o = unreal.Vector(at.x, at.y, FZ + 150.0); n = 0
for i in range(6):
    ang = math.radians(i * 60.0 + 30.0); d = unreal.Vector(math.cos(ang), math.sin(ang), 0.0)
    hit = unreal.SystemLibrary.line_trace_single(w, o, o + d * 1700.0, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [boss, wave], unreal.DrawDebugTrace.NONE, True)
    dist = 1300.0
    if hit and hit.to_tuple()[0]: dist = min(dist, hit.to_tuple()[3] - 250.0)
    print("  spot", i, "room", round(dist))
    if dist < 400.0: print("  spot", i, "too close to a wall:", round(dist)); continue
    p = o + d * dist
    down = unreal.SystemLibrary.line_trace_single(w, p, p - unreal.Vector(0, 0, 800.0), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [boss], unreal.DrawDebugTrace.NONE, True)
    if not down: print("  spot", i, "no floor"); continue
    n += 1
    tp = eas.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(p.x, p.y, FZ + 110.0), unreal.Rotator(0, 0, 0))
    tp.set_actor_label("M11 Technus Spot %02d" % n); tp.tags = ["TechnusSpot%02d" % n]; tp.set_folder_path(F)
print("Technus at", round(at.x), round(at.y), "| spots:", n)
print("saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, MAP))
les.load_level(came_from)
