"""M5 at the gym, before the concert scene: Danny asks Paulina to dance and is turned down, her friend spills punch
on him, and Dash walks over to laugh. Stand-in students for Paulina and her friend, the existing Dash model for Dash.
All lines are original. Casper High. Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if w.get_name() != "Casper_High":
    assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
    les.load_level("/Game/ThirdPerson/Maps/CasperHigh/Casper_High"); w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
T = unreal.DPObjectiveType; FZ = -174.45; F = "Missions/M5/Dance"
NEW = [("M5_Paulina", [("Danny", "Hey, Paulina. I was wondering if you'd maybe want to dance. With me."), ("Paulina", "That's sweet of you. No."),
                       ("Paulina", "I'm saving my dances for somebody people actually notice."), ("Danny", "Right. Noticed. I'll work on that.")]),
       ("M5_Spill", [("Star", "Paulina, you have to come see the stage... oh. Oh no."), ("Danny", "That was a whole cup of punch. On my one good shirt."), ("Star", "Orange is kind of your colour, though?")]),
       ("M5_Dash", [("Dash", "Fenton! Turned down and soaked in under a minute. That has to be a school record."), ("Dash", "Somebody get this guy a mop. And a date."),
                    ("Danny", "Great talk, Dash. I'm going to go stand somewhere else. For the rest of my life.")])]
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue"); before = dt.export_to_csv_string().splitlines()
def row(key, who, line): return '%s,"%s","None","%s","0.000000","None"' % (key, who, line)
have = {l.split(",")[0] for l in before}
add = [row("%s_%d" % (k, i + 1), who, line) for k, lines in NEW for i, (who, line) in enumerate(lines) if "%s_%d" % (k, i + 1) not in have]
if add:
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add)); after = dt.export_to_csv_string().splitlines()
    if after[:len(before)] != before or len(after) != len(before) + len(add):
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
    print("dialogue rows added:", len(add), eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))
# ---- mission steps
P = "/Game/Missions/Act1/DA_M5_EmbersConcert"; m = eal.load_asset(P); objs = list(m.get_editor_property("objectives"))
if not any(str(o.get_editor_property("target_tag")) == "M5_Paulina" for o in objs):
    i = next(k for k, o in enumerate(objs) if o.get_editor_property("type") == T.CUTSCENE)
    a = unreal.DPObjective()
    for k, v in (("text", unreal.Text("Ask Paulina to dance")), ("type", T.INTERACT), ("target_tag", "M5_Paulina"), ("dialogue_on_complete", "M5_Paulina")): a.set_editor_property(k, v)
    b = unreal.DPObjective()
    for k, v in (("text", unreal.Text("")), ("type", T.PLAY_DIALOGUE), ("target_tag", "M5_Spill"), ("set_story_flags", ["Flash_Orange", "M5_DashComes"]), ("dialogue_on_complete", "M5_Dash")): b.set_editor_property(k, v)
    objs[i:i] = [a, b]; m.set_editor_property("objectives", objs)
print([(str(o.get_editor_property("text"))[:28], str(o.get_editor_property("target_tag"))) for o in m.get_editor_property("objectives")], "saved:", eal.save_asset(P, only_if_is_dirty=False))
# ---- people in the gym, east of the way in, clear of the concert crowd rows (those stand at y 2380 and beyond)
acts = {x.get_actor_label(): x for x in eas.get_all_level_actors()}
def spawn(cls, label, loc, yaw=0.0):
    a = acts.get(label) or eas.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(0, 0, yaw))
    a.set_actor_label(label); a.set_actor_location(unreal.Vector(*loc), False, False); a.set_actor_rotation(unreal.Rotator(0, 0, yaw), False); a.set_folder_path(F); acts[label] = a; return a
TPP = unreal.load_object(None, "/Engine/Tutorial/SubEditors/TutorialAssets/Character/TutorialTPP.TutorialTPP")
IDLE = unreal.load_object(None, "/Engine/Tutorial/SubEditors/TutorialAssets/Character/Tutorial_Idle.Tutorial_Idle")
WALK = unreal.load_object(None, "/Engine/Tutorial/SubEditors/TutorialAssets/Character/Tutorial_Walk_Fwd.Tutorial_Walk_Fwd")
def student(label, loc, yaw, mat, size):
    a = spawn(unreal.DPStoryNPC, label, loc, yaw); mi = eal.load_asset("/Game/Characters/NPCs/Materials/" + mat)
    c = a.get_editor_property("mesh"); c.set_skeletal_mesh_asset(TPP); c.set_editor_property("relative_rotation", unreal.Rotator(0, 0, -90)); c.set_editor_property("relative_scale3d", unreal.Vector(size, size, size))
    c.set_editor_property("relative_location", unreal.Vector(0, 0, -90)); c.set_editor_property("override_materials", [mi] * len(TPP.get_editor_property("materials")))
    a.set_editor_property("idle_animation", IDLE); a.set_editor_property("only_during_missions", ["M5"])
    i = a.get_editor_property("interactable"); i.set_editor_property("interact_tag", "NoTalk"); i.set_editor_property("only_during_objective", True); i.set_editor_property("not_as_ghost", True)
    return a
PX, PY = 4050.0, 1350.0
if "M5 Paulina" not in acts: student("M5 Paulina (stand-in)", (PX, PY, FZ + 92), 180.0, "MI_Student_1", 0.9)    # fix_portal_and_paulina.py then gives her the real Paulina model
student("M5 Star (stand-in)", (PX + 130.0, PY + 150.0, FZ + 92), 200.0, "MI_Student_4", 0.9)
tp = spawn(unreal.DPInteractPoint, "M5 Talk Paulina", (PX - 90.0, PY, FZ + 100)); tp.set_editor_property("only_during_missions", ["M5"])
c = tp.get_components_by_class(unreal.DPInteractableComponent)[0]
for k, v in (("interact_tag", "M5_Paulina"), ("prompt_text", unreal.Text("Ask Paulina to dance")), ("interact_radius", 260.0), ("only_during_objective", True), ("not_as_ghost", True)): c.set_editor_property(k, v)
# Dash: same model and set-up as the Dash already in the main hall
src = acts.get("M1 Dash NPC"); dash = spawn(unreal.DPStoryNPC, "M5 Dash", (PX + 150.0, PY + 760.0, FZ + 92), -100.0)
dm = dash.get_editor_property("mesh")
if src and isinstance(src, unreal.DPStoryNPC):
    sm = src.get_editor_property("mesh")
    dm.set_skeletal_mesh_asset(sm.get_skeletal_mesh_asset())
    for k in ("relative_location", "relative_rotation", "relative_scale3d", "override_materials"): dm.set_editor_property(k, sm.get_editor_property(k))
    for k in ("idle_animation", "walk_animation", "run_animation"): dash.set_editor_property(k, src.get_editor_property(k))
else:
    dm.set_skeletal_mesh_asset(eal.load_asset("/Game/Characters/Dash/SK_Dash")); dm.set_editor_property("relative_scale3d", unreal.Vector(1.1, 1.1, 1.1))
    dash.set_editor_property("idle_animation", eal.load_asset("/Game/Characters/Dash/Animations/Dash_Idle")); dash.set_editor_property("walk_animation", eal.load_asset("/Game/Characters/Dash/Animations/Dash_Walk"))
if not dash.get_editor_property("walk_animation"): dash.set_editor_property("walk_animation", eal.load_asset("/Game/Characters/Dash/Animations/Dash_Walk") or WALK)
dash.set_editor_property("only_during_missions", ["M5"]); dash.set_editor_property("leave_to_tag", "M5_DashSpot"); dash.set_editor_property("stay_where_they_go", True)
di = dash.get_editor_property("interactable"); di.set_editor_property("interact_tag", "NoTalk"); di.set_editor_property("only_during_objective", True); di.set_editor_property("not_as_ghost", True)
spot = spawn(unreal.TargetPoint, "M5 Dash Walks Here", (PX - 60.0, PY + 190.0, FZ + 92)); spot.tags = ["M5_DashSpot"]
relay = spawn(unreal.DPStoryFlagRelay, "M5 Relay Dash Walks Over", (PX, PY + 400.0, FZ + 250))
relay.set_editor_property("story_flag", "M5_DashComes"); relay.set_editor_property("targets", [dash]); relay.set_editor_property("function_name", "Leave")
# a punch table so there is a reason for the cup
def box(label, c, s, mat):
    a = spawn(unreal.StaticMeshActor, label, c); a.static_mesh_component.set_static_mesh(eal.load_asset("/Engine/BasicShapes/Cube")); a.static_mesh_component.set_material(0, eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + mat)); a.set_actor_scale3d(unreal.Vector(s[0] / 100.0, s[1] / 100.0, s[2] / 100.0)); return a
box("M5 Punch Table", (PX + 330.0, PY + 60.0, FZ + 40), (90, 260, 80), "Desk"); box("M5 Punch Bowl", (PX + 330.0, PY + 60.0, FZ + 92), (50, 50, 24), "Yellow")
# is anybody from the concert crowd or the friends standing on them?
near = []
for a in eas.get_all_level_actors():
    if a.get_actor_label().startswith("M5") and str(a.get_folder_path()) != F:
        l = a.get_actor_location()
        if abs(l.x - PX) < 420 and abs(l.y - (PY + 300)) < 650: near.append(a.get_actor_label())
print("Dash set up from:", src.get_actor_label() if src else "model defaults", "| mesh:", dm.get_skeletal_mesh_asset().get_name() if dm.get_skeletal_mesh_asset() else None, "| other M5 pieces close by:", near)
print("save_map:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/CasperHigh/Casper_High"))
