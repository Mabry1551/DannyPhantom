"""Fenton Works: a ceiling hatch with a pull-down ladder on the upstairs landing that leads to the Ops Center map.
Locked (a short Danny line) until story flag OpsCenterUnlocked. Also adds the arrival point Spawn_OpsHatch under it
and the two original lines. Safe to run again (replaces only its own pieces, folder 'OpsCenter Hatch')."""
import math, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map changes"
# ---- lines (original) ----
NEW = [("Ops_HatchLocked", [("Danny", "Mom and Dad keep this hatch padlocked. Whatever is up on the roof, they don't want me poking around in it yet.")]),
       ("Ops_LaunchLocked", [("Danny", "Sealed tight. Dad says the launch bay isn't finished. With Dad, that could mean anything.")])]
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue"); before = dt.export_to_csv_string().splitlines()
def row(key, who, line): return '%s,"%s","None","%s","0.000000","None"' % (key, who, line)
have = {l.split(",")[0] for l in before}
add = [row("%s_%d" % (k, i + 1), who, line) for k, lines in NEW for i, (who, line) in enumerate(lines) if "%s_%d" % (k, i + 1) not in have]
if add:
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add)); after = dt.export_to_csv_string().splitlines()
    if after[:len(before)] != before or len(after) != len(before) + len(add):
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
    print("dialogue rows added:", len(add), eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))
# ---- the hatch ----
MAP = "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"
if unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_name() != "FentonWorks": les.load_level(MAP)
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
for a in list(eas.get_all_level_actors()):
    if str(a.get_folder_path()) == "OpsCenter Hatch": eas.destroy_actor(a)
TT = unreal.TraceTypeQuery.TRACE_TYPE_QUERY1
def hit(a, b):
    h = unreal.SystemLibrary.line_trace_single(w, a, b, TT, False, [], unreal.DrawDebugTrace.NONE, True); t = h.to_tuple() if h else None
    return t if t and t[0] else None
UP = 359.0
best = None
for cx, cy in ((7300, 900), (7200, 1000), (7400, 800), (8350, 800), (8300, 650)):          # the open upstairs space by Danny's room
    for r in (0, 60, 120):
        for k in range(1 if r == 0 else 8):
            x, y = cx + r * math.cos(k * math.pi / 4), cy + r * math.sin(k * math.pi / 4)
            f = hit(unreal.Vector(x, y, UP + 150), unreal.Vector(x, y, UP - 120))
            if not f or abs(f[4].z - UP) > 60: continue
            c = hit(unreal.Vector(x, y, f[4].z + 20), unreal.Vector(x, y, f[4].z + 900))
            if not c or c[4].z - f[4].z < 230: continue
            mid = unreal.Vector(x, y, f[4].z + 90)
            room = min(((hit(mid, unreal.Vector(x + 300 * math.cos(j * math.pi / 2), y + 300 * math.sin(j * math.pi / 2), mid.z)) or [None] * 5)[4] or mid + unreal.Vector(300, 0, 0)).distance(mid) for j in range(4))
            if room < 110: continue
            if not best or room > best[0]: best = (room, x, y, f[4].z, c[4].z)
        if best: break
    if best: break
assert best, "no spot on the upstairs landing with ceiling above and room around"
room, x, y, floor, ceil = best
M = lambda n: eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + n)
def box(label, cx, cy, cz, sx, sy, sz, mat, pitch=0.0, collide=True):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(cx, cy, cz), unreal.Rotator(0, pitch, 0))
    c = a.static_mesh_component; c.set_static_mesh(eal.load_asset("/Engine/BasicShapes/Cube")); c.set_material(0, M(mat))
    if not collide: c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    a.set_actor_scale3d(unreal.Vector(sx / 100.0, sy / 100.0, sz / 100.0)); a.set_actor_label(label); a.set_folder_path("OpsCenter Hatch"); return a
box("Ops Hatch Frame", x, y, ceil - 3, 120, 90, 6, "Yellow", collide=False)
box("Ops Hatch Lid", x, y, ceil - 6, 100, 70, 4, "Metal", collide=False)
box("Ops Hatch Padlock", x + 40, y, ceil - 14, 10, 10, 14, "Metal", collide=False)
h = ceil - floor; ln = math.hypot(h, 90); ang = math.degrees(math.atan2(h, 90))
for dy in (-28, 28): box("Ops Hatch Ladder Rail", x - 45, y + dy, floor + h / 2, ln, 6, 6, "Metal", pitch=ang, collide=False)
for k in range(1, int(h // 35)):
    zz = floor + k * 35; xx = x - 90 + 90 * (zz - floor) / h
    box("Ops Hatch Ladder Rung", xx, y, zz, 5, 56, 5, "Metal", collide=False)
d = eas.spawn_actor_from_class(unreal.DPLevelDoor, unreal.Vector(x - 60, y, floor + 90), unreal.Rotator(0, 0, 0)); d.set_actor_label("Ops Hatch (up to the Ops Center)"); d.set_folder_path("OpsCenter Hatch")
for k, v in (("level_name", "OpsCenter"), ("arrival_location", "Spawn_1"), ("required_story_flag", "OpsCenterUnlocked"), ("locked_prompt", unreal.Text("Roof hatch (locked)")), ("locked_dialogue", "Ops_HatchLocked")): d.set_editor_property(k, v)
dc = d.get_components_by_class(unreal.DPInteractableComponent)[0]; dc.set_editor_property("prompt_text", unreal.Text("Climb up to the Ops Center")); dc.set_editor_property("interact_radius", 190.0)
ps = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(x - 170, y, floor + 100), unreal.Rotator(0, 0, 0)); ps.set_editor_property("player_start_tag", "Spawn_OpsHatch"); ps.set_actor_label("Arrival from the Ops Center"); ps.set_folder_path("OpsCenter Hatch")
print("hatch on the landing at (%d, %d), floor %d, ceiling %d, room around %d cm" % (x, y, floor, ceil, room))
print("saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, MAP))
