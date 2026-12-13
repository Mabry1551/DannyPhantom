"""M4: a short "switch to attack mode" step just before the first outdoor ghost fight, with a game tip. Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
T = unreal.DPObjectiveType; P = "/Game/Missions/Act1/DA_M4_GoingGhost"
m = eal.load_asset(P); objs = list(m.get_editor_property("objectives"))
if not any(str(o.get_editor_property("target_tag")) == "AttackModeOn" for o in objs):
    i = next(k for k, o in enumerate(objs) if o.get_editor_property("type") == T.DEFEAT_GHOSTS)
    o = unreal.DPObjective()
    for k, v in (("text", unreal.Text("Switch to attack mode (LB on a controller, Left Shift on keyboard)")), ("type", T.CUSTOM), ("target_tag", "AttackModeOn"),
                 ("tip_on_complete", unreal.Text("Attack mode is built for fighting: your attacks come out faster, your equipped powers are ready in your hands, and Danny always faces where you aim. Press the same button again to leave it."))):
        o.set_editor_property(k, v)
    # the fight's opening line moves onto the new step so it still plays first
    o.set_editor_property("dialogue_on_start", objs[i].get_editor_property("dialogue_on_start")); objs[i].set_editor_property("dialogue_on_start", "None")
    objs.insert(i, o); m.set_editor_property("objectives", objs)
print([(str(o.get_editor_property("text"))[:40], str(o.get_editor_property("target_tag"))) for o in m.get_editor_property("objectives")][4:8], "saved:", eal.save_asset(P, only_if_is_dirty=False))
