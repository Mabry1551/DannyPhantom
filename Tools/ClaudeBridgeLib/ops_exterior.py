"""Shows the Ops Center on top of Fenton Works from the start in the open world (it was hidden until a story flag),
with its collision on. If the M4 rooftop token or trigger would then sit inside it, they are lifted onto its roof
surface. Safe to run again."""
import unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map changes"
if unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_name() != "OpenWorldMap": les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
WP = unreal.WorldPartitionBlueprintLibrary
WP.load_actors([d.guid for d in WP.get_actor_descs() if str(d.label) in ("BP_FentonWorks", "Fenton Works Top Relay") or str(d.label).startswith("M4 ")])
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
bp = acts["BP_FentonWorks"]; relay = acts["Fenton Works Top Relay"]
top = next(c for c in bp.get_components_by_class(unreal.StaticMeshComponent) if c.get_name() == "top")
bp.modify(); top.set_visibility(True); top.set_collision_enabled(unreal.CollisionEnabled.QUERY_AND_PHYSICS)
relay.modify(); relay.set_editor_property("hide_until_flag", False)
o, e, r = unreal.SystemLibrary.get_component_bounds(top)
print("top shown; bounds centre (%d, %d, %d) half (%d, %d, %d); trace flag %s" % (o.x, o.y, o.z, e.x, e.y, e.z, top.static_mesh.get_editor_property("body_setup").get_editor_property("collision_trace_flag")))
TT = unreal.TraceTypeQuery.TRACE_TYPE_QUERY1
for label in ("M4 Token", "M4 Rooftop", "M4 Token Spot"):
    a = acts.get(label)
    if not a: continue
    p = a.get_actor_location()
    inside = abs(p.x - o.x) < e.x and abs(p.y - o.y) < e.y and abs(p.z - o.z) < e.z
    h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(p.x, p.y, o.z + e.z + 500), unreal.Vector(p.x, p.y, p.z - 50), TT, True, [a], unreal.DrawDebugTrace.NONE, True)
    t = h.to_tuple() if h else None
    surf = t[4].z if t and t[0] else None
    by = t[9].get_name() if t and t[0] and t[9] else None
    print(" ", label, "at z %d | inside top bounds %s | first surface above it z %s (%s)" % (p.z, inside, int(surf) if surf else None, by))
    if surf and surf > p.z + 20 and by == bp.get_name():
        a.modify(); lift = (surf - p.z) + (40 if "Token" in label else 190)
        a.set_actor_location(unreal.Vector(p.x, p.y, p.z + lift), False, False); print("    lifted by", int(lift))
print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
