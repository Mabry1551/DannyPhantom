"""M7: Sam and Tucker sit apart from everyone on the empty (smaller) bleachers, and the ghost keeps to the field.
Casper High. Safe to run again."""
import unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(); assert w.get_name() == "Casper_High", w.get_name()
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
FZ = -174.45
def top(x, y):
    h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, FZ + 600), unreal.Vector(x, y, FZ - 50), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)
    t = h.to_tuple() if h else None
    return (t[4].z, t[9].get_actor_label() if t[9] else "?") if t else (None, None)
X = -1000.0 + 100.0 * (66.0 - 1.6 - 0.8)          # the second step up of the small bleachers (plan y 30..40)
for who, y in (("M7 Sam", -420.0), ("M7 Tucker", -620.0)):
    z, what = top(X, y)
    a = acts[who]; a.modify(); a.set_actor_location(unreal.Vector(X, y, z + 92.0), False, False); a.set_actor_rotation(unreal.Rotator(0, 0, 0), False)
    print(who, "on", what, "at (%.0f, %.0f, %.0f)" % (X, y, z + 92.0))
z, _ = top(X, -520.0)
for l in ("M7 Talk Friends", "M7 Talk Friends Again"):
    p = acts[l]; p.modify(); p.set_actor_location(unreal.Vector(X, -520.0, z + 100.0), False, False)
    p.get_components_by_class(unreal.DPInteractableComponent)[0].set_editor_property("interact_radius", 420.0)
t = acts["M7 Field"]; t.modify(); t.set_actor_location(unreal.Vector(5800.0, -500.0, FZ + 150.0), False, False); t.get_editor_property("box").set_box_extent(unreal.Vector(350, 700, 250))
wv = acts["M7 Ghost"]; wv.modify(); wv.set_actor_location(unreal.Vector(8200.0, 1000.0, FZ + 200.0), False, False); wv.set_editor_property("leash_radius", 2700.0)
print("ghost keeps within 27 m of the middle of the field")
print("saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/CasperHigh/Casper_High"))
