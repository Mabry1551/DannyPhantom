"""Playtest fixes, 11 Dec. NEEDS BUILD b810 OR LATER (it stops at once, changing nothing, if the build is older).
1. Fenton Works: "Ask Dad about the car" beside Jack, once the park concert (M8) is finished; it hands over the keys
   (story flag FamilyCarKeys), which is what makes the family car and its post appear at the kerb.
2. After a card that means a night has passed, Danny wakes in his bedroom: M8 now begins by going home to bed
   ("The next day", then "Leave the house"); Skulker's ending goes home before "The next morning".
All dialogue original. Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
try: unreal.get_default_object(unreal.DPInteractableComponent).get_editor_property("required_mission_complete")
except Exception: raise RuntimeError("this needs build b810 first: nothing was changed")
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
T = unreal.DPObjectiveType; A1 = "/Game/Missions/Act1/"
NEW = [("Jack_Car", [("Danny", "Dad, what's all the banging in the garage this week?"), ("Jack", "The family car! New plugs, new belts, and a ghost-proof bumper of my own design."),
                     ("Jack", "She's parked out front. You've got your permit, so take her round the block. Bring her back in one piece."),
                     ("Danny", "You're handing me the keys? Really?"), ("Jack", "A Fenton has to learn to drive sometime. Just don't touch the red button.")]),
       ("M8_Morning", [("Danny", "The park concert is today. Whatever Ember is doing to everyone, it ends there.")])]
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue"); before = dt.export_to_csv_string().splitlines()
def row(key, who, line): return '%s,"%s","None","%s","0.000000","None"' % (key, who, line)
have = {l.split(",")[0] for l in before}
add = [row("%s_%d" % (k, i + 1), who, line) for k, lines in NEW for i, (who, line) in enumerate(lines) if "%s_%d" % (k, i + 1) not in have]
if add:
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add)); after = dt.export_to_csv_string().splitlines()
    if after[:len(before)] != before or len(after) != len(before) + len(add):
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
    print("dialogue rows added:", len(add), eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))
def tag(o): return str(o.get_editor_property("target_tag"))
def show(m): return [("%d %s [%s]" % (i, str(o.get_editor_property("text"))[:34], tag(o))) for i, o in enumerate(m.get_editor_property("objectives"))]
# ---- M7 ends by going home, not straight to the park
m7 = eal.load_asset(A1 + "DA_M7_GameDay"); objs = list(m7.get_editor_property("objectives"))
for o in objs:
    t = str(o.get_editor_property("text"))
    if t == "Catch the bus to the park": o.set_editor_property("text", unreal.Text("Catch the bus home"))
    if t == "Ride into town": o.set_editor_property("text", unreal.Text("Ride home"))
m7.set_editor_property("objectives", objs); print("M7:", show(m7)[-2:], eal.save_asset(A1 + "DA_M7_GameDay", only_if_is_dirty=False))
# ---- M8: home to bed first, then "The next day" in the bedroom
m8 = eal.load_asset(A1 + "DA_M8_ConcertInThePark"); objs = list(m8.get_editor_property("objectives"))
if not any(tag(o) == "M8_GoHome" for o in objs):
    i = next(k for k, o in enumerate(objs) if tag(o) == "M8_Park")
    objs[i].set_editor_property("time_card", unreal.Text(""))
    a = unreal.DPObjective()
    for k, v in (("type", T.WAIT), ("target_tag", "M8_GoHome"), ("wait_seconds", 0.4), ("open_map_on_complete", "FentonWorks"), ("open_map_arrival_tag", "M6_Morning"), ("secret_rule_off", True), ("no_driving", True)): a.set_editor_property(k, v)
    b = unreal.DPObjective()
    for k, v in (("text", unreal.Text("Leave the house")), ("type", T.REACH_MAP), ("target_tag", "OpenWorldMap"), ("time_card", unreal.Text("The next day")), ("dialogue_on_start", "M8_Morning"), ("waypoint_tag", "DP_WayOut")): b.set_editor_property(k, v)
    objs[i:i] = [a, b]; m8.set_editor_property("objectives", objs)
print("M8:", show(m8)[:4], eal.save_asset(A1 + "DA_M8_ConcertInThePark", only_if_is_dirty=False))
# ---- Skulker: after the ending he is taken home, and "The next morning" finds him in his room
m10 = eal.load_asset(A1 + "DA_M10_TheHunter"); objs = list(m10.get_editor_property("objectives"))
for k, o in enumerate(objs):
    if tag(o) == "M10_Trophy":
        o.set_editor_property("open_map_on_complete", "FentonWorks"); o.set_editor_property("open_map_arrival_tag", "M6_Morning")
        n = objs[k + 1]
        if n.get_editor_property("type") == T.REACH_MAP and tag(n) == "FentonWorks":
            for kk, v in (("type", T.WAIT), ("target_tag", "M10_MorningWait"), ("wait_seconds", 3.0), ("text", unreal.Text("")), ("waypoint_tag", "None")): n.set_editor_property(kk, v)
m10.set_editor_property("objectives", objs); print("M10:", show(m10)[-5:], eal.save_asset(A1 + "DA_M10_TheHunter", only_if_is_dirty=False))
# ---- Fenton Works: the talk with Dad
PATH = "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"; les.load_level(PATH); w = ues.get_editor_world()
A = list(eas.get_all_level_actors()); acts = {a.get_actor_label(): a for a in A}
def usual(a):
    if "Jack" not in a.get_class().get_name() and "Jack" not in a.get_actor_label(): return False
    if "M10" in str(a.get_folder_path()) or "M10" in a.get_actor_label(): return False
    if isinstance(a, (unreal.DPInteractPoint, unreal.DPMissionPlacement, unreal.TargetPoint)): return False
    try: return len(a.get_editor_property("only_during_missions")) == 0
    except Exception: return True
jack = next((a for a in A if usual(a)), None)
spot = jack.get_actor_location() if jack else (acts["M4 Mom Talk"].get_actor_location() if "M4 Mom Talk" in acts else None)
if spot is None:
    mom = next((a for a in A if isinstance(a, unreal.DPInteractPoint) and "Mom" in a.get_actor_label()), None); spot = mom.get_actor_location() if mom else None
if spot is None: raise RuntimeError("could not find Jack or Mom in Fenton Works to place the talk")
p = acts.get("Ask Dad About The Car") or eas.spawn_actor_from_class(unreal.DPInteractPoint, spot, unreal.Rotator(0, 0, 0))
p.set_actor_label("Ask Dad About The Car"); p.set_actor_location(unreal.Vector(spot.x, spot.y, spot.z + 10), False, False); p.set_folder_path("People")
c = p.get_components_by_class(unreal.DPInteractableComponent)[0]
for k, v in (("interact_tag", "Jack_Car"), ("prompt_text", unreal.Text("Ask Dad about the car")), ("interact_radius", 260.0), ("only_during_objective", False), ("not_as_ghost", True), ("yield_to_objectives", True),
             ("dialogue_scene", "Jack_Car"), ("required_mission_complete", "M8"), ("blocked_by_story_flag", "FamilyCarKeys"), ("story_flag_on_use", "FamilyCarKeys"),
             ("tip_on_use", unreal.Text("The family car is parked at the kerb outside Fenton Works. Walk up to the driver's door as Danny to get in. Right trigger goes, left trigger brakes, and the same button gets you out."))):
    c.set_editor_property(k, v)
print("talk placed beside", jack.get_actor_label() if jack else "Mom's spot (no Jack found)", "at (%d, %d, %d)" % (spot.x, spot.y, spot.z), "| saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, PATH))
print("dirty:", [x.get_name() for x in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages() + unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()])
