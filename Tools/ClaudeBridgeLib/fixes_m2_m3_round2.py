"""Fixes after the first full M2/M3 play-through: Danny's own transformation at the end of M2, the four starting
powers, Maddie's spot, the thermos marker, the ghost in the living room, and the family running from the ghost boy.
Safe to run again."""
import math, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert w.get_name() == "FentonWorks"
LAB, GROUND = -317.0, -27.0
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
P = unreal.DPPower

# ---- M2 ----
da = eal.load_asset("/Game/Missions/Act1/DA_M2_ThePortal")
objs = list(da.get_editor_property("objectives"))
for n, o in enumerate(objs):
    if str(o.get_editor_property("target_tag")) == "M2_TurnBack":
        o.set_editor_property("call_on_player_on_start", "GoGhost,ResetGoghost"); o.set_editor_property("wait_seconds", 3.5); objs[n] = o
    if str(o.get_editor_property("target_tag")) == "M2_Transform":
        o.set_editor_property("unlock_powers", [P.INTANGIBILITY, P.INVISIBILITY, P.ECTO_SHIELD, P.FINGER_ZAP]); objs[n] = o
da.set_editor_property("objectives", objs)
print("M2 saved:", eal.save_asset("/Game/Missions/Act1/DA_M2_ThePortal", only_if_is_dirty=False))

# ---- M3 ----
da3 = eal.load_asset("/Game/Missions/Act1/DA_M3_SomethingsWrong")
objs = list(da3.get_editor_property("objectives"))
for n, o in enumerate(objs):
    tag = str(o.get_editor_property("target_tag"))
    if tag == "M3_Thermos": o.set_editor_property("hide_marker", True)
    if tag == "M3_Ghost": o.set_editor_property("dialogue_on_start", "None")
    objs[n] = o
da3.set_editor_property("objectives", objs)
print("M3 saved:", eal.save_asset("/Game/Missions/Act1/DA_M3_SomethingsWrong", only_if_is_dirty=False))
for name, d in (("M2", da), ("M3", da3)):
    for n, o in enumerate(d.get_editor_property("objectives")):
        g = o.get_editor_property
        print(name, n, "|", g("text"), "|", g("target_tag"), "| start:", g("dialogue_on_start"), "| powers:", [str(p).split(".")[-1].split(":")[0] for p in g("unlock_powers")], "| call:", g("call_on_player_on_start"), g("call_on_player_on_complete"), "| no marker" if g("hide_marker") else "")

# ---- level ----
MOM = (10330.0, -1990.0)                       # the other side of the portal from Jack
m = acts["M3 Maddie"]
m.set_actor_location(unreal.Vector(MOM[0], MOM[1], LAB + 92.0), False, False); m.set_actor_rotation(unreal.Rotator(0, 0, 180.0), False)
acts["M3 Mom Report"].set_actor_location(unreal.Vector(MOM[0], MOM[1], LAB + 100.0), False, False)
J = "/Game/Characters/Jack/JackFenton/Animations/"; M = "/Game/Characters/Maddie/MaddieFenton/Animations/"
for label in ("M2 Jack", "M3 Jack"):
    acts[label].set_editor_property("run_animation", eal.load_asset(J + "Running")); acts[label].set_editor_property("walk_animation", eal.load_asset(J + "Walking"))
for label in ("M2 Maddie", "M3 Maddie"):
    acts[label].set_editor_property("run_animation", eal.load_asset(M + "Running")); acts[label].set_editor_property("walk_animation", eal.load_asset(M + "Walking__1_"))
g = acts["M3 Ghost"]
g.set_actor_location(unreal.Vector(7300.0, -350.0, GROUND + 110.0), False, False)
g.get_editor_property("area").set_box_extent(unreal.Vector(250, 200, 10))
wt = acts.get("Ghost Form Watcher") or eas.spawn_actor_from_class(unreal.DPGhostFormWatcher, unreal.Vector(7000, -500, 300), unreal.Rotator(0, 0, 0))
wt.set_actor_label("Ghost Form Watcher"); wt.set_folder_path("Missions")
wt.set_editor_property("targets", [acts[l] for l in ("M2 Jack", "M2 Maddie", "M3 Jack", "M3 Maddie", "M3 Jazz (BP_Jazz)")])
wt.set_editor_property("door_tag", "FW_FrontDoor")
print("watcher targets:", [a.get_actor_label() for a in wt.get_editor_property("targets")])
print("map saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))
