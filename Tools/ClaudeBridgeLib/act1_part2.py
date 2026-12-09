"""First attempt at the rest of Act 1, after Ember: M9 (Nasty Burger), M10 (ambush in town), M11 (Casper High gym),
M12 (the mansion). Bosses are stand-ins: the generic ghost made bigger and tougher, except M12 which uses the
BP_Plasmius already placed in the mansion. All dialogue is original.
Run once on each of: NastyBurger, OpenWorldMap, Casper_High, VladsMansion (the mission data is set on every run).
Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
T = unreal.DPObjectiveType
A1 = "/Game/Missions/Act1/"

NEW = [
 ("M9_Start", [("Tucker", "I'm starving. Nasty Burger, now. My treat, as long as you two pay."), ("Sam", "Fine, but I want to see what they did with the new menu."), ("Danny", "What new menu?")]),
 ("M9_Menu", [("Sam", "I talked the manager into a greener menu. No more mystery meat."), ("Tucker", "You did WHAT? That mystery was the best part!"), ("Danny", "Uh, guys? Why is the ketchup floating?"),
              ("Lunch Lady", "Somebody changed the menu. The menu has been the same for fifty years!")]),
 ("M9_Attack", [("Danny", "Everybody out! I'll handle the flying food.")]),
 ("M9_Boss", [("Lunch Lady", "You should not have touched my kitchen, dear. Now eat your greens!"), ("Danny", "She's a lot tougher than the others. Wear her down first, then the thermos.")]),
 ("M9_End", [("Tucker", "So a ghost agrees with me about the menu. I feel seen."), ("Sam", "She tried to bury us in meat, Tucker."), ("Danny", "Next time, maybe ask the kitchen ghost before changing lunch.")]),
 ("M10_Start", [("Danny", "I should get home before Mom starts asking where I've been.")]),
 ("M10_Ambush", [("Skulker", "A ghost boy who is half human. There is nothing like you in my collection."), ("Danny", "Collection? I'm not a trophy!"), ("Skulker", "Not yet. Run if you like. I enjoy the chase.")]),
 ("M10_After", [("Danny", "He was hunting me. Not the town, not the school. Me."), ("Danny", "Something tells me that suit of his has spare parts.")]),
 ("M10_Home", [("Danny", "Home. If that hunter comes back, I need to be faster than I was today.")]),
 ("M11_Start", [("Tucker", "Danny, it's Tucker. Get to school. The computer lab just locked itself and the projectors are chasing people."), ("Danny", "On a weekend? I'm on my way.")]),
 ("M11_Plan", [("Tucker", "It's a ghost living in the machines. He keeps shouting his own name over the speakers."), ("Tucker", "He hauled three computers into the gym and he's drawing power through them. Break those and he has to come out."), ("Danny", "Smash the school's computers. Finally, homework I understand.")]),
 ("M11_Appear", [("Technus", "Who dares unplug me? I am the master of every machine in this building!"), ("Danny", "You just told me who you are and what you control. Thanks for the briefing.")]),
 ("M11_End", [("Tucker", "I traced his signal while you fought. I can lock him out of the school network for good."), ("Danny", "You'd have been in real trouble in there without me, though."), ("Tucker", "And you'd still be looking for the power button. Call it even.")]),
 ("M12_Start", [("Danny", "Mom and Dad want the whole family at some college reunion. An old friend of Dad's is hosting, in a mansion at the edge of town."), ("Danny", "A quiet evening with no ghosts. I could use one.")]),
 ("M12_Reveal", [("Vlad", "Jack's boy. I have been looking forward to this, more than you know."), ("Danny", "You're... like me. Half ghost."), ("Vlad", "Twenty years longer than you, Daniel. Let me show you what that practice is worth.")]),
 ("M12_End", [("Vlad", "Promising. Clumsy, but promising. The thermos cannot hold me for long, and we both know it."), ("Danny", "Then stay away from my family."), ("Vlad", "We will speak again, when you are tired of losing.")]),
 ("M12_Out", [("Danny", "Twenty years of practice. I've had a few weeks."), ("Danny", "I need to get stronger. A lot stronger.")]),
]
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue")
before = dt.export_to_csv_string().splitlines()
def row(key, who, line): return '%s,"%s","None","%s","0.000000","None"' % (key, who, line)
have = {l.split(",")[0] for l in before}
add = [row("%s_%d" % (k, i + 1), who, line) for k, lines in NEW for i, (who, line) in enumerate(lines) if "%s_%d" % (k, i + 1) not in have]
if add:
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add))
    after = dt.export_to_csv_string().splitlines()
    if after[:len(before)] != before or len(after) != len(before) + len(add):
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
    print("dialogue rows added:", len(add), "saved:", eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))

def obj(text, typ, tag="", count=1, start="", done="", wp="", tip=""):
    o = unreal.DPObjective()
    for k, v in (("text", unreal.Text(text)), ("type", typ), ("target_tag", tag), ("count", count), ("dialogue_on_start", start), ("dialogue_on_complete", done), ("waypoint_tag", wp), ("tip_on_complete", unreal.Text(tip))):
        o.set_editor_property(k, v)
    return o
P = {n: A1 + f for n, f in (("M8", "DA_M8_ConcertInThePark"), ("M9", "DA_M9_LunchIsServed"), ("M10", "DA_M10_TheHunter"), ("M11", "DA_M11_GhostInTheMachine"), ("M12", "DA_M12_TheReunion"))}
for n in ("M9", "M10", "M11", "M12"):
    if not eal.does_asset_exist(P[n]): print("made", P[n], bool(eal.duplicate_asset(A1 + "DA_M6_SomethingsOff", P[n])))
M = {n: eal.load_asset(p) for n, p in P.items()}
PLAN = {
 "M9": ("Lunch Is Served", "M10", [
    obj("Meet Sam and Tucker at the Nasty Burger", T.REACH_MAP, "NastyBurger", start="M9_Start", wp="WP_ToNastyBurger"),
    obj("Sit down with Sam and Tucker", T.INTERACT, "M9_Friends", done="M9_Menu"),
    obj("Fight off the haunted food", T.DEFEAT_GHOSTS, "M9_Minions", count=3, start="M9_Attack"),
    obj("Stop the Lunch Lady", T.DEFEAT_GHOSTS, "M9_Boss", start="M9_Boss", tip="Named ghosts are too strong for the thermos at first. Wear them down until they are nearly beaten, then capture them."),
    obj("Check on Sam and Tucker", T.INTERACT, "M9_After", done="M9_End")]),
 "M10": ("The Hunter", "M11", [
    obj("Head outside", T.REACH_MAP, "OpenWorldMap", start="M10_Start"),
    obj("Start walking home", T.REACH_AREA, "M10_Ambush"),
    obj("Fight off the hunter", T.DEFEAT_GHOSTS, "M10_Boss", start="M10_Ambush", done="M10_After"),
    obj("Get home to Fenton Works", T.REACH_MAP, "FentonWorks", done="M10_Home", wp="WP_ToFentonWorks")]),
 "M11": ("Ghost in the Machine", "M12", [
    obj("Take the bus to Casper High", T.REACH_MAP, "Casper_High", start="M11_Start", wp="WP_ToCasperHigh"),
    obj("Find Tucker by the gym", T.INTERACT, "M11_Tucker", done="M11_Plan"),
    obj("Smash the three haunted computers in the gym", T.CUSTOM, "M11_Terminal", count=3, done="M11_Appear"),
    obj("Defeat Technus", T.DEFEAT_GHOSTS, "M11_Boss"),
    obj("Check in with Tucker", T.INTERACT, "M11_Tucker2", done="M11_End")]),
 "M12": ("The Reunion", None, [
    obj("Travel to the mansion at the edge of town", T.REACH_MAP, "VladsMansion", start="M12_Start", wp="WP_ToVladsMansion"),
    obj("Stand up to Vlad Plasmius", T.DEFEAT_GHOSTS, "M12_Vlad", start="M12_Reveal", done="M12_End"),
    obj("Get out of the mansion", T.REACH_MAP, "OpenWorldMap", done="M12_Out")]),
}
M["M8"].set_editor_property("next_mission", M["M9"]); eal.save_asset(P["M8"], only_if_is_dirty=False)
for n, (title, nxt, objs) in PLAN.items():
    m = M[n]
    for k, v in (("mission_id", n), ("title", unreal.Text(title)), ("next_mission", M[nxt] if nxt else None), ("objectives", objs), ("dialogue_on_complete", "None"), ("reward_companions", []), ("reward_story_flags", []), ("reward_powers", []), ("zone_changes", {})):
        m.set_editor_property(k, v)
    if not nxt: m.modify(); m.set_editor_property("next_mission", None)      # the copy came with a next mission; the act ends here
    assert (m.get_editor_property("next_mission") is None) == (nxt is None), "next mission did not take on " + n
    print(n, title, "steps:", len(objs), "next:", nxt, "saved:", eal.save_asset(P[n], only_if_is_dirty=False))

# ================================================================ level pieces
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
GHOST = eal.load_blueprint_class("/Game/AI/Evil/GenericGhost/BP_GenericGhost")
SAM = ("/Game/Characters/Sam/Basic/SamManson", "/Game/Characters/Sam/Basic/Animations/Neutral_Idle", -84.31)
TUCK = ("/Game/Characters/Tucker/TuckerFoley/TuckerFoley1", "/Game/Characters/Tucker/TuckerFoley/Animations/Texting_While_Standing", -82.69)
def spawn(cls, label, loc, yaw=0.0, folder="Missions"):
    a = acts.get(label) or eas.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(0, 0, yaw))
    a.set_actor_label(label); a.set_actor_location(unreal.Vector(*loc), False, False); a.set_actor_rotation(unreal.Rotator(0, 0, yaw), False); a.set_folder_path(folder); acts[label] = a
    return a
def trigger(label, tag, loc, ext, folder):
    t = spawn(unreal.DPObjectiveTrigger, label, loc, folder=folder); t.set_editor_property("objective_tag", tag); t.get_editor_property("box").set_box_extent(unreal.Vector(*ext)); return t
def talk(label, tag, loc, prompt, missions, folder, radius=280.0):
    p = spawn(unreal.DPInteractPoint, label, loc, folder=folder); p.set_editor_property("only_during_missions", missions)
    i = p.get_components_by_class(unreal.DPInteractableComponent)[0]
    i.set_editor_property("interact_tag", tag); i.set_editor_property("prompt_text", unreal.Text(prompt)); i.set_editor_property("interact_radius", radius); i.set_editor_property("only_during_objective", True)
    return p
def friend(label, who, loc, yaw, missions, folder):
    a = spawn(unreal.DPStoryNPC, label, loc, yaw, folder)
    m = a.get_editor_property("mesh"); m.set_skeletal_mesh_asset(eal.load_asset(who[0])); m.set_editor_property("relative_scale3d", unreal.Vector(0.012, 0.012, 0.012)); m.set_editor_property("relative_location", unreal.Vector(0, 0, who[2]))
    a.set_editor_property("idle_animation", eal.load_asset(who[1])); a.set_editor_property("only_during_missions", missions)
    i = a.get_editor_property("interactable"); i.set_editor_property("interact_tag", "NoTalk"); i.set_editor_property("only_during_objective", True)
    return a
def wave(label, tag, loc, ext, folder, count=1, boss=False, health=1.0, scale=1.0, indoor=False, outdoor=False, leash=0.0, cls=None):
    v = spawn(unreal.DPGhostWave, label, loc, folder=folder)
    for k, val in (("wave_tag", tag), ("ghost_class", cls or GHOST), ("ghost_count", count), ("indoor_flight", indoor), ("outdoor_skirmish", outdoor), ("leash_radius", leash), ("boss", boss), ("health_scale", health), ("ghost_scale", scale)):
        v.set_editor_property(k, val)
    v.get_editor_property("area").set_box_extent(unreal.Vector(*ext)); return v
MAT = lambda n: eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + n)
def piece(label, centre, size, mat, folder, shape="Cube", shadow=True, yaw=0.0):
    a = spawn(unreal.StaticMeshActor, label, centre, yaw, folder)
    c = a.static_mesh_component; c.set_static_mesh(eal.load_asset("/Engine/BasicShapes/" + shape)); c.set_material(0, MAT(mat)); c.set_editor_property("cast_shadow", shadow)
    a.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0)); return a
name = w.get_name()

if name == "NastyBurger":
    FZ = -174.0; B = "NastyBurger/Blockout"; F = "Missions/M9"
    # shell: walls just outside the low ones already here, and a ceiling the camera stays under
    for label, c, s in (("NB Wall North", (950, 2330, FZ + 210), (4100, 40, 420)), ("NB Wall South", (950, -2480, FZ + 210), (4100, 40, 420)),
                        ("NB Wall East", (2960, -75, FZ + 210), (40, 4850, 420)), ("NB Wall West", (-1060, -75, FZ + 210), (40, 4850, 420))):
        piece(label, c, s, "WallInterior", B)
    piece("NB Ceiling", (950, -75, FZ + 430), (4100, 4900, 20), "White", B, shadow=False)
    # dining room: tables with benches, west of the counter that is already here
    n = 0
    for x in (-450, 350):
        for y in (-1700, -900, 900, 1700):
            n += 1
            piece("NB Table %d" % n, (x, y, FZ + 74), (150, 90, 8), "Desk", B + "/Tables"); piece("NB Table Leg %d" % n, (x, y, FZ + 36), (14, 14, 70), "Metal", B + "/Tables", "Cylinder")
            for k, dy in enumerate((-85, 85)): piece("NB Bench %d%s" % (n, "ab"[k]), (x, y + dy, FZ + 24), (150, 40, 48), "Curtain", B + "/Tables")
    # kitchen behind the counter
    piece("NB Grill", (2700, -900, FZ + 45), (300, 800, 90), "Metal", B + "/Kitchen"); piece("NB Fridge", (2750, 600, FZ + 110), (200, 300, 220), "White", B + "/Kitchen")
    piece("NB Fryer", (2700, 1500, FZ + 45), (300, 500, 90), "Metal", B + "/Kitchen"); piece("NB Menu Board", (2935, 0, FZ + 310), (10, 1200, 140), "Chalkboard", B + "/Kitchen")
    friend("M9 Sam", SAM, (350, -80, FZ + 92), 180.0, ["M9"], F); friend("M9 Tucker", TUCK, (350, 160, FZ + 92), 180.0, ["M9"], F)
    talk("M9 Friends", "M9_Friends", (250, 40, FZ + 100), "Sit down with Sam and Tucker", ["M9"], F)
    talk("M9 After", "M9_After", (250, 40, FZ + 100), "Check on Sam and Tucker", ["M9"], F)
    wave("M9 Haunted Food", "M9_Minions", (500, 0, FZ + 170), (700, 1200, 20), F, count=3, indoor=True, scale=0.6)
    wave("M9 Lunch Lady (stand-in)", "M9_Boss", (2250, 0, FZ + 190), (200, 500, 20), F, boss=True, health=4.0, scale=1.6, indoor=True)
    print("Nasty Burger: block-out and M9 pieces placed; save_map:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/NastyBurger/NastyBurger"))

elif name == "OpenWorldMap":
    WP = unreal.WorldPartitionBlueprintLibrary
    WP.load_actors([d.guid for d in WP.get_actor_descs() if str(d.label).startswith(("BP_TeleportZone", "M10 ", "Town Tree", "Park", "Picnic", "Fountain"))])
    acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
    for a in eas.get_all_level_actors():
        if a.get_class().get_name() == "BP_TeleportZone_C":
            lv = str(a.get_editor_property("LevelName")); tag = {"NastyBurger": "WP_ToNastyBurger", "VladsMansion": "WP_ToVladsMansion"}.get(lv)
            if tag and tag not in [str(t) for t in a.tags]: a.modify(); a.tags = list(a.tags) + [tag]; print("marker tag", tag, "on", a.get_actor_label())
    F = "Missions/M10"; AX, AY = -36900.0, -44900.0
    trigger("M10 Ambush", "M10_Ambush", (AX, AY, 250.0), (900, 900, 400), F)
    wave("M10 Skulker (stand-in)", "M10_Boss", (AX, AY - 600.0, 500.0), (300, 300, 50), F, boss=True, health=5.0, scale=1.5, outdoor=True, leash=4500.0)
    print("open world: M10 pieces placed; saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))

elif name == "Casper_High":
    FZ = -174.45; F = "Missions/M11"
    door = next((a for a in eas.get_all_level_actors() if isinstance(a, unreal.DPObjectiveTrigger) and str(a.get_editor_property("objective_tag")) == "M5_Gym"), None)
    d = door.get_actor_location() if door else unreal.Vector(1900, 2300, FZ)
    friend("M11 Tucker", TUCK, (d.x, d.y, FZ + 92), 0.0, ["M11"], F)
    talk("M11 Talk Tucker", "M11_Tucker", (d.x, d.y, FZ + 100), "Talk to Tucker", ["M11"], F, radius=320.0)
    talk("M11 Talk Tucker Again", "M11_Tucker2", (d.x, d.y, FZ + 100), "Check in with Tucker", ["M11"], F, radius=320.0)
    stack = eal.load_blueprint_class("/Game/Bosses/Ember/BP_SpeakerStack")
    for i, (x, y) in enumerate(((2200, 1000), (4200, 1000), (2200, 3600)), 1):
        s = spawn(stack, "M11 Haunted Computer %d (stand-in)" % i, (x, y, FZ - 6000.0), 0.0, F)          # kept out of sight under the school until M11
        for k, v in (("report_tag", "M11_Terminal"), ("glow", True), ("glow_colour", unreal.LinearColor(0.1, 1.0, 0.2, 1.0)), ("loop_sound", None), ("sound_missions", [])): s.set_editor_property(k, v)
        s.set_actor_scale3d(unreal.Vector(0.6, 0.6, 0.6))
        p = spawn(unreal.DPMissionPlacement, "M11 Computer Spot %d" % i, (x, y, FZ + 60.0), 0.0, F); p.set_editor_property("target", s); p.set_editor_property("missions", ["M11"])
    wave("M11 Technus (stand-in)", "M11_Boss", (3200, 2300, FZ + 250), (500, 500, 30), F, boss=True, health=5.0, scale=1.5, indoor=True)
    print("Casper High: M11 pieces placed (Tucker at %d, %d); save_map:" % (d.x, d.y), unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/CasperHigh/Casper_High"))

elif name == "VladsMansion":
    F = "Missions/M12"
    vlad = next((a for a in eas.get_all_level_actors() if a.get_class().get_name() == "BP_Plasmius_C"), None)
    if vlad:
        v = spawn(unreal.DPDefeatWatcher, "M12 Vlad Watcher", (vlad.get_actor_location().x, vlad.get_actor_location().y, vlad.get_actor_location().z + 300), 0.0, F)
        v.set_editor_property("target", vlad); v.set_editor_property("report_tag", "M12_Vlad"); v.set_editor_property("boss", True)
    print("mansion: watcher on", vlad.get_actor_label() if vlad else None, "save_map:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/VladsMansion/VladsMansion"))
else:
    print("no level pieces for", name)
