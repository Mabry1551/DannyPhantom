"""Sam and Tucker stop walking with Danny once M5 starts, wait by the gym, and run outside when the Ember fight
starts. Ember's speakers glow red while they can be hit. The game over screen's load button loads the last quicksave.
Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary; T = unreal.DPBlueprintGraphTools
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
# game over: "load last save" = the last quicksave
P = "/Game/UI/Menus/WB_GameOver"; bp = eal.load_asset(P)
d = " ".join(T.describe_nodes(bp, "EventGraph", ["K2Node_CallFunction_7"]))
if "Viewport" in d.replace(" ", ""):
    print("game over load button -> last quicksave:", T.replace_function_call(bp, "EventGraph", "K2Node_CallFunction_7", unreal.DPGameFlowLibrary, "LoadQuickSave"))
    print(T.compile_with_report(bp)[:200], "saved:", eal.save_asset(P, only_if_is_dirty=False))
else: print("game over node 7:", d[:90])
# speakers glow
P = "/Game/Bosses/Ember/BP_SpeakerStack"; bp = eal.load_asset(P)
cdo = unreal.get_default_object(bp.generated_class()); cdo.set_editor_property("glow", True)
print(T.compile_with_report(bp)[:200], "speaker saved:", eal.save_asset(P, only_if_is_dirty=False), "glow:", unreal.get_default_object(eal.load_asset(P).generated_class()).get_editor_property("glow"))
# mission data
P = "/Game/Missions/Act1/DA_M5_EmbersConcert"; bk = "/Game/_Backups/M5Friends/DA_M5_EmbersConcert"
if not eal.does_asset_exist(bk): print("M5 backup:", bool(eal.duplicate_asset(P, bk)), eal.save_asset(bk, only_if_is_dirty=False))
da = eal.load_asset(P); objs = list(da.get_editor_property("objectives"))
objs[0].set_editor_property("stop_following", [unreal.DPCompanion.SAM, unreal.DPCompanion.TUCKER])
for o in objs:
    if str(o.get_editor_property("target_tag")) == "M5_Ember":
        flags = [str(f) for f in o.get_editor_property("set_story_flags")]
        if "M5_FightStarted" not in flags: o.set_editor_property("set_story_flags", flags + ["M5_FightStarted"])
da.set_editor_property("objectives", objs); print("M5 saved:", eal.save_asset(P, only_if_is_dirty=False))
for n, o in enumerate(eal.load_asset(P).get_editor_property("objectives")):
    g = o.get_editor_property; print("M5", n, "|", g("text"), "|", g("target_tag"), "| stop following:", [str(x).split(".")[-1].split(":")[0] for x in g("stop_following")], "| flags:", [str(f) for f in g("set_story_flags")])
# the school
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if w.get_name() != "Casper_High":
    assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
    les.load_level("/Game/ThirdPerson/Maps/CasperHigh/Casper_High"); w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
for l in ("M5 Sam", "M5 Tucker", "M5 Outside", "M5 Gym Entrance", "M5 Ember"):
    a = acts[l]; p = a.get_actor_location(); print(l, "(%.0f, %.0f, %.0f)" % (p.x, p.y, p.z))
out = acts["M5 Outside"].get_actor_location()
def spawn(cls, label, loc):
    a = acts.get(label) or eas.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(0, 0, 0))
    a.set_actor_label(label); a.set_actor_location(unreal.Vector(*loc), False, False); a.set_folder_path("Missions/M5"); acts[label] = a; return a
for who, dx, tag in (("M5 Sam", -110.0, "M5_SamWait"), ("M5 Tucker", 110.0, "M5_TuckerWait")):
    tp = spawn(unreal.TargetPoint, who + " Waits Here", (out.x + dx, out.y, acts[who].get_actor_location().z)); tp.tags = [tag]
    n = acts[who]; n.modify(); n.set_editor_property("leave_to_tag", tag); n.set_editor_property("stay_where_they_go", True)
r = spawn(unreal.DPStoryFlagRelay, "M5 Relay Friends Run Out", (out.x, out.y, out.z + 150.0))
r.set_editor_property("story_flag", "M5_FightStarted"); r.set_editor_property("function_name", "RunToLeaveTag"); r.set_editor_property("targets", [acts["M5 Sam"], acts["M5 Tucker"]])
print("map saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/CasperHigh/Casper_High"))
print("dirty left:", [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()] + [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()])
