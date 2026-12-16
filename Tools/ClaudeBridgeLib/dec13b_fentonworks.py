"""Dec 13 (2): FentonWorks lab. Suit locker moves away from the portal; the portal shows PortalMain and hides
PortalDeep when it comes on; Mom and Dad spend most of their time in the lab (portal and the car pad). New dialogue rows."""
import unreal
eal = unreal.EditorAssetLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
# ---- dialogue (all lines original) ----
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue")
before = dt.export_to_csv_string().splitlines()
def row(key, who, line): return '%s,"%s","None","%s","0.000000","None"' % (key, who, line)
new = [row("M10_JackCaged_1", "Jack", "Hey! Let me out of here! This cage is NOT up to Fenton standards!"),
       row("M10_JackCaged_2", "Danny", "Dad! Hang on... I have to get him out of there."),
       row("M10_JackSeesPhantom_1", "Jack", "You! Ghost boy! Don't you come one step closer to this cage!"),
       row("M9_WaitNight_1", "Danny", "Okay. Sun's going down. Now I just wait and see what shows up.")]
have = {l.split(",")[0] for l in before}
add = [l for l in new if l.split(",")[0] not in have]
if add:
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add))
    after = dt.export_to_csv_string().splitlines()
    if after[:len(before)] != before or len(after) != len(before) + len(add):
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
    print("dialogue rows added:", len(add), "saved:", eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))
# ---- map ----
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if w.get_name() != "FentonWorks":
    assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
    les.load_level("/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"); w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
def floor_z(x, y, z_from, z_to):
    hit = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, z_from), unreal.Vector(x, y, z_to), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
    return hit.to_tuple()[4].z if hit and hit.to_tuple()[0] else None     # impact point
# 1) suit locker: 800 further along the wall, away from the portal (only if there is lab floor there)
locker = [a for l, a in acts.items() if l.startswith("Suit Locker")] + ([acts["M2 Jumpsuit"]] if "M2 Jumpsuit" in acts else [])
if locker and "moved" not in [str(t) for t in acts["Suit Locker Base"].tags]:
    b = acts["Suit Locker Base"].get_actor_location(); fz = floor_z(b.x, b.y - 800, b.z + 400, b.z - 400)
    print("floor at new spot:", fz, "old base z", b.z)
    if fz is not None and abs(fz - (b.z - 10)) < 120:
        for a in locker:
            a.modify(); p = a.get_actor_location(); a.set_actor_location(unreal.Vector(p.x, p.y - 800, p.z), False, False)
        acts["Suit Locker Base"].tags = list(acts["Suit Locker Base"].tags) + ["moved"]
        print("suit locker moved 8 m further from the portal")
    else:
        print("suit locker NOT moved: no lab floor at the new spot")
# 2) the portal when it comes on
portal = next(a for a in eas.get_all_level_actors() if a.get_class().get_name().startswith("BP_Portal"))
r = acts["M2 Relay Portal"]; r.modify()
r.set_editor_property("trigger_components", ["PortalMain"]); r.set_editor_property("hide_components", ["PortalDeep"])
late = acts.get("M2 Relay Portal Look (late)") or eas.spawn_actor_from_class(unreal.DPStoryFlagRelay, r.get_actor_location() + unreal.Vector(0, 100, 0), unreal.Rotator(0, 0, 0))
late.set_actor_label("M2 Relay Portal Look (late)"); late.set_folder_path(r.get_folder_path())
for k, v in (("story_flag", "PortalOpen"), ("targets", [portal]), ("trigger_components", ["PortalMain"]), ("hide_components", ["PortalDeep"]), ("delay", 4.0)):
    late.set_editor_property(k, v)
print("portal relays set")
# 3) parents mostly in the lab
def spot(label, x, y):
    z = floor_z(x, y, 0, -600); a = acts.get(label) or eas.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(x, y, (z or -314) + 2), unreal.Rotator(0, 0, 0))
    a.set_actor_label(label); a.set_folder_path("Routine"); acts[label] = a; return a
pA = spot("Routine Maddie portal", 10250, -2100); pB = spot("Routine Jack portal", 10250, -1600)
pad = spot("Routine Jack car pad", 9000, -1950); padB = spot("Routine Maddie car pad", 9150, -2150)
hr = acts["House Routine"]; members = list(hr.get_editor_property("members"))
for m in members:
    who = m.get_editor_property("who"); n = who.get_actor_label() if who else ""
    spots = list(m.get_editor_property("spots"))
    if "Maddie" in n or "Mom" in n:
        m.set_editor_property("spots", [pA, padB, acts["Routine Maddie lab"], pA, acts["Routine Maddie kitchen"]])
    elif "Jack" in n or "Dad" in n:
        m.set_editor_property("spots", [pad, pB, acts["Routine Jack lab"], pad, acts["Routine Jack living room"]])
    print(n, "spots:", [s.get_actor_label() for s in m.get_editor_property("spots")])
hr.modify(); hr.set_editor_property("members", members)
print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
