"""Skulker, part B: the full episode "Open Season" (mission M10): every step, all dialogue (original), the level
pieces each step needs, five cutscenes and the night settings. Run on each of FentonWorks, NastyBurger and
OpenWorldMap (the mission and dialogue are set on every run; the cutscenes are built on the open-world run).
Safe to run again."""
import math, sys, importlib, unreal
sys.path.insert(0, unreal.Paths.project_saved_dir() + "ClaudeBridge/lib") if not any("ClaudeBridge/lib" in p for p in sys.path) else None
import cine; importlib.reload(cine)
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(); name = w.get_name()
T = unreal.DPObjectiveType; CS = "/Game/Cinematics/Act1/"; MAT = "/Game/Materials/Placeholder/MI_PH_"

# ------------------------------------------------------------------ dialogue (all original)
D = {
 "M10_Collector": [("Small Ghost", "Please! I'm nobody. I'm not even scary!"), ("Skulker", "No. You are practice."), ("Skulker", "A ghost with a heartbeat. Nobody in the Zone has one of those on their wall.")],
 "M10_Wake": [("Danny", "Saturday. No school, no ghosts, no alarms. I might actually sleep in."), ("Danny", "...Why do I smell burnt toast and hear power tools?")],
 "M10_Jazz": [("Jazz", "You look like you fought a war in your sleep. I'm keeping notes, you know."), ("Danny", "Notes on what?"), ("Jazz", "On you. Go on, Dad has been pacing around since six.")],
 "M10_Kitchen": [("Jack", "Danny! Clear your evening. Tonight it's you, me and a van full of Fenton gear. A real father-son ghost stakeout!"), ("Danny", "Tonight? I kind of promised Sam and Tucker a film night."),
                 ("Maddie", "The whole town is talking about that ghost at the concert, sweetie. Your father wants to share this with you."), ("Jack", "The park is where it showed up, so the park is where we wait. Now help me load up: three crates in the lab, to the front door, chop chop!"),
                 ("Danny", "...Sure, Dad. Stakeout it is.")],
 "M10_Fridge": [("Danny", "An invitation with a wax seal, addressed to Dad. Who still sends wax seals?")],
 "M10_CratesDone": [("Jack", "That's the lot! Flood lamps, the net cannon and a spare thermos. Nothing ghostly gets past this family tonight.")],
 "M10_Phone": [("Danny", "Guys, I have to cancel tonight. Dad's dragging me out on a stakeout."), ("Sam", "A ghost hunt with your dad, while you are the ghost. That can't possibly go wrong."),
               ("Tucker", "Before you go: my PDA is picking up something big moving across town. Bigger than anything we've seen."), ("Danny", "I'll come and say sorry in person. Nasty Burger, twenty minutes.")],
 "M10_Sense": [("Danny", "That's new. My breath just went cold... like something is watching me.")],
 "M10_FirstShot": [("Skulker", "Hold still, specimen. A clean capture keeps the value up."), ("Danny", "Specimen? I have a name. Which I am not telling you."),
                   ("Skulker", "They call me Skulker. If it can be tracked, I have tracked it. If it can be caged, it is already in my collection."), ("Danny", "Great. A ghost with a hobby.")],
 "M10_SkirmishEnd": [("Skulker", "Enough. I know how you fly, how you shoot and how you panic. Tonight I bring the right cage."), ("Danny", "He just... left? And he dropped something. Some kind of dart.")],
 "M10_Booth": [("Tucker", "Give me that. Oh, this is beautiful. It's a tracker, tuned to ghost energy. Your ghost energy."), ("Sam", "So he can only find you when you're Phantom. Stay human and he's blind."),
               ("Danny", "Except tonight I'm sitting in the park with Dad, waiting for a ghost to show up."), ("Sam", "Then use it. You pick the ground and you set the trap. Hunt the hunter."),
               ("Tucker", "Done. I turned the dart around: now it points at him. You'll feel it when he's close."), ("Dash", "Hey Fenton, careful with that drink. Wouldn't want another punch bath!"), ("Paulina", "Come on, Dash. He's not worth the napkins.")],
 "M10_Snare": [("Danny", "One of his snares, sitting right where I'd land. Not any more.")],
 "M10_Tracked": [("Danny", "That red light... he's found me. I need to change back, now.")],
 "M10_VanRide": [("Jack", "My old man never took me anywhere. Said ghosts were a waste of a good Saturday. So you and me? We waste Saturdays together."), ("Danny", "...Thanks, Dad. Really."),
                 ("Jack", "Only one other person ever hunted ghosts with me before your mother. Smartest guy I ever met. Twenty years of nothing, and this morning, an invitation."), ("Danny", "The one on the fridge?"), ("Jack", "College reunion. Maybe I'll even go.")],
 "M10_Setup1": [("Jack", "Stakeout rule one: power. Fire up the generator, son.")],
 "M10_Setup2": [("Jack", "Rule two: light. Try every flood lamp. If a ghost so much as glows near one of these, we'll see it.")],
 "M10_Setup3": [("Jack", "Rule three: the Fenton Net Cannon. Give her a test and stand well back.")],
 "M10_Sleep": [("Jack", "Perfect! Now we wait. Eyes open, Danny. A hunter never... never sleeps... zzz.")],
 "M10_Walkie": [("Tucker", "Danny, the dart is going crazy. He's close."), ("Sam", "Your dad's out cold. Get behind the van before you change, and don't let him see you.")],
 "M10_HuntIsOn": [("Skulker", "You chose the ground. Good prey always thinks it has."), ("Skulker", "And you brought family. Family makes excellent bait."), ("Danny", "Leave him out of this. You wanted me, so come and get me.")],
 "M10_Captured": [("Danny", "Got you. Enjoy the thermos, collector.")],
 "M10_Trophy": [("Jack", "I got one! Danny, did you see that? Your old man bagged a ghost with the net cannon!"), ("Danny", "I saw, Dad. Best shot of the night."), ("Jack", "Wait until your mother hears. Fentons one, ghosts nothing!"),
                ("Voice", "Twenty years, Jack, and it is your son who turns out to be interesting.")],
 "M10_Morning": [("Danny", "What a night. First thing: this thermos goes back through the portal.")],
 "M10_Portal": [("Danny", "Back where you came from, Skulker. Something tells me you'll find your way out again.")],
 "M10_Tucker": [("Tucker", "I left the dart running overnight. It still twitches whenever something ghostly is near, so you get an early warning from now on."), ("Danny", "A ghost sense. I'll take it."),
                ("Tucker", "Also, that orb you threw last night? Way stronger than last week. The practice is working.")],
 "M10_Invite": [("Danny", "It's open now. A college reunion, in Wisconsin, hosted by an old friend with the initials V.M."), ("Danny", "Dad looks happier than I've seen him in months. I guess we're going on a road trip.")],
}
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue"); before = dt.export_to_csv_string().splitlines()
def row(key, who, line): return '%s,"%s","None","%s","0.000000","None"' % (key, who, line)
have = {l.split(",")[0] for l in before}
add = [row("%s_%d" % (k, i + 1), who, line) for k, lines in D.items() for i, (who, line) in enumerate(lines) if "%s_%d" % (k, i + 1) not in have]
if add:
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add)); after = dt.export_to_csv_string().splitlines()
    if after[:len(before)] != before or len(after) != len(before) + len(add):
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
    print("dialogue rows added:", len(add), eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))
def secs(line): return max(2.5, min(9.0, 1.5 + 0.055 * len(line)))
def scene_len(key): return sum(secs(l) for _, l in D[key])
def marks(key):
    t = 0.0; out = []
    for _, l in D[key]: out.append(t); t += secs(l)
    return out + [t]

# ------------------------------------------------------------------ helpers for level pieces
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
def spawn(cls, label, loc, yaw=0.0, folder="Missions/M10"):
    a = acts.get(label) or eas.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(0, 0, yaw))
    a.set_actor_label(label); a.set_actor_location(unreal.Vector(*loc), False, False); a.set_actor_rotation(unreal.Rotator(0, 0, yaw), False); a.set_folder_path(folder); acts[label] = a
    return a
def trigger(label, tag, loc, ext):
    t = spawn(unreal.DPObjectiveTrigger, label, loc); t.set_editor_property("objective_tag", tag); t.get_editor_property("box").set_box_extent(unreal.Vector(*ext)); return t
def talk(label, tag, loc, prompt, radius=280.0, person=True, step_only=True, scene=None, flag=None, prop=None):
    p = spawn(unreal.DPInteractPoint, label, loc); p.set_editor_property("only_during_missions", ["M10"])
    c = p.get_components_by_class(unreal.DPInteractableComponent)[0]
    for k, v in (("interact_tag", tag), ("prompt_text", unreal.Text(prompt)), ("interact_radius", radius), ("only_during_objective", step_only), ("not_as_ghost", person)): c.set_editor_property(k, v)
    if scene: c.set_editor_property("dialogue_scene", scene)
    if flag: c.set_editor_property("story_flag_on_use", flag)
    if prop:
        shape, mat, scale = prop; pc = p.get_editor_property("prop"); pc.set_static_mesh(eal.load_asset("/Engine/BasicShapes/" + shape)); pc.set_material(0, eal.load_asset(MAT + mat)); pc.set_editor_property("relative_scale3d", unreal.Vector(*scale))
    return p
def point(label, tag, loc, yaw=0.0):
    t = spawn(unreal.TargetPoint, label, loc, yaw); t.tags = [tag]; return t
SAM = ("/Game/Characters/Sam/Basic/SamManson", "/Game/Characters/Sam/Basic/Animations/Neutral_Idle", -84.31)
TUCK = ("/Game/Characters/Tucker/TuckerFoley/TuckerFoley1", "/Game/Characters/Tucker/TuckerFoley/Animations/Texting_While_Standing", -82.69)
def friend(label, who, loc, yaw):
    a = spawn(unreal.DPStoryNPC, label, loc, yaw)
    m = a.get_editor_property("mesh"); m.set_skeletal_mesh_asset(eal.load_asset(who[0])); m.set_editor_property("relative_scale3d", unreal.Vector(0.012, 0.012, 0.012)); m.set_editor_property("relative_location", unreal.Vector(0, 0, who[2]))
    a.set_editor_property("idle_animation", eal.load_asset(who[1])); a.set_editor_property("only_during_missions", ["M10"])
    i = a.get_editor_property("interactable"); i.set_editor_property("interact_tag", "NoTalk"); i.set_editor_property("only_during_objective", True)
    return a
def floor_z(x, y, z_from, z_to):
    h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, z_from), unreal.Vector(x, y, z_to), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
    return h.to_tuple()[4].z if h else None

# ------------------------------------------------------------------ Fenton Works
if name == "FentonWorks":
    trigger("M10 Downstairs", "M10_Downstairs", (8500.0, -300.0, 100.0), (550, 550, 160))
    talk("M10 Jazz Talk", "M10_Jazz", (8450.0, -450.0, 73.0), "Talk to Jazz")
    lab = [acts.get("M3 Jack"), acts.get("M3 Maddie")]
    shown_in_lab = all(a and (len(a.get_editor_property("only_during_missions")) == 0 or "M10" in [str(x) for x in a.get_editor_property("only_during_missions")]) for a in lab)
    kz = floor_z(8712.0, -112.0, 200.0, -200.0) or -27.0
    if shown_in_lab:
        dad = lab[0].get_actor_location(); talk("M10 Dad Talk", "M10_Dad", (dad.x - 120.0, dad.y, dad.z + 8.0), "Talk to Dad"); where = "the lab (Mom and Dad already stand there in every mission)"
    else:
        for src, label, dy in (("M2 Jack", "M10 Jack", 90.0), ("M2 Maddie", "M10 Maddie", -90.0)):
            a = acts.get(label) or eas.duplicate_actor(acts[src], w, unreal.Vector(0, 0, 0)); a.set_actor_label(label); a.set_folder_path("Missions/M10"); acts[label] = a
            a.set_actor_location(unreal.Vector(8712.0, -112.0 + dy, kz + 92.0), False, False); a.set_actor_rotation(unreal.Rotator(0, 0, 180), False); a.set_editor_property("only_during_missions", ["M10"])
        talk("M10 Dad Talk", "M10_Dad", (8600.0, -112.0, kz + 100.0), "Talk to Dad"); where = "the kitchen (new Jack and Maddie, M10 only)"
    talk("M10 Fridge Invitation", "M10_FridgeLook", (8860.0, 60.0, kz + 120.0), "Look at the invitation", radius=200.0, person=False, step_only=False, scene="M10_Fridge", prop=("Cube", "White", (0.02, 0.22, 0.3)))
    talk("M10 Invitation (kitchen table)", "M10_Invite", (8712.0, -260.0, kz + 95.0), "Read the invitation", radius=230.0, person=False, prop=("Cube", "White", (0.22, 0.3, 0.01)))
    talk("M10 Portal", "M10_Portal", (10480.0, -1852.0, -225.0), "Send Skulker back through the Ghost Portal", radius=300.0, person=False)
    lz = floor_z(10150.0, -1852.0, -150.0, -500.0) or -317.0
    tips = ("Carrying: you can only walk while you carry something. Going ghost or flying puts it down. Take each crate to the marked spot by the front door.", "", "")
    for i, (y, what) in enumerate(((-1650.0, "Flood Lamps"), (-1852.0, "Net Cannon"), (-2050.0, "Spare Thermos")), 1):
        c = spawn(unreal.DPCarryItem, "M10 Crate %d (%s)" % (i, what), (10130.0, y, lz + 27.0)); c.set_editor_property("objective_tag", "M10_Crate"); c.set_editor_property("only_during_missions", ["M10"])
        c.set_editor_property("tip_on_pickup", unreal.Text(tips[i - 1])); c.get_editor_property("mesh").set_material(0, eal.load_asset(MAT + ("Desk", "Metal", "Green")[i - 1]))
    dz = floor_z(6560.0, -636.0, 200.0, -200.0) or -27.0
    s = spawn(unreal.DPCarrySpot, "M10 Crate Drop (front door)", (6560.0, -636.0, dz + 8.0), 0.0); s.set_editor_property("objective_tag", "M10_Crate")
    print("Fenton Works: M10 pieces placed. Dad's talk is in", where, "| kitchen floor z %.0f, lab floor z %.0f, door floor z %.0f" % (kz, lz, dz), "| save:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))

# ------------------------------------------------------------------ Nasty Burger
elif name == "NastyBurger":
    FZ = -174.0
    friend("M10 Sam", SAM, (350.0, -80.0, FZ + 92.0), 180.0); friend("M10 Tucker", TUCK, (350.0, 160.0, FZ + 92.0), 180.0)
    talk("M10 Booth", "M10_Booth", (250.0, 40.0, FZ + 100.0), "Talk to Sam and Tucker")
    print("Nasty Burger: Sam, Tucker and the booth talk placed | save:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/NastyBurger/NastyBurger"))

# ------------------------------------------------------------------ open world: pieces, night lamps, cutscenes
elif name == "OpenWorldMap":
    WP = unreal.WorldPartitionBlueprintLibrary
    WP.load_actors([d.guid for d in WP.get_actor_descs() if str(d.label).startswith(("M10 ", "M8 Ember", "Park", "Fenton Works", "PlayerStart", "Bus Stop", "BP_TeleportZone", "LandscapeStreamingProxy"))])
    acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
    PX = -39500.0; ember = acts.get("M8 Ember"); SZ = (ember.get_actor_location().z - 92.0) if ember else 170.0
    def g(x, y): return floor_z(x, y, 3000.0, -3000.0) or 0.0
    point("M10 Park Arrive", "M10_ParkArrive", (PX - 420.0, -41950.0, g(PX - 420.0, -41950.0) + 100.0), -90.0)
    # the van outside the house (a box for now), with the step's area and door
    door = next((a for a in eas.get_all_level_actors() if isinstance(a, unreal.DPLevelDoor)), None); dl = door.get_actor_location()
    start = next((a for a in eas.get_all_level_actors() if isinstance(a, unreal.PlayerStart) and str(a.get_editor_property("player_start_tag")) == "Spawn_1"), None)
    out = unreal.Vector(start.get_actor_location().x - dl.x, start.get_actor_location().y - dl.y, 0).normal() if start else unreal.Vector(1, 0, 0)
    vx, vy = dl.x + out.x * 1100.0, dl.y + out.y * 1100.0 + 350.0; vz = g(vx, vy)
    trigger("M10 Van Area (at the house)", "M10_Van", (vx, vy, vz + 200.0), (650, 650, 300))
    talk("M10 Van Door (at the house)", "M10_VanDoor", (vx, vy, vz + 110.0), "Get in the van", radius=420.0, person=False, prop=("Cube", "Yellow", (4.6, 2.0, 2.1)))
    # park set-up talk points (the lamps, generator and van are from part A)
    gen = acts.get("M10 Generator"); van = acts.get("M10 Stakeout Van (Jack)")
    if gen: l = gen.get_actor_location(); talk("M10 Generator Start", "M10_GenStart", (l.x, l.y - 120.0, l.z + 100.0), "Start the generator", radius=300.0, person=False)
    if van: l = van.get_actor_location(); talk("M10 Cannon Test", "M10_CannonTest", (l.x + 260.0, l.y - 260.0, l.z + 100.0), "Test the net cannon", radius=300.0, person=False)
    for a in eas.get_all_level_actors():
        if isinstance(a, (unreal.DPFloodLamp, unreal.DPGenerator, unreal.DPStakeoutVan)): a.modify(); a.set_editor_property("from_step", 15)
        if a.get_actor_label().startswith("Park Lamp") and "Post" not in a.get_actor_label() and "DP_NightLamp" not in [str(t) for t in a.tags]: a.modify(); a.tags = list(a.tags) + ["DP_NightLamp"]
    # five snares to disarm (optional)
    zone = next((a for a in eas.get_all_level_actors() if a.get_class().get_name() == "BP_TeleportZone_C" and str(a.get_editor_property("LevelName")) == "NastyBurger"), None); zl = zone.get_actor_location() if zone else unreal.Vector(-35046, -46846, 0)
    bus = acts.get("Bus Stop (to Casper High)"); bl = bus.get_actor_location() if bus else unreal.Vector(-25987, -44313, 0)
    for i, (x, y) in enumerate(((zl.x - 500.0, zl.y + 700.0), (bl.x - 600.0, bl.y + 500.0), (PX - 2350.0, -41200.0), (PX + 2350.0, -43900.0), (dl.x + out.x * 2400.0, dl.y + out.y * 2400.0 - 900.0)), 1):
        talk("M10 Snare %d" % i, "M10_SnareDisarm", (x, y, g(x, y) + 30.0), "Disarm the snare", radius=260.0, person=True, step_only=False, scene="M10_Snare", flag="M10_Snare%d" % i, prop=("Cylinder", "Curtain", (1.3, 1.3, 0.05)))
    for k in ("M10 Snare %d" % i for i in range(1, 6)):
        try: acts[k].set_editor_property("hide_prop_when_used", True)
        except Exception: pass

    # ---------------- cutscenes
    ghost_cdo = unreal.get_default_object(eal.load_blueprint_class("/Game/AI/Evil/GenericGhost/BP_GenericGhost")); GHOST = ghost_cdo.mesh.get_skeletal_mesh_asset().get_path_name().split(".")[0]; GS = ghost_cdo.mesh.relative_scale3d.x
    jack_bp = next((str(a.package_name) for a in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path("/Game/Characters", recursive=True) if str(a.asset_name) == "BP_Jack"), None)
    jc = unreal.get_default_object(eal.load_blueprint_class(jack_bp)) if jack_bp else None
    JACK = jc.mesh.get_skeletal_mesh_asset().get_path_name().split(".")[0] if jc and jc.mesh.get_skeletal_mesh_asset() else None; JS = jc.mesh.relative_scale3d.x if jc else 1.0
    janims = [p.split(".")[0] for p in eal.list_assets("/Game/Characters/Jack/Animations", recursive=True)] if eal.does_directory_exist("/Game/Characters/Jack/Animations") else []
    def pick(words): return next((p for wd in words for p in janims if wd in p.lower() and "montage" not in p.lower()), None)
    J_IDLE, J_WALK = pick(("idle", "stand")), pick(("walk", "run"))
    FEN, PHA = "/Game/Characters/danny/DannyFenton/DannyFenton1", "/Game/Characters/danny/DannyPhantom/DannyPhantom"
    FA, PA = "/Game/Characters/danny/DannyFenton/Animations/", "/Game/Characters/danny/DannyPhantom/Animations/"
    MY = cine.MESH_YAW
    def face(frm, to): return cine.look((*frm, 0), (*to, 0))[0] + MY
    def stand(S, b, pos, yaw, t0=0.0, t1=None): S.transform(b, [(t0, *pos, yaw, 0), (t1 or S.T, *pos, yaw, 0)])
    def try_anim(S, b, path, t0, t1):
        if path and eal.does_asset_exist(path):
            try: S.anim(b, path, t0, t1)
            except Exception as ex: print("   anim skipped:", path.split("/")[-1], str(ex)[:60])

    # 1. The Collector: night, a small ghost netted in the park plaza
    m = marks("M10_Collector"); S = cine.Scene("LS_M10_Collector", m[-1] + 1.2, CS[:-1])
    small = S.person("Small Ghost", GHOST, GS * 0.55); sk = S.person("Skulker (stand-in)", GHOST, GS * 1.5); net = S.prop("Net", "Sphere", MAT + "White")
    gp0, gp1 = (PX - 500.0, -43300.0, 90.0), (PX + 150.0, -43800.0, 90.0)
    S.transform(small, [(0.0, *gp0, face(gp0[:2], gp1[:2]), 0), (m[1], *gp1, face(gp0[:2], gp1[:2]), 0), (S.T, *gp1, face(gp0[:2], gp1[:2]), 0)])
    sp0, sp1 = (PX, -45150.0, SZ), (PX, -44650.0, SZ); S.transform(sk, [(0.0, *sp0, face(sp0[:2], gp1[:2]), 0), (m[1], *sp0, face(sp0[:2], gp1[:2]), 0), (m[2], *sp1, face(sp1[:2], gp1[:2]), 0), (S.T, *sp1, face(sp1[:2], gp1[:2]), 0)])
    S.transform(net, [(0.0, *cine.AWAY, 0, 0), (m[1] - 0.5, sp0[0], sp0[1], SZ + 150.0, 0, 0), (m[1], gp1[0], gp1[1], 110.0, 0, 0), (S.T, gp1[0], gp1[1], 110.0, 0, 0)], scale=(1.6, 1.6, 1.3))
    S.cuts([S.shot("Cam 1 the ghost flees", (PX - 900.0, -42600.0, 260.0), (gp1[0], gp1[1], 110.0), 0.0, m[1], 28.0, pos2=(PX - 700.0, -42800.0, 240.0)),
            S.shot("Cam 2 Skulker", (PX + 250.0, -44150.0, 120.0), (sp1[0], sp1[1], SZ + 170.0), m[1], m[2], 35.0),
            S.shot("Cam 3 Skulker close", (PX - 130.0, -44350.0, SZ + 190.0), (sp1[0], sp1[1], SZ + 200.0), m[2], S.T, 60.0)])
    S.fade([(0.0, 1), (0.8, 0), (S.T - 0.8, 0), (S.T, 1)]); S.save()

    # 2. First Shot: the ambush beside the park
    amb = acts.get("M10 Ambush"); AX, AY = (amb.get_actor_location().x, amb.get_actor_location().y) if amb else (-36900.0, -44900.0); AZ = g(AX, AY)
    m = marks("M10_FirstShot"); S = cine.Scene("LS_M10_FirstShot", m[-1] + 1.0, CS[:-1])
    d = S.person("Danny (Phantom)", PHA, 0.7212); sk = S.person("Skulker (stand-in)", GHOST, GS * 1.5); net = S.prop("Net", "Sphere", MAT + "White"); box = S.prop("Mailbox (stand-in)", "Cube", MAT + "Metal")
    dp, kp, mp = (AX, AY, AZ + 130.0), (AX + 900.0, AY - 500.0, AZ + 520.0), (AX - 350.0, AY + 250.0, AZ + 60.0)
    stand(S, d, dp, face(dp[:2], kp[:2])); try_anim(S, d, PA + "FlyIdle", 0.0, S.T)
    S.transform(sk, [(0.0, kp[0] + 600.0, kp[1] - 400.0, kp[2] + 500.0, face(kp[:2], dp[:2]), 0), (1.4, *kp, face(kp[:2], dp[:2]), 0), (S.T, *kp, face(kp[:2], dp[:2]), 0)])
    S.transform(box, [(0.0, *mp, 0, 0), (S.T, *mp, 0, 0)], scale=(0.5, 0.4, 1.2))
    S.transform(net, [(0.0, kp[0] + 600.0, kp[1] - 400.0, kp[2] + 500.0, 0, 0), (0.7, mp[0], mp[1], mp[2] + 40.0, 0, 0), (S.T, mp[0], mp[1], mp[2] + 40.0, 0, 0)], scale=(1.5, 1.5, 1.5))
    S.cuts([S.shot("Cam 1 the net misses", (AX - 700.0, AY - 500.0, AZ + 200.0), (AX - 150.0, AY + 100.0, AZ + 110.0), 0.0, 1.6, 30.0),
            S.shot("Cam 2 Skulker above", (dp[0] - 150.0, dp[1] + 120.0, AZ + 170.0), (kp[0], kp[1], kp[2] + 150.0), 1.6, m[1], 40.0),
            S.shot("Cam 3 Danny", (dp[0] + 300.0, dp[1] - 220.0, dp[2] + 100.0), (dp[0], dp[1], dp[2] + 90.0), m[1], m[2], 50.0),
            S.shot("Cam 4 Skulker", (dp[0] - 150.0, dp[1] + 120.0, AZ + 170.0), (kp[0], kp[1], kp[2] + 150.0), m[2], m[3], 55.0),
            S.shot("Cam 5 both", (AX - 500.0, AY - 900.0, AZ + 260.0), (AX + 400.0, AY - 250.0, AZ + 300.0), m[3], S.T, 28.0)])
    S.fade([(0.0, 1), (0.5, 0), (S.T - 0.5, 0), (S.T, 1)]); S.save()

    # 3. Father-Son Time: the two of them in the van, staged high above the map against a plain wall (no real van interior yet)
    m = marks("M10_VanRide"); S = cine.Scene("LS_M10_VanRide", m[-1] + 1.0, CS[:-1]); B = (PX, -43900.0, 26000.0)
    fd = S.person("Danny", FEN, 0.7212); wall = S.prop("Van Wall", "Cube", MAT + "Chalkboard"); seat = S.prop("Seat", "Cube", MAT + "Curtain"); dash = S.prop("Dashboard", "Cube", MAT + "Metal")
    S.transform(wall, [(0.0, B[0], B[1] + 110.0, B[2] + 100.0, 0, 0), (S.T, B[0], B[1] + 110.0, B[2] + 100.0, 0, 0)], scale=(6.0, 0.2, 4.0))
    S.transform(seat, [(0.0, B[0], B[1] + 60.0, B[2] + 20.0, 0, 0), (S.T, B[0], B[1] + 60.0, B[2] + 20.0, 0, 0)], scale=(3.2, 0.6, 1.2))
    S.transform(dash, [(0.0, B[0], B[1] - 90.0, B[2] + 40.0, 0, 0), (S.T, B[0], B[1] - 90.0, B[2] + 40.0, 0, 0)], scale=(3.4, 0.4, 0.5))
    stand(S, fd, (B[0] + 70.0, B[1], B[2]), -90.0 + MY); try_anim(S, fd, FA + "Breathing_Idle", 0.0, S.T)
    if JACK:
        jk = S.person("Jack", JACK, JS); stand(S, jk, (B[0] - 80.0, B[1], B[2]), -90.0 + MY); try_anim(S, jk, J_IDLE, 0.0, S.T)
    cj, cd, c2 = (B[0] + 40.0, B[1] - 230.0, B[2] + 150.0), (B[0] - 30.0, B[1] - 230.0, B[2] + 140.0), (B[0], B[1] - 420.0, B[2] + 140.0)
    S.cuts([S.shot("Cam two-shot", c2, (B[0], B[1], B[2] + 130.0), 0.0, 2.0, 32.0), S.shot("Cam Jack 1", cj, (B[0] - 80.0, B[1], B[2] + 160.0), 2.0, m[1], 45.0),
            S.shot("Cam Danny 1", cd, (B[0] + 70.0, B[1], B[2] + 130.0), m[1], m[2], 45.0), S.shot("Cam Jack 2", cj, (B[0] - 80.0, B[1], B[2] + 160.0), m[2], m[3], 50.0),
            S.shot("Cam Danny 2", cd, (B[0] + 70.0, B[1], B[2] + 130.0), m[3], m[4], 45.0), S.shot("Cam two-shot end", c2, (B[0], B[1], B[2] + 130.0), m[4], S.T, 32.0)])
    S.fade([(0.0, 1), (0.8, 0), (S.T - 0.8, 0), (S.T, 1)]); S.save()

    # 4. The Hunt Is On: he appears on the stage as the park lamps die (the lamps are switched off by the night system on this step)
    m = marks("M10_HuntIsOn"); S = cine.Scene("LS_M10_HuntIsOn", m[-1] + 1.0, CS[:-1])
    sk = S.person("Skulker (stand-in)", GHOST, GS * 1.5); d = S.person("Danny (Phantom)", PHA, 0.7212)
    sp, dp = (PX, -44950.0, SZ), (PX, -43700.0, 140.0); vl = van.get_actor_location() if van else unreal.Vector(PX - 700.0, -42200.0, 0.0)
    stand(S, sk, sp, face(sp[:2], dp[:2])); stand(S, d, dp, face(dp[:2], sp[:2])); try_anim(S, d, PA + "FlyIdle", 0.0, S.T)
    S.cuts([S.shot("Cam 1 the park goes dark", (PX - 1500.0, -41900.0, 900.0), (PX, -44200.0, 100.0), 0.0, 3.0, 24.0, pos2=(PX - 1300.0, -42100.0, 820.0)),
            S.shot("Cam 2 Skulker on the stage", (PX + 200.0, -44350.0, 110.0), (sp[0], sp[1], SZ + 180.0), 3.0, m[1], 40.0),
            S.shot("Cam 3 Dad asleep", (vl.x + 450.0, vl.y - 600.0, vl.z + 170.0), (vl.x, vl.y, vl.z + 120.0), m[1], m[2], 40.0),
            S.shot("Cam 4 Danny answers", (dp[0] + 260.0, dp[1] - 300.0, dp[2] + 90.0), (dp[0], dp[1], dp[2] + 80.0), m[2], S.T, 50.0)])
    S.fade([(0.0, 1), (0.6, 0), (S.T - 0.5, 0), (S.T, 1)]); S.save()

    # 5. Trophy: Jack takes the credit; the last shot is a small glowing screen and a voice
    m = marks("M10_Trophy"); S = cine.Scene("LS_M10_Trophy", m[-1] + 1.5, CS[:-1])
    fd = S.person("Danny", FEN, 0.7212); scr = S.prop("Wrist Screen (stand-in)", "Cube", MAT + "Green")
    dpos, j0, j1, spos = (PX + 120.0, -44250.0, 0.0), (PX - 600.0, -42900.0, 0.0), (PX - 80.0, -44150.0, 0.0), (PX + 420.0, -44520.0, 8.0)
    stand(S, fd, dpos, face(dpos[:2], j1[:2])); try_anim(S, fd, FA + "Breathing_Idle", 0.0, S.T)
    S.transform(scr, [(0.0, *spos, 20.0, 0), (S.T, *spos, 20.0, 0)], scale=(0.18, 0.28, 0.04))
    if JACK:
        jk = S.person("Jack", JACK, JS); S.transform(jk, [(0.0, *j0, face(j0[:2], j1[:2]), 0), (2.2, *j1, face(j0[:2], j1[:2]), 0), (2.5, *j1, face(j1[:2], dpos[:2]), 0), (S.T, *j1, face(j1[:2], dpos[:2]), 0)])
        try_anim(S, jk, J_WALK, 0.0, 2.2); try_anim(S, jk, J_IDLE, 2.2, S.T)
    S.cuts([S.shot("Cam 1 Jack runs in", (PX + 500.0, -43700.0, 150.0), (PX, -44200.0, 110.0), 0.0, m[1], 32.0),
            S.shot("Cam 2 Danny", (PX - 150.0, -43950.0, 150.0), (dpos[0], dpos[1], 120.0), m[1], m[2], 50.0),
            S.shot("Cam 3 father and son", (PX + 420.0, -43800.0, 140.0), (PX + 20.0, -44200.0, 110.0), m[2], m[3], 35.0),
            S.shot("Cam 4 the screen", (spos[0] + 110.0, spos[1] + 130.0, 70.0), spos, m[3], S.T, 70.0, pos2=(spos[0] + 70.0, spos[1] + 90.0, 50.0))])
    S.fade([(0.0, 1), (0.5, 0), (S.T - 1.2, 0), (S.T, 1)]); S.save()
    print("open world: M10 pieces placed, van at the house at (%.0f, %.0f), stage top z %.0f, Jack mesh %s, Jack idle %s | saved:" % (vx, vy, SZ, JACK, J_IDLE), unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))

# ------------------------------------------------------------------ the mission (set on every run)
def obj(text, typ, tag="", **kw):
    o = unreal.DPObjective(); o.set_editor_property("text", unreal.Text(text)); o.set_editor_property("type", typ); o.set_editor_property("target_tag", tag)
    names = {"start": "dialogue_on_start", "done": "dialogue_on_complete", "wp": "waypoint_tag", "count": "count", "tip": "tip_on_complete", "flags": "set_story_flags", "secret_off": "secret_rule_off", "open_map": "open_map_on_complete",
             "arrive": "open_map_arrival_tag", "night": "night", "lamps_out": "lamps_out", "tracked": "tracked", "wait": "wait_seconds", "tp": "teleport_player_to", "when": "complete_when_player_is"}
    for k, v in kw.items():
        if k == "cutscene":
            if eal.does_asset_exist(CS + v): o.set_editor_property("cutscene", eal.load_asset(CS + v))
            else: print("   cutscene not built yet:", v)
        else: o.set_editor_property(names[k], unreal.Text(v) if k == "tip" else v)
    return o
STEPS = [
 obj("", T.WAIT, "", wait=1.0, open_map="OpenWorldMap", arrive="M10_ParkArrive", secret_off=True, night=True),
 obj("", T.CUTSCENE, "M10_Collector", start="M10_Collector", cutscene="LS_M10_Collector", secret_off=True, night=True, open_map="FentonWorks", arrive="M6_Morning"),
 obj("Go downstairs", T.REACH_AREA, "M10_Downstairs", start="M10_Wake"),                                                                   # checkpoint 1: waking up
 obj("Talk to Jazz", T.INTERACT, "M10_Jazz", done="M10_Jazz"),
 obj("Talk to Dad", T.INTERACT, "M10_Dad", done="M10_Kitchen", tip="Carrying: pick a crate up with Interact and walk it to the marked spot. You cannot fly or go ghost while carrying."),
 obj("Carry the three crates from the lab to the front door", T.CUSTOM, "M10_Crate", count=3, done="M10_CratesDone"),
 obj("", T.PLAY_DIALOGUE, "M10_Phone"),
 obj("Head out to meet Sam and Tucker", T.REACH_MAP, "OpenWorldMap", tip="Something is hunting ghosts. While you are Phantom outdoors the TRACKED meter fills. Stay human, or get indoors, to shake it off."),   # checkpoint 2: leaving the house
 obj("Walk to the Nasty Burger", T.REACH_AREA, "M10_Ambush", start="M10_Sense", tracked=True),
 obj("", T.CUTSCENE, "M10_FirstShot", start="M10_FirstShot", cutscene="LS_M10_FirstShot", secret_off=True),
 obj("Survive the hunter", T.CUSTOM, "M10_Skirmish", done="M10_SkirmishEnd", secret_off=True, tip="Caught in a net? Go intangible to slip out, or hold Interact to tear free."),      # checkpoint 3: the first ambush
 obj("Meet Sam and Tucker at the Nasty Burger", T.REACH_MAP, "NastyBurger", wp="WP_ToNastyBurger", tracked=True),
 obj("Talk to Sam and Tucker", T.INTERACT, "M10_Booth", done="M10_Booth", flags=["M10_HunterPing"], tip="Skulker has left five snares around town. Disarming them as Danny Fenton is optional: each one makes tonight's flood lamps last longer."),
 obj("Head back outside", T.REACH_MAP, "OpenWorldMap"),
 obj("Go home: Dad is waiting by the van", T.REACH_AREA, "M10_Van", tracked=True),
 obj("Get in the van", T.INTERACT, "M10_VanDoor", night=True),                                                                               # checkpoint 4: dusk, before the ride
 obj("", T.CUTSCENE, "M10_VanRide", start="M10_VanRide", cutscene="LS_M10_VanRide", secret_off=True, night=True, tp="M10_ParkArrive"),
 obj("Start the generator", T.INTERACT, "M10_GenStart", start="M10_Setup1", night=True),
 obj("Try all four flood lamps", T.CUSTOM, "M10_LampTested", count=4, start="M10_Setup2", night=True, tip="Flood lamps stay lit for 20 seconds, then need to cool. A hidden ghost caught in the beam is revealed."),
 obj("Test the net cannon", T.INTERACT, "M10_CannonTest", start="M10_Setup3", done="M10_Sleep", night=True),
 obj("Go ghost where Dad cannot see you", T.CUSTOM, "M10_WentGhost", start="M10_Walkie", when="GoneGhost?", night=True),
 obj("", T.CUTSCENE, "M10_HuntIsOn", start="M10_HuntIsOn", cutscene="LS_M10_HuntIsOn", secret_off=True, night=True, lamps_out=True),
 obj("Defeat Skulker", T.CUSTOM, "M10_Skulker", secret_off=True, night=True, lamps_out=True),                                                  # checkpoint 5: the boss; checkpoint 6 is saved when Jack is freed
 obj("Capture Skulker with the thermos", T.INTERACT, "M10_SkulkerCapture", done="M10_Captured", secret_off=True, night=True, lamps_out=True),
 obj("", T.CUTSCENE, "M10_Trophy", start="M10_Trophy", cutscene="LS_M10_Trophy", secret_off=True, night=True, flags=["GhostSenseOn"]),
 obj("Go home", T.REACH_MAP, "FentonWorks", start="M10_Morning", wp="WP_ToFentonWorks"),
 obj("Send Skulker back through the Ghost Portal", T.INTERACT, "M10_Portal", done="M10_Portal"),
 obj("", T.PLAY_DIALOGUE, "M10_Tucker"),
 obj("Read the invitation on the kitchen table", T.INTERACT, "M10_Invite", done="M10_Invite"),
]
P10 = "/Game/Missions/Act1/DA_M10_TheHunter"; m10 = eal.load_asset(P10)
m10.set_editor_property("title", unreal.Text("Open Season")); m10.set_editor_property("objectives", STEPS)
print("M10 Open Season: %d steps, saved:" % len(STEPS), eal.save_asset(P10, only_if_is_dirty=False), "| cutscenes attached:", sum(1 for o in m10.get_editor_property("objectives") if o.get_editor_property("type") == T.CUTSCENE and not o.get_editor_property("cutscene").is_null()) if hasattr(STEPS[1].get_editor_property("cutscene"), "is_null") else "?")
m = eal.load_asset("/Game/Missions/Act1/DA_M9_LunchIsServed"); chain = []
while m and len(chain) < 5: chain.append(str(m.get_editor_property("mission_id"))); m = m.get_editor_property("next_mission")
print("chain from M9:", " > ".join(chain))
