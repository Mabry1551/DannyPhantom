"""Continuity audit, step 3: the fixes (smallest data changes). Needs build b880 (cutscene copies hide placed DP_<Name> actors).
Safe to run again. Changes are listed in Tools/Continuity/report.md."""
import math, unreal
eal = unreal.EditorAssetLibrary; eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
LOG = []
def say(*a):
    t = " ".join(str(x) for x in a); LOG.append(t); print(t)
# ---------------- missions: two new story flags so things can react to the van leaving and to the last morning
P10 = "/Game/Missions/Act1/DA_M10_OpenSeason" if eal.does_asset_exist("/Game/Missions/Act1/DA_M10_OpenSeason") else "/Game/Missions/Act1/DA_M10_TheHunter"
BK = "/Game/_Backups/Continuity/" + P10.split("/")[-1]
if not eal.does_asset_exist(BK): eal.duplicate_asset(P10, BK); eal.save_asset(BK, only_if_is_dirty=False)
m10 = eal.load_asset(P10); objs = list(m10.get_editor_property("objectives"))
def add_flag(tag, flag):
    for o in objs:
        if str(o.get_editor_property("target_tag")) == tag:
            f = [str(x) for x in o.get_editor_property("set_story_flags")]
            if flag not in f: o.set_editor_property("set_story_flags", f + [flag])
            return True
    return False
say("M10: van step sets M10_VanLeft:", add_flag("M10_VanDoor", "M10_VanLeft"), "| last morning sets M10_Morning2:", add_flag("M10_MorningWait", "M10_Morning2"))
m10.set_editor_property("objectives", objs); eal.save_asset(P10, only_if_is_dirty=False)
def acts(): return {a.get_actor_label(): a for a in eas.get_all_level_actors()}
def hide_outside(a, missions):
    """keep an actor out of sight below the floor except during the given missions (a placement brings it up)."""
    lab = a.get_actor_label(); spot = lab + " (spot)"; A = acts()
    p = A.get(spot)
    if not p:
        t = a.get_actor_transform()
        p = eas.spawn_actor_from_class(unreal.DPMissionPlacement, t.translation, t.rotation.rotator()); p.set_actor_label(spot); p.set_folder_path(str(a.get_folder_path()))
        p.set_editor_property("target", a)
        a.modify(); a.set_actor_location(t.translation - unreal.Vector(0, 0, 6000), False, False)
    p.set_editor_property("missions", missions)
    return lab
# ---------------- Fenton Works
les.load_level("/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"); w = ues.get_editor_world(); A = acts()
for n in ("M10 Jack", "M10 Maddie"):
    a = A[n]; a.modify(); a.set_editor_property("gone_after_story_flag", "None")
A["M10 Jack"].set_editor_property("only_during_missions", ["M10"])
say("Fenton Works: M10 Jack and Maddie no longer count as 'gone' (they inherited the M2 parents-left flag); M10 Jack now M10 only")
jk = A["M10 Jack"]; mesh = jk.get_editor_property("mesh")
JACK = {"sk": mesh.get_skeletal_mesh_asset(), "scale": mesh.get_editor_property("relative_scale3d"), "rel": mesh.get_editor_property("relative_location"), "rot": mesh.get_editor_property("relative_rotation"),
        "idle": jk.get_editor_property("idle_animation"), "anim_class": mesh.get_editor_property("anim_class")}
r = next(a for a in eas.get_all_level_actors() if isinstance(a, unreal.DPHouseRoutine)); members = list(r.get_editor_property("members"))
car = A.get("Ask Dad About The Car")
for m in members:
    who = m.get_editor_property("who").get_actor_label()
    if "Jack" in who:
        m.set_editor_property("away_missions", ["M3", "M4", "M5", "M10"])
        f = list(m.get_editor_property("followers"))
        if car and car not in f: f.append(car)
        m.set_editor_property("followers", f)
        spots = list(m.get_editor_property("spots"))
        for i, s in enumerate(spots):
            if s.get_actor_label().endswith("lab"):
                for rr in (0, 80, 160, 240, 320):
                    done = False
                    for k in range(1 if rr == 0 else 8):
                        x, y = 9950 + rr * math.cos(k * math.pi / 4), -1680 + rr * math.sin(k * math.pi / 4)
                        h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, -200), unreal.Vector(x, y, -420), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
                        t = h.to_tuple() if h else None
                        if t and t[0] and abs(t[4].z + 316) < 25:
                            s.modify(); s.set_actor_location(unreal.Vector(x, y, t[4].z + 2), False, False); say("Fenton Works: Dad's lab spot moved down onto the lab floor at (%d, %d, %d)" % (x, y, t[4].z)); done = True; break
                    if done: break
        say("Fenton Works: routine Dad now home in M9, M11, M12 too (steps aside only in M3-M5 and M10); the car-keys talk follows him")
r.modify(); r.set_editor_property("members", members)
fi = A.get("M10 Fridge Invitation")
if fi:
    c = fi.get_components_by_class(unreal.DPInteractableComponent)[0]; c.set_editor_property("blocked_by_story_flag", "M10_Morning2")
    say("Fenton Works: the fridge-invitation look stops once the last morning starts (no double prompt with 'Read the invitation')")
if "M10 Portal" in A: eas.destroy_actor(A["M10 Portal"]); say("Fenton Works: removed my unused 'M10 Portal' talk point (its step was cut when Skulker escapes)")
say("Fenton Works saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))
# ---------------- Casper High
les.load_level("/Game/ThirdPerson/Maps/CasperHigh/Casper_High"); w = ues.get_editor_world(); A = acts()
hid = [hide_outside(A[n], ["M5"]) for n in ("M5 Speaker Stack 1", "M5 Speaker Stack 2", "M5 Speaker Stack 3", "M5 Punch Table", "M5 Punch Bowl") if n in A]
say("Casper High: shown only during the dance/concert (M5), out of sight otherwise:", hid)
if "M11 Tucker" in A: A["M11 Tucker"].modify(); A["M11 Tucker"].set_editor_property("walk_off_at_mission_end", True); say("Casper High: M11 Tucker walks off at the end instead of vanishing")
say("Casper High saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/CasperHigh/Casper_High"))
# ---------------- Nasty Burger
les.load_level("/Game/ThirdPerson/Maps/NastyBurger/NastyBurger"); w = ues.get_editor_world(); A = acts()
for n in ("M9 Sam", "M9 Tucker"):
    if n in A: A[n].modify(); A[n].set_editor_property("walk_off_at_mission_end", True)
say("Nasty Burger: M9 Sam and Tucker walk off when M9 ends instead of vanishing")
if "M9 Lunch Lady (stand-in)" in A: eas.destroy_actor(A["M9 Lunch Lady (stand-in)"]); say("Nasty Burger: removed my retired Lunch Lady stand-in wave (no step used it)")
say("Nasty Burger saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/NastyBurger/NastyBurger"))
# ---------------- open world
les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap"); w = ues.get_editor_world()
WP = unreal.WorldPartitionBlueprintLibrary
WP.load_actors([d.guid for d in WP.get_actor_descs() if str(d.label).startswith(("M8 ", "M10 ", "Family Car"))])
A = acts()
hid = [hide_outside(A[n], ["M8"]) for n in ("M8 Loudspeaker 1", "M8 Loudspeaker 2", "M8 Loudspeaker 3") if n in A]
say("Open world: park loudspeakers shown only during the park concert (M8):", hid)
van = A.get("M10 Stakeout Van (Jack)")
if van:
    i = next(k for k, o in enumerate(objs) if str(o.get_editor_property("target_tag")) == "M10_VanRide")
    van.modify(); van.set_editor_property("from_step", i); say("Open world: the yard's stakeout van and Dad appear from the van ride (step %d), not all day" % i)
fam = A.get("Family Car (drivable)")
if fam:
    fl = fam.get_actor_location(); fr = fam.get_actor_right_vector(); spot = unreal.Vector(fl.x + fr.x * 230, fl.y + fr.y * 230, fl.z)
    h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(spot.x, spot.y, spot.z + 300), unreal.Vector(spot.x, spot.y, spot.z - 600), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [fam], unreal.DrawDebugTrace.NONE, True)
    if h and h.to_tuple()[0]: spot.z = h.to_tuple()[4].z + 92
    hj = A.get("M10 Jack (by the van at the house)") or eas.spawn_actor_from_class(unreal.DPStoryNPC, spot, unreal.Rotator(0, 0, 0))
    hj.set_actor_label("M10 Jack (by the van at the house)"); hj.set_folder_path("Missions/M10"); hj.set_actor_location(spot, False, False)
    hj.set_actor_rotation(unreal.MathLibrary.find_look_at_rotation(spot, fl), False)
    hm = hj.get_editor_property("mesh"); hm.set_skeletal_mesh_asset(JACK["sk"]); hm.set_editor_property("relative_scale3d", JACK["scale"]); hm.set_editor_property("relative_location", JACK["rel"]); hm.set_editor_property("relative_rotation", JACK["rot"])
    if JACK["anim_class"]: hm.set_editor_property("anim_class", JACK["anim_class"])
    if JACK["idle"]: hj.set_editor_property("idle_animation", JACK["idle"])
    hj.set_editor_property("only_during_missions", ["M10"]); hj.set_editor_property("gone_after_story_flag", "M10_VanLeft")
    ic = hj.get_editor_property("interactable"); ic.set_editor_property("interact_tag", "NoTalk"); ic.set_editor_property("only_during_objective", True)
    say("Open world: Dad now stands by the family van at the house during M10 ('Dad is waiting by the van'), gone once the van leaves")
if "M10 Skulker (stand-in)" in A: eas.destroy_actor(A["M10 Skulker (stand-in)"]); say("Open world: removed my retired Skulker stand-in wave (no step used it)")
say("Open world saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
open(unreal.Paths.project_dir() + "Tools/Continuity/fixes_applied.txt", "w").write("\n".join(LOG) + "\n")
