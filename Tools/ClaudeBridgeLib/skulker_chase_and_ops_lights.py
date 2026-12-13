"""(1) Skulker's chase: eight waypoints tagged SkulkerChase/ChaseNN looping round the salvage yard and the streets next to
it, above roofs and wreck stacks, plus his last taunt line (original). (2) Ops Center lights made movable so they light
the room without a lighting build. Safe to run again."""
import math, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map changes"
NEW = [("Skulker_ChaseTaunt", [("Skulker", "Enough. You fly well for a specimen. Next time, the hunt is on my ground, and you will not see the trap.")])]
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue"); before = dt.export_to_csv_string().splitlines()
def row(key, who, line): return '%s,"%s","None","%s","0.000000","None"' % (key, who, line)
have = {l.split(",")[0] for l in before}
add = [row("%s_%d" % (k, i + 1), who, line) for k, lines in NEW for i, (who, line) in enumerate(lines) if "%s_%d" % (k, i + 1) not in have]
if add:
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add)); after = dt.export_to_csv_string().splitlines()
    if after[:len(before)] != before or len(after) != len(before) + len(add):
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
    print("taunt line added:", eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))
# ---- chase waypoints ----
les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap"); w = ues.get_editor_world()
WP = unreal.WorldPartitionBlueprintLibrary
C = (-19000.0, -51000.0)
WP.load_actors([d.guid for d in WP.get_actor_descs() if abs(d.bounds.min.x / 2 + d.bounds.max.x / 2 - C[0]) < 9000 and abs(d.bounds.min.y / 2 + d.bounds.max.y / 2 - C[1]) < 9000 and (d.bounds.max.x - d.bounds.min.x) < 60000])
sk = next((a for a in eas.get_all_level_actors() if a.get_class().get_name().startswith("DPSkulkerBoss") or a.get_class().get_name().startswith("BP_Skulker")), None)
home = sk.get_actor_location() if sk else unreal.Vector(C[0], C[1], 800)
for a in list(eas.get_all_level_actors()):
    if "SkulkerChase" in [str(t) for t in a.tags]: eas.destroy_actor(a)
TT = unreal.TraceTypeQuery.TRACE_TYPE_QUERY1
def top(x, y):
    h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, home.z + 6000), unreal.Vector(x, y, home.z - 6000), TT, True, [sk] if sk else [], unreal.DrawDebugTrace.NONE, True)
    t = h.to_tuple() if h else None
    return t[4].z if t and t[0] else home.z
pts = []
for i in range(8):
    ang = i * math.pi / 4.0; r = 2600.0 if i % 2 == 0 else 3900.0          # in and out: yard, then the streets beyond the fence
    x, y = home.x + math.cos(ang) * r, home.y + math.sin(ang) * r
    z = top(x, y) + (380.0 if i % 2 == 0 else 650.0)                          # low over the stacks, higher over the roofs
    t = eas.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(x, y, z), unreal.Rotator(0, 0, 0))
    t.set_actor_label("Skulker Chase %02d" % (i + 1)); t.tags = ["SkulkerChase", "Chase%02d" % (i + 1)]; t.set_folder_path("Missions/M10/SalvageYard/Chase")
    pts.append((int(x), int(y), int(z)))
print("Skulker at", [int(v) for v in home.to_tuple()] if sk else "not found (used the yard centre)", "| chase points:", pts)
print("open world saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
# ---- Ops Center lights ----
les.load_level("/Game/ThirdPerson/Maps/OpsCenter/OpsCenter"); w = ues.get_editor_world(); n = 0
for a in eas.get_all_level_actors():
    c = a.get_component_by_class(unreal.LightComponent)
    if c and not isinstance(c, (unreal.SkyLightComponent, unreal.DirectionalLightComponent)):
        a.root_component.set_mobility(unreal.ComponentMobility.MOVABLE); n += 1
        units = c.get_editor_property("intensity_units") if hasattr(c, "intensity_units") else None
print("Ops Center lights made movable:", n, "| units", units, "| saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/OpsCenter/OpsCenter"))
