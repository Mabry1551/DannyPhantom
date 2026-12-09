"""The Ember story in four missions: M5 The Concert (gym, no fight), M6 Something's Off (home, Jazz, bed),
M7 Game Day (football field), M8 Concert in the Park (loudspeakers, then the fight on the park stage).
Run with one of the three maps open; the mission data and dialogue are done on every run. Safe to run again."""
import sys, importlib, math, unreal
sys.path.insert(0, unreal.Paths.project_saved_dir() + "ClaudeBridge/lib")
import cine; importlib.reload(cine)
from cine import Scene, MESH_YAW
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
T = unreal.DPObjectiveType; C = unreal.DPCompanion
A1 = "/Game/Missions/Act1/"; CS = "/Game/Cinematics/Act1/"
SONG = eal.load_asset("/Game/Audio/SFX/E_berSong")

# ---------------------------------------------------------------- dialogue (all original lines)
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue")
before = dt.export_to_csv_string().splitlines()
def row(key, who, line): return '%s,"%s","None","%s","0.000000","None"' % (key, who, line)
NEW = [("M5_Concert", [("Ember", "Casper High! Let me hear who you came to see!"), ("Tucker", "She's amazing. Why is she so amazing?"), ("Sam", "I don't even like this kind of music. Turn it up."),
                       ("Danny", "Am I the only one whose ears hurt?"), ("Danny", "I'm going home. Call me when it's over.")]),
       ("M6_Jazz", [("Danny", "Jazz? You hate pop music. You wrote an essay about it."), ("Jazz", "Shh. This is the best part."), ("Danny", "Okay. That's new. And a little creepy.")]),
       ("M6_Morning", [("Danny", "Morning already? At least it's game day. Sam and Tucker have to be back to normal by now.")]),
       ("M7_Friends", [("Danny", "There you are. Anything on the PDA? I was thinking ghost hunt after the game."), ("Tucker", "Ghosts? Who cares about ghosts."),
                       ("Sam", "Ember's playing the park tomorrow. That's the only thing that matters."), ("Danny", "Sam, you made fun of her poster last week."), ("Sam", "I was wrong. Everyone was wrong.")]),
       ("M7_Ghost", [("Danny", "Uh, guys? Ghost. Right there. On the fifty yard line."), ("Danny", "Nobody's even looking. Fine. I'll do it myself.")]),
       ("M7_Refuse", [("Danny", "I just fought a ghost in front of the whole school and nobody blinked."), ("Tucker", "Did you say something? I was listening to Ember."),
                      ("Danny", "This isn't a crush on a singer. Something is wrong with everyone, and it started at that concert."), ("Danny", "The park. Tomorrow. That's where I find out.")]),
       ("M8_Arrive", [("Danny", "The whole town is here. And every one of them is chanting her name.")]),
       ("M8_Speakers", [("Danny", "Her voice is coming through those loudspeakers. No speakers, no spell.")]),
       ("M8_Shield", [("Ember", "You pulled the plug on my crowd. Fine. Now you're the show.")])]
have = {l.split(",")[0] for l in before}
add = [row("%s_%d" % (k, i + 1), who, line) for k, lines in NEW for i, (who, line) in enumerate(lines) if "%s_%d" % (k, i + 1) not in have]
if add:
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add))
    after = dt.export_to_csv_string().splitlines()
    if after[:len(before)] != before or len(after) != len(before) + len(add):
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
    print("dialogue rows added:", len(add), "saved:", eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))

# ---------------------------------------------------------------- missions
def obj(text, typ, tag="", count=1, start="", done="", wp="", cutscene=None, tp="", flags=(), delay=0.0, stop=()):
    o = unreal.DPObjective()
    for k, v in (("text", unreal.Text(text)), ("type", typ), ("target_tag", tag), ("count", count), ("dialogue_on_start", start), ("dialogue_on_complete", done), ("waypoint_tag", wp),
                 ("teleport_player_to", tp), ("set_story_flags", list(flags)), ("dialogue_delay", delay), ("stop_following", list(stop))):
        o.set_editor_property(k, v)
    if cutscene: o.set_editor_property("cutscene", eal.load_asset(cutscene) if eal.does_asset_exist(cutscene) else None)
    return o
P5, P6, P7, P8 = A1 + "DA_M5_EmbersConcert", A1 + "DA_M6_SomethingsOff", A1 + "DA_M7_GameDay", A1 + "DA_M8_ConcertInThePark"
for p in (P8, P6, P7):          # made from the old M5 so M8 keeps its rewards
    if not eal.does_asset_exist(p): print("made", p, bool(eal.duplicate_asset(P5, p)))
m5, m6, m7, m8 = (eal.load_asset(p) for p in (P5, P6, P7, P8))
for m, mid, title, nxt in ((m5, "M5", "Ember's Concert", m6), (m6, "M6", "Something's Off", m7), (m7, "M7", "Game Day", m8)):
    m.set_editor_property("mission_id", mid); m.set_editor_property("title", unreal.Text(title)); m.set_editor_property("next_mission", nxt)
    m.set_editor_property("dialogue_on_complete", "None"); m.set_editor_property("reward_companions", []); m.set_editor_property("reward_story_flags", []); m.set_editor_property("zone_changes", {})
m8.set_editor_property("mission_id", "M8"); m8.set_editor_property("title", unreal.Text("Concert in the Park"))
m5.set_editor_property("objectives", [
    obj("Go to the Casper High gym", T.REACH_AREA, "M5_Gym", done="M5_Gym", wp="WP_ToCasperHigh", stop=(C.SAM, C.TUCKER)),
    obj("", T.CUTSCENE, "M5_Concert", start="M5_Concert", cutscene=CS + "LS_M5_Concert", tp="M5_ConcertEnd"),
    obj("Leave the concert and catch the bus home", T.INTERACT, "BusStop"),
    obj("Head home to Fenton Works", T.REACH_MAP, "FentonWorks", wp="WP_ToFentonWorks")])
m6.set_editor_property("objectives", [
    obj("Check on Jazz in her room upstairs", T.REACH_AREA, "M6_Jazz", done="M6_Jazz"),
    obj("Go to bed", T.INTERACT, "M6_Bed"),
    obj("", T.CUTSCENE, "M6_Sleep", start="M6_Morning", cutscene=CS + "LS_M6_Sleep", tp="M6_Morning", delay=6.2),
    obj("Go to the football game at Casper High", T.REACH_MAP, "Casper_High", wp="WP_ToSchool")])
m7.set_editor_property("objectives", [
    obj("Find Sam and Tucker at the football field", T.REACH_AREA, "M7_Field"),
    obj("Talk to Sam and Tucker", T.INTERACT, "M7_Friends", done="M7_Friends"),
    obj("Deal with the ghost on the field", T.DEFEAT_GHOSTS, "M7_Ghost", count=0, start="M7_Ghost"),
    obj("Try Sam and Tucker one more time", T.INTERACT, "M7_Friends2", done="M7_Refuse"),
    obj("Catch the bus to the park", T.INTERACT, "BusStop"),
    obj("Ride into town", T.REACH_MAP, "OpenWorldMap")])
m8.set_editor_property("objectives", [
    obj("Go to Ember's concert in the park", T.REACH_AREA, "M8_Park", done="M8_Arrive", wp="WP_Park"),
    obj("", T.PLAY_DIALOGUE, "M5_Ember"),
    obj("Destroy the three loudspeakers", T.CUSTOM, "M8_Speaker", count=3, start="M8_Speakers", done="M5_Fight2", flags=("M8_CrowdFree",)),
    obj("Break Ember's shield", T.CUSTOM, "M8_EmberPhase1", start="M8_Shield"),
    obj("Finish Ember", T.CUSTOM, "M8_EmberPhase3", start="M5_Fight3"),
    obj("Capture Ember with the thermos", T.INTERACT, "M8_EmberCapture", done="M5_Win"),
    obj("Check on Sam and Tucker", T.INTERACT, "M8_Friends", done="M5_Name")])
bp = eal.load_asset("/Game/Bosses/Ember/BP_EmberBoss")
unreal.get_default_object(bp.generated_class()).set_editor_property("perform_sound", None)      # the song comes out of the loudspeakers (ember_sound.py)
print("Ember's own song off:", unreal.DPBlueprintGraphTools.compile_with_report(bp)[:60], eal.save_asset("/Game/Bosses/Ember/BP_EmberBoss", only_if_is_dirty=False), unreal.get_default_object(eal.load_asset("/Game/Bosses/Ember/BP_EmberBoss").generated_class()).get_editor_property("perform_sound"))

def spawn(cls, label, loc, yaw=0.0, folder="Missions"):
    a = acts.get(label) or eas.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(0, 0, yaw))
    a.set_actor_label(label); a.set_actor_location(unreal.Vector(*loc), False, False); a.set_actor_rotation(unreal.Rotator(0, 0, yaw), False); a.set_folder_path(folder); acts[label] = a
    return a
def trigger(label, tag, loc, ext, folder):
    t = spawn(unreal.DPObjectiveTrigger, label, loc, folder=folder); t.set_editor_property("objective_tag", tag); t.get_editor_property("box").set_box_extent(unreal.Vector(*ext)); return t
def talk(label, tag, loc, prompt, missions, folder, radius=260.0):
    p = spawn(unreal.DPInteractPoint, label, loc, folder=folder); p.set_editor_property("only_during_missions", missions)
    i = p.get_components_by_class(unreal.DPInteractableComponent)[0]
    i.set_editor_property("interact_tag", tag); i.set_editor_property("prompt_text", unreal.Text(prompt)); i.set_editor_property("interact_radius", radius); i.set_editor_property("only_during_objective", True)
    return p
def point(label, tag, loc, yaw, folder):
    t = spawn(unreal.TargetPoint, label, loc, yaw, folder); t.tags = [tag]; return t
SAM = ("/Game/Characters/Sam/Basic/SamManson", "/Game/Characters/Sam/Basic/Animations/Neutral_Idle", -84.31)
TUCK = ("/Game/Characters/Tucker/TuckerFoley/TuckerFoley1", "/Game/Characters/Tucker/TuckerFoley/Animations/Texting_While_Standing", -82.69)
def friend(label, who, loc, yaw, missions, folder):
    a = spawn(unreal.DPStoryNPC, label, loc, yaw, folder)
    m = a.get_editor_property("mesh"); m.set_skeletal_mesh_asset(eal.load_asset(who[0])); m.set_editor_property("relative_scale3d", unreal.Vector(0.012, 0.012, 0.012)); m.set_editor_property("relative_location", unreal.Vector(0, 0, who[2]))
    a.set_editor_property("idle_animation", eal.load_asset(who[1])); a.set_editor_property("only_during_missions", missions)
    i = a.get_editor_property("interactable"); i.set_editor_property("interact_tag", "NoTalk"); i.set_editor_property("only_during_objective", True)
    return a
N = importlib.reload(sys.modules["make_npcs"]) if "make_npcs" in sys.modules else importlib.import_module("make_npcs")
WALK = unreal.load_object(None, "/Engine/Tutorial/SubEditors/TutorialAssets/Character/Tutorial_Walk_Fwd.Tutorial_Walk_Fwd")
IDLE = unreal.load_object(None, "/Engine/Tutorial/SubEditors/TutorialAssets/Character/Tutorial_Idle.Tutorial_Idle")
def crowd(label, a_pt, b_pt, count, classes, missions, face, folder, flee_flag="None", flee_tag="None"):
    a = spawn(unreal.DPCitizenPath, label, a_pt, folder=folder)
    sp = a.get_editor_property("spline"); sp.clear_spline_points(False)
    for p in (a_pt, b_pt): sp.add_spline_point(unreal.Vector(*p), unreal.SplineCoordinateSpace.WORLD, False)
    sp.update_spline()
    for k, v in (("citizen_count", count), ("citizen_classes", classes), ("walk_animation", WALK), ("idle_animation", IDLE), ("keep_right", 0.0), ("stand_still", True), ("stay_during_cutscenes", True),
                 ("face_tag", face), ("show_only_during_missions", missions), ("flee_on_story_flag", flee_flag), ("flee_to_tag", flee_tag), ("active_distance", 9000.0)):
        a.set_editor_property(k, v)
    return a

# ================================================================ Casper High
if w.get_name() == "Casper_High":
    FZ = -174.45; F5, F7 = "Missions/M5", "Missions/M7"
    for a in eas.get_all_level_actors():
        if isinstance(a, unreal.DPCitizenPath):
            f = str(a.get_folder_path())
            if f == "School/Students": a.modify(); a.set_editor_property("hide_during_missions", ["M5", "M7"])
            if f == "School/Students/Concert": a.modify(); a.set_editor_property("stay_during_cutscenes", True); a.set_editor_property("flee_on_story_flag", "None")
    # M5: the concert scene. Lines: Ember 0-4.2, Tucker 4.2-7.8, Sam 7.8-12.1, Danny 12.1-15.6, Danny 15.6-19.4
    TT = 20.4; S = Scene("LS_M5_Concert", TT)
    D0, D1 = (3200.0, 1290.0), (3200.0, 760.0); dz = FZ + 7.0; head = FZ + 150.0
    d = S.person("Danny", "/Game/Characters/danny/DannyFenton/DannyFenton1", 0.7212)
    S.transform(d, [(0.0, *D0, dz, 90 + MESH_YAW, 0), (16.2, *D0, dz, 90 + MESH_YAW, 0), (17.0, *D0, dz, -90 + MESH_YAW, 0), (TT, *D1, dz, -90 + MESH_YAW, 0)], scale=0.7212)
    FA = "/Game/Characters/danny/DannyFenton/Animations/"
    S.anim(d, FA + "Breathing_Idle", 0.0, 17.0); S.anim(d, FA + "Walking", 17.0, TT)
    stage = acts["M5 Ember"].get_actor_location()
    S.cuts([S.shot("Cam 1 Stage", (3200.0, 720.0, FZ + 290.0), (stage.x, stage.y, stage.z + 60.0), 0.0, 4.2, 24.0, pos2=(3200.0, 900.0, FZ + 280.0)),
            S.shot("Cam 2 Tucker", (3310.0, 1420.0, head), (3450.0, 1150.0, head - 8.0), 4.2, 7.8, 45.0),
            S.shot("Cam 3 Sam", (3090.0, 1420.0, head), (2950.0, 1150.0, head - 8.0), 7.8, 12.1, 45.0),
            S.shot("Cam 4 Danny", (3200.0, 1560.0, head + 5.0), (D0[0], D0[1], head - 12.0), 12.1, 16.2, 45.0),
            S.shot("Cam 5 Leaves", (2760.0, 1640.0, FZ + 210.0), (3200.0, 1000.0, FZ + 100.0), 16.2, TT, 28.0)])
    S.save()
    point("M5 Concert End", "M5_ConcertEnd", (3200.0, 850.0, -82.0), -90.0, F5)
    # M7: the football field
    trigger("M7 Field", "M7_Field", (6100.0, 300.0, FZ + 150.0), (320, 520, 150), F7)
    friend("M7 Sam", SAM, (6350.0, 160.0, -82.0), 0.0, ["M7"], F7); friend("M7 Tucker", TUCK, (6350.0, 440.0, -82.0), 0.0, ["M7"], F7)
    talk("M7 Talk Friends", "M7_Friends", (6350.0, 300.0, FZ + 100.0), "Talk to Sam and Tucker", ["M7"], F7)
    talk("M7 Talk Friends Again", "M7_Friends2", (6350.0, 300.0, FZ + 100.0), "Try Sam and Tucker again", ["M7"], F7)
    wv = spawn(unreal.DPGhostWave, "M7 Ghost", (8200.0, 1000.0, FZ + 200.0), folder=F7)
    wv.set_editor_property("wave_tag", "M7_Ghost"); wv.set_editor_property("ghost_count", 1); wv.set_editor_property("outdoor_skirmish", True)
    wv.set_editor_property("ghost_class", eal.load_blueprint_class("/Game/AI/Evil/GenericGhost/BP_GenericGhost")); wv.get_editor_property("area").set_box_extent(unreal.Vector(300, 300, 10))
    point("M7 Field Centre (crowd faces this)", "M7_FieldCentre", (8200.0, 2000.0, FZ + 100.0), 0.0, F7)
    for i in range(4):          # students on the bleacher steps, staring at the field
        x = -1000.0 + 100.0 * (66.0 - 1.6 * i - 0.8); z = FZ + (i + 1) * 60.0 - 20.0
        crowd("Game Crowd Row %d" % (i + 1), (x, 800.0, z), (x, 3800.0, z), 6, N.STUDENTS, ["M7"], "M7_FieldCentre", "School/Students/Game")
    print("Casper High: concert scene, field mission pieces, 24 students on the bleachers")
    print("saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/CasperHigh/Casper_High"))

# ================================================================ Fenton Works
elif w.get_name() == "FentonWorks":
    UP_Z = 359.0; F6 = "Missions/M6"
    def top(x, y, z0, z1):
        h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, z0), unreal.Vector(x, y, z1), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)
        return h.to_tuple()[4].z if h else None
    def floor_spot(cx, cy, offsets):
        for dx, dy in offsets:
            f = top(cx + dx, cy + dy, UP_Z + 200, UP_Z - 30)
            if f is not None and abs(f - UP_Z) < 15: return (cx + dx, cy + dy)
        raise RuntimeError("no floor near (%.0f, %.0f)" % (cx, cy))
    ring = [(dx, dy) for r in (230, 300, 380) for dx, dy in ((-r, 0), (0, -r), (r, 0), (0, r), (-r, -r), (r, -r), (-r, r), (r, r))]
    # Jazz, by her bed with Ember on
    JB = (8712.0, 187.0); js = floor_spot(*JB, ring)
    jz = next(a for l, a in acts.items() if l.startswith("M3 Jazz") and a.get_class().get_name().startswith("BP_Jazz"))
    pl = spawn(unreal.DPMissionPlacement, "M6 Jazz Spot (her room, music on)", (js[0], js[1], UP_Z + 91.0), cine.look((*js, 0), (*JB, 0))[0], F6)
    pl.set_editor_property("target", jz); pl.set_editor_property("missions", ["M6"]); pl.set_editor_property("sound", None)      # her speaker plays it (ember_sound.py)
    trigger("M6 Jazz Room", "M6_Jazz", (js[0], js[1], UP_Z + 130.0), (330, 330, 150), F6)
    # Danny's bed
    cells = [(x, y, top(x, y, UP_Z + 200, UP_Z - 30)) for x in range(7650, 8401, 25) for y in range(1200, 1651, 25)]
    bed = [(x, y, z) for x, y, z in cells if z is not None and 85 <= z - UP_Z <= 112]
    bx0, bx1 = min(c[0] for c in bed), max(c[0] for c in bed); by0, by1 = min(c[1] for c in bed), max(c[1] for c in bed)
    BED = ((bx0 + bx1) / 2.0, (by0 + by1) / 2.0); BED_Z = sum(c[2] for c in bed) / len(bed)
    talk("M6 Bed", "M6_Bed", (BED[0], BED[1], BED_Z + 40.0), "Go to bed", ["M6"], F6, radius=300.0)
    ms = floor_spot(*BED, ring)
    point("M6 Morning (beside the bed)", "M6_Morning", (ms[0], ms[1], UP_Z + 92.0), cine.look((*BED, 0), (*ms, 0))[0], F6)
    # the sleep scene: lying in bed, fade out, fade in on the morning
    TS = 9.5; S = Scene("LS_M6_Sleep", TS)
    along_y = (by1 - by0) >= (bx1 - bx0); yaw_lie = (90.0 if along_y else 0.0) - 130.6
    c, s = math.cos(math.radians(yaw_lie)), math.sin(math.radians(yaw_lie)); off = (-19.0 * c - 12.6 * s, -19.0 * s + 12.6 * c)
    LIE = (BED[0] - off[0], BED[1] - off[1]); bed_target = (BED[0], BED[1], BED_Z + 15.0)
    def cam_spot(offsets, height):
        for dx, dy in offsets:
            cand = (BED[0] + dx, BED[1] + dy, UP_Z + height); f = top(cand[0], cand[1], UP_Z + 200, UP_Z - 30)
            if f is not None and abs(f - UP_Z) < 15 and cine.blocked(cand, bed_target) is None: return cand
        raise RuntimeError("no clear camera spot in the bedroom")
    wide = cam_spot(((380, -420), (420, -250), (300, -520), (450, 0), (-380, -420), (-420, -250), (0, -560), (520, 150), (-520, -80)), 175.0)
    close = cam_spot(((230, -60), (250, 80), (220, -200), (-230, -60), (-250, 80), (0, -330)), 150.0)
    d = S.person("Danny", "/Game/Characters/danny/DannyFenton/DannyFenton1", 0.7212)
    S.transform(d, [(0.0, *LIE, BED_Z, yaw_lie, 0), (TS, *LIE, BED_Z, yaw_lie, 0)], scale=0.7212)
    S.anim(d, "/Game/Characters/danny/DannyFenton/Animations/Dying", 0.0, TS, start_at=4.3)
    S.cuts([S.shot("Cam 1 Night", wide, bed_target, 0.0, 4.6, 24.0), S.shot("Cam 2 Morning", close, bed_target, 4.6, TS, 32.0)])
    S.fade([(0.0, 0.0), (2.4, 0.0), (3.6, 1.0), (5.4, 1.0), (6.6, 0.0), (TS, 0.0)])
    S.save()
    fd = acts["Front Door (to the town)"]
    if "WP_ToSchool" not in [str(t) for t in fd.tags]: fd.modify(); fd.tags = list(fd.tags) + ["WP_ToSchool"]
    print("Fenton Works: Jazz spot at (%.0f, %.0f), bed at (%.0f, %.0f), morning spot (%.0f, %.0f)" % (*js, *BED, *ms))
    print("saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))

# ================================================================ the open world: the park
elif w.get_name() == "OpenWorldMap":
    PX, G = -39500.0, 0.0; F8, FP = "Missions/M8", "Park"
    for a in list(eas.get_all_level_actors()):
        if str(a.get_folder_path()).startswith(FP): eas.destroy_actor(a)
    acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
    def box(label, x0, x1, y0, y1, z0, z1, mat, shape="Cube"):
        a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector((x0 + x1) / 2, (y0 + y1) / 2, G + (z0 + z1) / 2), unreal.Rotator(0, 0, 0))
        c = a.static_mesh_component; c.set_static_mesh(eal.load_asset("/Engine/BasicShapes/" + shape)); c.set_material(0, eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + mat))
        a.set_actor_scale3d(unreal.Vector(abs(x1 - x0) / 100.0, abs(y1 - y0) / 100.0, abs(z1 - z0) / 100.0)); a.set_actor_label(label); a.set_folder_path(FP); return a
    SY0, SY1, SH = -45600.0, -44800.0, 170.0          # the stage: front edge at y -44800, facing the houses
    box("Park Stage", PX - 800, PX + 800, SY0, SY1, 0, SH, "GymWood"); box("Park Stage Back Wall", PX - 800, PX + 800, SY0 - 40, SY0, 0, 820, "Curtain")
    for sx in (-800, 760): box("Park Stage Side", PX + sx, PX + sx + 40, SY0, SY1, SH, 780, "Trim")
    box("Park Stage Roof", PX - 860, PX + 860, SY0 - 60, SY1 + 120, 780, 820, "Trim")
    for sx in (-700, 700): box("Park Stage Steps", PX + sx - 100, PX + sx + 100, SY1, SY1 + 160, 0, 85, "Concrete")
    box("Park Plaza", PX - 1500, PX + 1500, SY1, -42700, -2, 3, "Concrete")
    import random; rnd = random.Random(8)
    for i in range(16):          # trees round the edge
        ang = i / 16.0 * 2 * math.pi; tx, ty = PX + math.cos(ang) * 3100 + rnd.uniform(-150, 150), -43500 + math.sin(ang) * 2600 + rnd.uniform(-150, 150)
        if abs(tx - PX) < 1100 and ty < -44500: continue
        h = rnd.uniform(380, 520)
        box("Park Tree Trunk", tx - 30, tx + 30, ty - 30, ty + 30, 0, h, "Bark", "Cylinder"); box("Park Tree Top", tx - 230, tx + 230, ty - 230, ty + 230, h - 80, h + 360, "Leaves", "Sphere")
    for bx, by in ((-1750, -43800), (1750, -43800), (-1750, -42900), (1750, -42900), (-700, -41500), (700, -41500)):
        box("Park Bench", PX + bx - 90, PX + bx + 90, by - 25, by + 25, 35, 45, "Desk"); box("Park Bench Legs", PX + bx - 80, PX + bx + 80, by - 20, by + 20, 0, 35, "Metal")
    for lx, ly in ((-1550, -44700), (1550, -44700), (-1550, -42750), (1550, -42750)):
        box("Park Lamp Post", PX + lx - 8, PX + lx + 8, ly - 8, ly + 8, 0, 420, "Metal", "Cylinder"); box("Park Lamp", PX + lx - 30, PX + lx + 30, ly - 30, ly + 30, 400, 460, "White", "Sphere")
    # the mission
    point("M8 Stage (crowd faces this)", "M8_Stage", (PX, -45200.0, G + SH + 100.0), 90.0, F8)
    point("M8 Crowd Exit", "M8_CrowdExit", (PX, -39800.0, G + 90.0), 0.0, F8)
    point("WP Park", "WP_Park", (PX, -42300.0, G + 150.0), 0.0, F8)
    trigger("M8 Park", "M8_Park", (PX, -42300.0, G + 200.0), (1700, 450, 350), F8)
    em = spawn(eal.load_blueprint_class("/Game/Bosses/Ember/BP_EmberBoss"), "M8 Ember", (PX, -45150.0, G + SH + 92.0), 90.0, F8)
    for k, v in (("mission_id", "M8"), ("shield_phase_tag", "M8_EmberPhase1"), ("speaker_tag", "M8_NoSpeakerPhase"), ("exposed_phase_tag", "M8_EmberPhase3"), ("capture_tag", "M8_EmberCapture"), ("song_distance", 9000.0)):
        em.set_editor_property(k, v)
    spk = eal.load_blueprint_class("/Game/Bosses/Ember/BP_SpeakerStack")
    for i, (sx, sy) in enumerate(((-1900, -44500), (1900, -44500), (0, -41900)), 1):
        s = spawn(spk, "M8 Loudspeaker %d" % i, (PX + sx, sy, G + 120.0), 0.0, F8); s.set_editor_property("report_tag", "M8_Speaker"); s.set_editor_property("glow", True)
    both = list(N.STUDENTS) + list(N.CITIZENS)
    for i, y in enumerate((-44350.0, -44050.0, -43750.0, -43450.0, -43150.0)):
        crowd("Park Crowd Row %d" % (i + 1), (PX - 1150.0 + i * 40, y, G + 20.0), (PX + 1150.0 - i * 40, y, G + 20.0), 9, both, ["M8"], "M8_Stage", F8 + "/Crowd", "M8_CrowdFree", "M8_CrowdExit")
    friend("M8 Sam", SAM, (PX - 160.0, -44600.0, G + 92.0), 180.0, ["M8"], F8); friend("M8 Tucker", TUCK, (PX + 160.0, -44600.0, G + 92.0), 180.0, ["M8"], F8)
    talk("M8 Friends", "M8_Friends", (PX, -44600.0, G + 100.0), "Check on Sam and Tucker", ["M8"], F8, radius=300.0)
    bs = acts["Bus Stop (to Casper High)"]
    for t in ("WP_ToCasperHigh", "WP_ToSchool"):
        if t not in [str(x) for x in bs.tags]: bs.modify(); bs.tags = list(bs.tags) + [t]
    print("open world: park at x %.0f, stage front y %.0f; Ember on stage; 3 loudspeakers; 45 in the crowd" % (PX, SY1))
    print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
else:
    print("(no level work for map %s)" % w.get_name())

for p in (P5, P6, P7, P8): print("mission saved:", p.split("/")[-1], eal.save_asset(p, only_if_is_dirty=False))
for m in (m5, m6, m7, m8):
    print(m.get_editor_property("mission_id"), "|", m.get_editor_property("title"), "| next:", m.get_editor_property("next_mission").get_name() if m.get_editor_property("next_mission") else None, "| rewards:", [str(x) for x in m.get_editor_property("reward_story_flags")])
    for n, o in enumerate(m.get_editor_property("objectives")):
        g = o.get_editor_property; cs = g("cutscene")
        print("   ", n, "|", g("text"), "|", str(g("type")).split(".")[-1].split(":")[0], "|", g("target_tag"), "| start:", g("dialogue_on_start"), "| done:", g("dialogue_on_complete"), "| scene:", (str(cs).split("/")[-1][:22] if cs else ""))
