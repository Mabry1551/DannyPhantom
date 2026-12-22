"""Road Trip: mission M12, the reunion at Vlad's castle, built from the design plan's "Bitter Reunions" script.

Run this ONCE, in the editor, with no unsaved map changes (compile the game first: it needs the new DPPlasmiusDuel).
It does everything in one go and is safe to run again:
  1. adds the dialogue lines (scenes RT_...),
  2. makes the new Wisconsin map (road stop, highway, estate drive, castle front) out of stand-in shapes,
  3. opens Wisconsin, VladsMansion, FentonWorks and OpenWorldMap in turn and places this mission's pieces in each,
  4. builds five cutscenes in /Game/Cinematics/Act2,
  5. sets the steps of the mission (the asset stays DA_M12_TheReunion, so M11 still leads into it).
Only things in the folders "Wisconsin", "M12 Set" and "Missions/M12" are rebuilt or moved. Nothing else is removed.
One map failing does not stop the others; the summary at the end says what worked."""
import math, os, random, sys, importlib, traceback, unreal
_saved = unreal.Paths.project_saved_dir() + "ClaudeBridge/lib"; _tools = unreal.Paths.project_dir() + "Tools/ClaudeBridgeLib"
for _p in (_tools, _saved):                      # the Saved copy wins when both have the helpers
    if os.path.isfile(os.path.join(_p, "cine.py")) and _p not in sys.path: sys.path.insert(0, _p)
import cine; importlib.reload(cine)
import blockout; importlib.reload(blockout)
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
if not hasattr(unreal, "DPPlasmiusDuel"): raise RuntimeError("Compile the game first: the Plasmius fight code (DPPlasmiusDuel) is not in this editor yet.")
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map changes: save or discard them first"
T = unreal.DPObjectiveType; CS = "/Game/Cinematics/Act2/"; MAT = "/Game/Materials/Placeholder/MI_PH_"; MID = "M12"; F = "Missions/M12"
MAPS = {"Wisconsin": "/Game/ThirdPerson/Maps/Wisconsin/Wisconsin", "VladsMansion": "/Game/ThirdPerson/Maps/VladsMansion/VladsMansion",
        "FentonWorks": "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks", "OpenWorldMap": "/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap"}
w = None; acts = {}; done = []

# ------------------------------------------------------------------ dialogue
# From the design plan as written, except: RT_Home 2 and 3 (changed, the castle is in Wisconsin now, not moved to town),
# RT_Call, RT_RoadStop, RT_RoadDone and RT_OddBookcase (new, the plan has no lines for those beats), and RT_BallStart 1
# (single quote marks inside the line, so the table reads it safely).
D = {
 "RT_Call": [("Maddie", "(phone) Danny, come home, sweetie. Your father has had the RV packed since dawn."), ("Danny", "On my way, Mom.")],
 "RT_Home": [("Jack", "Vladdie! My old college buddy is throwing a reunion, and we're invited!"),
             ("Maddie", "Vlad Masters. A whole castle, out in Wisconsin? That's... a lot."),
             ("Jazz", "Rich people don't buy houses. They buy zip codes.")],
 "RT_RoadStop": [("Jack", "Rest stop! Ten minutes, Fentons. Nobody leaves Wisconsin without cheese curds."),
                 ("Jazz", "Nine hours in an RV that smells like ectoplasm. I'm getting some air."),
                 ("Danny", "(thinking) My ghost sense. All the way out here?")],
 "RT_RoadDone": [("Danny", "Three ghosts at a rest stop in the middle of nowhere. Something out here is pulling them in.")],
 "RT_Vlad": [("Vlad", "Jack. And the lovely Maddie. You haven't aged a day, my dear."), ("Jack", "V-Man! Still the same old Vlad!"),
             ("Vlad", "And this must be Daniel. I've heard so much about you. More than you'd think."),
             ("Danny", "(thinking) Why did my ghost sense just go off at a party?")],
 "RT_OddPortraits": [("Danny", "Okay, one painting of my mom is weird. Twelve is a gallery.")],
 "RT_OddTrophies": [("Danny", "A whole room of ghost-hunting gear, and none of it has been used.")],
 "RT_OddBookcase": [("Danny", "There's a cold draft coming from behind this bookcase. Bookcases shouldn't have weather.")],
 "RT_Lab": [("Danny", "You know, Vlad's not the only one with a ghost portal."),
            ("Tucker", "(phone) Whoa. My readings just jumped. Whatever that thing is, it's leaking, Danny. Just like yours.")],
 "RT_Fight": [("Vlad", "You underestimate me."), ("Vlad", "Your powers are no match for mine.")],
 "RT_Reveal": [("Vlad", "Twenty years, Daniel. Twenty years with these powers. You've had them for a month."), ("Danny", "Vlad? You're half-ghost too?"),
               ("Vlad", "Thanks to your father's little accident in college. He gave me these powers, and he took the woman I loved."),
               ("Vlad", "So here is my offer. Let me teach you. Let me be the father he never could be."),
               ("Vlad", "Together, we get rid of Jack, and your mother and you come to live with me."),
               ("Danny", "I will never join you."), ("Vlad", "Pity. Then I'll start with the oaf himself.")],
 "RT_BallStart": [("Jack", "And then I said, 'Vlad, what's the worst that could happen?' Ha! Good times."), ("Vlad", "Try this on for size."),
                  ("Danny", "Hope you don't mind if I butt in.")],
 "RT_Truce": [("Danny", "Here's the deal, Vlad. You leave my dad alone, or my mom finds out who you really are."),
              ("Vlad", "You wouldn't. You'd have to tell her what YOU are."), ("Danny", "Try me."),
              ("Vlad", "Very well, Daniel. A truce. For now. This is far from over.")],
 "RT_Leave": [("Jack", "What a guy! We should do this every year!")],
 "RT_End": [("Danny", "Vlad's got a lot to answer for. All right.")],
 "RT_Phone": [("Sam", "(phone) So the richest man in town is a half-ghost who hates your dad and loves your mom."),
              ("Danny", "And he knows my secret. And I know his. Great.")],
}
def row(key, who, line): return '%s,"%s","None","%s","0.000000","None"' % (key, who, line)
def secs(line): return max(2.5, min(9.0, 1.5 + 0.055 * len(line)))
def scene_len(key): return sum(secs(l) for _, l in D[key])
def marks(key):
    t = 0.0; out = []
    for _, l in D[key]: out.append(t); t += secs(l)
    return out + [t]
def add_dialogue():
    assert not any('"' in l for lines in D.values() for _, l in lines), "a line has a double quote mark in it"
    dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue"); before = dt.export_to_csv_string().splitlines()
    have = {l.split(",")[0] for l in before}
    add = [row("%s_%d" % (k, i + 1), who, line) for k, lines in D.items() for i, (who, line) in enumerate(lines) if "%s_%d" % (k, i + 1) not in have]
    if add:
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add)); after = dt.export_to_csv_string().splitlines()
        if after[:len(before)] != before or len(after) != len(before) + len(add):
            unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
        print("dialogue rows added:", len(add), eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))
    else: print("dialogue rows: all there already")

# ------------------------------------------------------------------ helpers
def open_map(name):
    global w, acts
    if not les.load_level(MAPS[name]): raise RuntimeError("could not open " + MAPS[name])
    w = ues.get_editor_world(); assert w.get_name() == name, w.get_name()
    acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
def spawn(cls, label, loc, yaw=0.0, folder=F):
    a = acts.get(label) or eas.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(0, 0, yaw))
    a.set_actor_label(label); a.set_actor_location(unreal.Vector(*loc), False, False); a.set_actor_rotation(unreal.Rotator(0, 0, yaw), False); a.set_folder_path(folder); acts[label] = a
    return a
def trigger(label, tag, loc, ext):
    t = spawn(unreal.DPObjectiveTrigger, label, loc); t.set_editor_property("objective_tag", tag); t.get_editor_property("box").set_box_extent(unreal.Vector(*ext)); return t
def talk(label, tag, loc, prompt, radius=280.0, person=True, step_only=True, prop=None):
    p = spawn(unreal.DPInteractPoint, label, loc); p.set_editor_property("only_during_missions", [MID])
    c = p.get_components_by_class(unreal.DPInteractableComponent)[0]
    for k, v in (("interact_tag", tag), ("prompt_text", unreal.Text(prompt)), ("interact_radius", radius), ("only_during_objective", step_only), ("not_as_ghost", person)): c.set_editor_property(k, v)
    if prop:
        shape, mat, scale = prop; pc = p.get_editor_property("prop"); pc.set_static_mesh(eal.load_asset("/Engine/BasicShapes/" + shape)); pc.set_material(0, eal.load_asset(MAT + mat)); pc.set_editor_property("relative_scale3d", unreal.Vector(*scale))
    return p
def point(label, tag, loc, yaw=0.0):
    t = spawn(unreal.TargetPoint, label, loc, yaw); t.tags = [tag]; return t
def wave(label, tag, loc, ext, count, scale=1.0, health=1.0, indoor=False, outdoor=False, leash=0.0):
    v = spawn(unreal.DPGhostWave, label, loc)
    for k, val in (("wave_tag", tag), ("ghost_class", GHOST_CLASS), ("ghost_count", count), ("indoor_flight", indoor), ("outdoor_skirmish", outdoor), ("leash_radius", leash), ("boss", False), ("health_scale", health), ("ghost_scale", scale)):
        v.set_editor_property(k, val)
    v.get_editor_property("area").set_box_extent(unreal.Vector(*ext)); return v
def floor_z(x, y, z_from, z_to):
    h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, z_from), unreal.Vector(x, y, z_to), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
    return h.to_tuple()[4].z if h else None

TOWN_FLAG = "VladInAmity"      # not set by any mission yet: a later one sets it when Vlad moves to Amity Park, and the town's mansion door opens
def level_door(d, level, arrive, prompt, flag=None, locked=None):
    d.modify(); d.set_editor_property("level_name", level); d.set_editor_property("arrival_location", arrive)
    if flag: d.set_editor_property("required_story_flag", flag); d.set_editor_property("locked_prompt", unreal.Text(locked))
    i = d.get_editor_property("interactable"); i.set_editor_property("prompt_text", unreal.Text(prompt)); i.set_editor_property("interact_radius", 260.0)
AR = unreal.AssetRegistryHelpers.get_asset_registry()
def find_bp(name, root, fallback):
    return next((str(a.package_name) for a in AR.get_assets_by_path(root, recursive=True) if str(a.asset_name) == name), fallback)
BP = {"Jack": find_bp("BP_Jack", "/Game/Characters", "/Game/Characters/Jack/JackFenton/BP_Jack"), "Maddie": find_bp("BP_Maddie", "/Game/Characters", "/Game/Characters/Maddie/MaddieFenton/BP_Maddie"),
      "Jazz": find_bp("BP_Jazz", "/Game/Characters", "/Game/Characters/Jazz/BP_Jazz"), "Guest": "/Game/Characters/NPCs/Citizens/BP_Citizen_3", "Plasmius": find_bp("BP_Plasmius", "/Game/AI", "/Game/AI/Evil/VladMasters/BP_Plasmius")}
GHOST_CLASS = eal.load_blueprint_class("/Game/AI/Evil/GenericGhost/BP_GenericGhost")
FEN, PHA, DS = "/Game/Characters/danny/DannyFenton/DannyFenton1", "/Game/Characters/danny/DannyPhantom/DannyPhantom", 0.7212
def parts(who):
    """The model of one of the cast: (mesh, where it sits in the body, its turn, its size), from the character's own Blueprint."""
    m = unreal.get_default_object(eal.load_blueprint_class(BP[who])).mesh
    return m.get_skeletal_mesh_asset(), m.get_editor_property("relative_location"), m.get_editor_property("relative_rotation"), m.get_editor_property("relative_scale3d")
def find_anim(who, words):
    """An animation for one of the cast: looked for beside the model, then beside the Blueprint, and only taken if it is made for that model's skeleton."""
    if who == "Guest": return blockout.IDLE
    mesh = parts(who)[0]
    def fits(a):
        try: return a.get_editor_property("skeleton") == mesh.get_editor_property("skeleton")
        except Exception: return True
    roots = []
    for folder in (mesh.get_path_name().rsplit("/", 1)[0], BP[who].rsplit("/", 1)[0]):
        for root in (folder, folder.rsplit("/", 1)[0]):
            if root.count("/") >= 3 and root not in roots: roots.append(root)      # never a whole top folder such as /Game/Characters
    for root in roots:
        names = [p.split(".")[0] for p in eal.list_assets(root, recursive=True)]
        for wd in words:
            for p in names:
                n = p.rsplit("/", 1)[1].lower()
                if wd in n and "montage" not in n:
                    a = eal.load_asset(p)
                    if isinstance(a, unreal.AnimSequence) and fits(a): return a
    return None
def cast(label, who, loc, yaw, tags=(), gone_after=None, leave_to=None):
    """One of the family (or a guest standing in for Vlad Masters) as a story character, in this mission only."""
    mesh, rl, rr, rs = parts(who)
    a = spawn(unreal.DPStoryNPC, label, loc, yaw)
    m = a.get_editor_property("mesh"); m.set_skeletal_mesh_asset(mesh)
    m.set_editor_property("relative_location", unreal.Vector(rl.x, rl.y, rl.z)); m.set_editor_property("relative_rotation", rr); m.set_editor_property("relative_scale3d", rs)
    idle = find_anim(who, ("idle",))
    if idle: a.set_editor_property("idle_animation", idle)
    walk = find_anim(who, ("walk",)) if who != "Guest" else blockout.WALK
    if walk: a.set_editor_property("walk_animation", walk)
    a.set_editor_property("only_during_missions", [MID]); a.tags = list(tags)
    if gone_after: a.set_editor_property("gone_after_story_flag", gone_after)
    if leave_to: a.set_editor_property("leave_to_tag", leave_to)
    i = a.get_editor_property("interactable"); i.set_editor_property("interact_tag", "NoTalk"); i.set_editor_property("only_during_objective", True)
    return a
def mesh_path(who):
    mesh, _, _, rs = parts(who); return mesh.get_path_name().split(".")[0], rs.x
MY = cine.MESH_YAW
def face(frm, to): return cine.look((frm[0], frm[1], 0), (to[0], to[1], 0))[0] + MY
def stand(S, b, pos, yaw, t0=0.0, t1=None): S.transform(b, [(t0, *pos, yaw, 0), (t1 or S.T, *pos, yaw, 0)])
def try_anim(S, b, path, t0, t1):
    if path and eal.does_asset_exist(path):
        try: S.anim(b, path, t0, t1)
        except Exception as ex: print("   anim skipped:", path.split("/")[-1], str(ex)[:60])
def idle_path(who):
    a = find_anim(who, ("idle",)); return a.get_path_name().split(".")[0] if a else None
def scene(label, fn):
    """A cutscene that fails to build is skipped: its step then plays its lines without pictures."""
    try: fn(); done.append("cutscene " + label)
    except Exception: print("   CUTSCENE NOT BUILT:", label); print(traceback.format_exc()[-900:])
def line_cuts(S, key, who_cams, t_off=0.0):
    """One camera per speaker, cutting on each line. who_cams: {speaker: (pos, target, focal)}; '*' is the fallback."""
    m = marks(key); shots = []
    for i, (who, _) in enumerate(D[key]):
        pos, target, focal = who_cams.get(who) or who_cams["*"]
        t0 = t_off + m[i]; t1 = t_off + m[i + 1] if i + 1 < len(D[key]) else S.T
        shots.append(S.shot("Cam %d %s" % (i + 1, who), pos, target, t0 if i else t_off, t1, focal))
    return shots

# ------------------------------------------------------------------ the new map: Wisconsin (stand-in shapes)
RS = (-4300.0, -1900.0)          # the RV at the road stop
PICNIC = (-5650.0, -1750.0)      # where the family stretch their legs
GATE_X = 3000.0                  # the estate drive runs north along this line
DOOR = (3000.0, 10000.0)         # the castle's front doors
def make_wisconsin():
    global w, acts
    if eal.does_asset_exist(MAPS["Wisconsin"]): les.load_level(MAPS["Wisconsin"])
    else:
        assert les.new_level_from_template(MAPS["Wisconsin"], "/Engine/Maps/Templates/Template_Default")
        for a in list(eas.get_all_level_actors()):
            if isinstance(a, (unreal.StaticMeshActor, unreal.PlayerStart)): eas.destroy_actor(a)      # the template's own floor and start
    w = ues.get_editor_world(); assert w.get_name() == "Wisconsin", w.get_name()
    w.get_world_settings().set_editor_property("default_game_mode", eal.load_blueprint_class("/Game/ThirdPerson/Blueprints/BP_ThirdPersonGameMode"))
    b = blockout.Build("Wisconsin", 0.0); rnd = random.Random(1212)
    X0, X1, Y0, Y1 = -9000.0, 9000.0, -6000.0, 13500.0
    G = "Ground"
    b.box("Ground", X0 - 600, X1 + 600, Y0 - 600, Y1 + 600, -400, 0, "Green", G)
    b.box("Highway", X0, X1, -3450, -2550, 0, 2, "Asphalt", G, collide=False)
    for x in range(int(X0) + 300, int(X1), 900): b.box("Highway Line", x, x + 380, -3008, -2992, 2, 3, "Yellow", G, shadow=False, collide=False)
    b.box("Road Stop Lot", -6700, -3200, -2550, -450, 0, 3, "Asphalt", G, collide=False)
    b.box("Estate Road", GATE_X - 300, GATE_X + 300, -2550, 8300, 0, 2, "Asphalt", G, collide=False)
    b.cyl("Forecourt", GATE_X, 8900, 0, 3, 2000, "Concrete", G, collide=False)
    # unseen walls so nobody leaves the map (they also stop a flying ghost boy)
    for name, x0, x1, y0, y1, z0, z1 in (("West", X0 - 100, X0, Y0, Y1, 0, 5000), ("East", X1, X1 + 100, Y0, Y1, 0, 5000), ("South", X0, X1, Y0 - 100, Y0, 0, 5000),
                                         ("North", X0, X1, Y1, Y1 + 100, 0, 5000), ("Sky", X0, X1, Y0, Y1, 5000, 5100)):
        b.box("Limit " + name, x0, x1, y0, y1, z0, z1, "Glass", "Limits", shadow=False, hidden=True)
    # --- the road stop: a diner, a gas canopy, picnic tables, the family RV
    R = "Road Stop"
    b.box("Diner", -6300, -5000, -1150, -520, 0, 420, "Brick", R); b.box("Diner Roof", -6380, -4920, -1230, -440, 420, 450, "Metal", R)
    b.box("Diner Windows", -6200, -5350, -1160, -1150, 120, 300, "Glass", R, collide=False); b.box("Diner Door", -5250, -5130, -1160, -1150, 0, 250, "Door", R, collide=False)
    b.box("Diner Awning", -6300, -5000, -1400, -1150, 330, 345, "Curtain", R, collide=False)
    b.cyl("Cheese Sign Pole", -4750, -700, 0, 700, 30, "Metal", R); b.box("Cheese Sign", -4900, -4600, -740, -660, 700, 950, "Yellow", R, collide=False)
    for x in (-5400, -5150): b.cyl("Bin Behind The Diner", x, -330, 0, 110, 70, "Green", R)
    b.box("Crates Behind The Diner", -6100, -5800, -420, -260, 0, 140, "Desk", R)
    b.box("Gas Canopy", -4200, -3500, -1350, -800, 420, 450, "White", R)
    for x in (-4100, -3600):
        for y in (-1250, -900): b.cyl("Canopy Post", x, y, 0, 420, 24, "Metal", R)
    for x in (-3950, -3750): b.box("Gas Pump", x - 30, x + 30, -1110, -1040, 0, 170, "Curtain", R)
    for px, py in ((PICNIC[0], PICNIC[1]), (PICNIC[0] - 450, PICNIC[1] + 250)):
        b.table("Picnic Table", px, py, 200, 90, folder=R)
        for dy in (-80, 80): b.at("Picnic Bench", px, py + dy, 0, 200, 30, 44, "Desk", R)
    for x, y in ((-6500, -2300), (-5200, -2350), (-3500, -2300), (-3400, -700)):
        b.cyl("Lot Lamp Post", x, y, 0, 520, 16, "Metal", R); b.ball("Lot Lamp", x, y, 535, 60, "Yellow", R, collide=False).tags = ["DP_NightLamp"]
    def rv(prefix, cx, cy, folder, tags=()):
        """The Fenton RV as boxes, nose toward +x. Every piece carries the tags (the cutscenes hide pieces tagged DP_RV)."""
        made = [b.box(prefix, cx - 450, cx + 450, cy - 150, cy + 150, 50, 360, "Metal", folder), b.box(prefix + " Stripe", cx - 452, cx + 452, cy - 152, cy + 152, 150, 190, "Green", folder, collide=False),
                b.box(prefix + " Windshield", cx + 440, cx + 456, cy - 130, cy + 130, 210, 330, "Glass", folder, collide=False), b.box(prefix + " Roof Rack", cx - 300, cx + 100, cy - 90, cy + 90, 360, 385, "Chalkboard", folder),
                b.cyl(prefix + " Dish Post", cx - 100, cy, 385, 450, 14, "Metal", folder, collide=False), b.ball(prefix + " Ghost Dish", cx - 100, cy, 480, 90, "Green", folder, collide=False)]
        for dx in (-300, 300):
            for dy in (-150, 150): made.append(b.ball(prefix + " Wheel", cx + dx, cy + dy, 50, 100, "Asphalt", folder, collide=False))
        for a in made: a.tags = list(tags)
    rv("Fenton RV (road stop)", RS[0], RS[1], R + "/RV")
    # --- farm country across the highway
    B = "Farm"
    b.box("Barn", -1700, -500, -5500, -4700, 0, 520, "Brick", B); b.box("Barn Roof", -1760, -440, -5560, -4640, 520, 560, "Metal", B); b.box("Barn Door", -1250, -950, -4706, -4698, 0, 380, "White", B, collide=False)
    b.cyl("Silo", -200, -5100, 0, 950, 420, "Metal", B); b.ball("Silo Cap", -200, -5100, 950, 420, "Metal", B)
    for i in range(9): b.cyl("Hay Bale", -2600 + i * 260 + rnd.uniform(-60, 60), -4500 + rnd.uniform(-250, 250), 0, 130, 160, "Yellow", B)
    for x in range(-8600, 8601, 400): b.cyl("Fence Post", x, -3900, 0, 120, 14, "Bark", B, collide=False)
    b.box("Fence Rail", -8600, 8600, -3906, -3894, 80, 92, "Bark", B, collide=False)
    # --- the estate: a wall with a gate, the long drive with lamps, the castle front
    E = "Estate"
    for x0, x1 in ((-2500.0, GATE_X - 420), (GATE_X + 420, 8500.0)): b.box("Estate Wall", x0, x1, 2970, 3030, 0, 320, "Brick", E)
    for x in (GATE_X - 420, GATE_X + 420): b.cyl("Gate Pillar", x, 3000, 0, 460, 160, "Concrete", E); b.ball("Gate Pillar Ball", x, 3000, 500, 120, "Yellow", E, collide=False)
    b.box("Gate Arch", GATE_X - 500, GATE_X + 500, 2960, 3040, 560, 640, "Metal", E, collide=False); b.box("Gate Plaque", GATE_X - 120, GATE_X + 120, 2950, 2960, 570, 630, "Yellow", E, collide=False)
    for y in range(3700, 8200, 900):
        for x in (GATE_X - 440, GATE_X + 440): b.cyl("Drive Lamp Post", x, y, 0, 360, 14, "Metal", E); b.ball("Drive Lamp", x, y, 375, 55, "Yellow", E, collide=False).tags = ["DP_NightLamp"]
    b.cyl("Fountain", GATE_X, 8900, 0, 70, 460, "Concrete", E); b.cyl("Fountain Stem", GATE_X, 8900, 70, 230, 50, "Concrete", E); b.ball("Fountain Top", GATE_X, 8900, 260, 110, "Glass", E, collide=False)
    C = "Castle"; cx0, cx1, cy0, cy1 = 1200.0, 4800.0, DOOR[1], 11800.0
    b.box("Castle", cx0, cx1, cy0, cy1, 0, 1500, "Concrete", C); b.box("Castle Keep", 2400, 3600, 10600, cy1, 1500, 2300, "Concrete", C)
    for x, y in ((cx0, cy0), (cx1, cy0), (cx0, cy1), (cx1, cy1)):
        b.cyl("Castle Tower", x, y, 0, 2300, 900, "Concrete", C); b.box("Castle Tower Roof", x - 520, x + 520, y - 520, y + 520, 2300, 3000, "Curtain", C, shape="Cone", collide=False)
    for x in range(1750, 4300, 300): b.box("Battlement", x, x + 150, cy0, cy0 + 80, 1500, 1620, "Concrete", C, collide=False)
    b.box("Castle Doors", DOOR[0] - 200, DOOR[0] + 200, cy0 - 16, cy0, 0, 520, "Door", C); b.box("Castle Door Frame", DOOR[0] - 240, DOOR[0] + 240, cy0 - 12, cy0, 0, 570, "Trim", C, collide=False)
    for i in range(3): b.box("Castle Step", DOOR[0] - 500 + i * 60, DOOR[0] + 500 - i * 60, cy0 - 300 + i * 100, cy0, i * 20, (i + 1) * 20, "Concrete", C)
    for x in (1750, 2250, 3750, 4250):
        for z in (350, 950): b.box("Castle Window", x - 90, x + 90, cy0 - 10, cy0, z, z + 260, "Glass", C, collide=False)
    for x in (2550, 3450): b.box("Green And Gold Banner", x - 100, x + 100, cy0 - 14, cy0 - 8, 600, 1300, "Green", C, collide=False); b.box("Banner Stripe", x - 30, x + 30, cy0 - 18, cy0 - 14, 600, 1300, "Yellow", C, collide=False)
    for x in (DOOR[0] - 330, DOOR[0] + 330): b.cyl("Door Lamp Post", x, cy0 - 330, 0, 300, 14, "Metal", C); b.ball("Door Lamp", x, cy0 - 330, 315, 55, "Yellow", C, collide=False).tags = ["DP_NightLamp"]
    rv("Fenton RV (castle)", GATE_X + 750.0, 8850.0, E + "/RV", ("DP_RV",))
    # --- pines everywhere that is not road, lot, drive, forecourt or castle
    def clear_of(x, y):
        return not (-3700 < y < -2350 or (-6900 < x < -3000 and -2700 < y < -460) or (GATE_X - 700 < x < GATE_X + 700 and -2700 < y < 9200) or math.hypot(x - GATE_X, y - 8900) < 1500
                    or (cx0 - 800 < x < cx1 + 800 and cy0 - 700 < y < cy1 + 700) or (-2000 < x < 200 and -5800 < y < -4300) or (abs(y - 3000) < 200 and -2600 < x < 8600) or (x < -2700 and -4800 < y < -4100))
    pine = eal.load_asset("/Game/Environment/Trees/SM_Tree_Pine"); trees = 0
    if pine:
        pb = pine.get_bounds(); foot = pb.box_extent.z - pb.origin.z
        for _ in range(900):
            if trees >= 220: break
            x, y = rnd.uniform(X0 + 300, X1 - 300), rnd.uniform(Y0 + 300, Y1 - 300)
            if not clear_of(x, y): continue
            s = rnd.uniform(1.0, 1.9); a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, foot * s - 8), unreal.Rotator(0, 0, rnd.uniform(0, 360)))
            a.static_mesh_component.set_static_mesh(pine); a.set_actor_scale3d(unreal.Vector(s, s, s)); a.set_actor_label("Wisconsin Pine"); a.set_folder_path("Wisconsin/Pines"); trees += 1
    # --- arrival points
    for label, tag, loc, yaw in (("Wisconsin Arrival (road stop)", "Spawn_1", (RS[0], RS[1] + 420.0, 130.0), 180.0), ("Wisconsin Arrival (castle)", "Spawn_Castle", (DOOR[0], DOOR[1] - 700.0, 130.0), 90.0)):
        ps = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(*loc), unreal.Rotator(0, 0, yaw)); ps.set_editor_property("player_start_tag", tag); ps.set_actor_label(label); ps.set_folder_path("Wisconsin/Travel")
    print("Wisconsin: stand-in pieces %d, pines %d | save_map:" % (b.n, trees), unreal.EditorLoadingAndSavingUtils.save_map(w, MAPS["Wisconsin"]))
    acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}

def do_wisconsin():
    make_wisconsin()
    # the road stop: the family at the picnic table, ghosts at the RV, the door back into the RV
    point("M12 Road Stop Arrive", "M12_RoadStop", (RS[0], RS[1] + 420.0, 100.0), 180.0)
    point("M12 RV Spot (the family walk here)", "M12_RVSpot", (RS[0] + 100.0, RS[1] + 260.0, 100.0))
    for who, dx, dy in (("Jack", -160.0, 150.0), ("Maddie", 60.0, 170.0), ("Jazz", 200.0, -190.0)):
        pos = (PICNIC[0] + dx, PICNIC[1] + dy); cast("M12 %s (road stop)" % who, who, (pos[0], pos[1], 92.0), cine.look((*pos, 0), (PICNIC[0], PICNIC[1], 0))[0], ("DP_" + who,), gone_after="M12_LeftRoadStop", leave_to="M12_RVSpot")
    wave("M12 Road Stop Ghosts", "M12_RoadGhosts", (RS[0], RS[1], 380.0), (520, 380, 120), 3, outdoor=True, leash=2600.0)
    talk("M12 RV Door (road stop)", "M12_RVBoard", (RS[0] + 100.0, RS[1] + 230.0, 110.0), "Get back in the RV", radius=380.0, person=True)
    # the castle: where the cutscene leaves Danny, and the way in
    point("M12 Forecourt", "M12_Forecourt", (DOOR[0], DOOR[1] - 750.0, 100.0), 90.0)
    trigger("M12 Castle Door", "M12_CastleDoor", (DOOR[0], DOOR[1] - 140.0, 160.0), (320, 160, 220))
    # the castle's front doors, both ways: walking out of the party and back in stays in Wisconsin
    level_door(spawn(unreal.DPLevelDoor, "Castle Front Doors (into the mansion)", (DOOR[0], DOOR[1] - 60.0, 160.0), -90.0), "VladsMansion", "Spawn_1", "Go into the castle")

    def arrival():
        DRIVE = 5.0; m = [DRIVE + t for t in marks("RT_Vlad")]; S = cine.Scene("LS_M12_Arrival", m[-1] + 1.0, CS[:-1])
        car = S.prop("RV", "Cube", MAT + "Metal"); S.transform(car, [(0.0, GATE_X, 3600.0, 205.0, 90.0, 0), (DRIVE, GATE_X, 8100.0, 205.0, 90.0, 0), (DRIVE + 0.1, GATE_X + 750.0, 8850.0, 205.0, 0.0, 0), (S.T, GATE_X + 750.0, 8850.0, 205.0, 0.0, 0)], scale=(9.0, 3.0, 3.1))
        spots = {"Vlad": (DOOR[0], DOOR[1] - 380.0), "Jack": (DOOR[0] - 110.0, DOOR[1] - 540.0), "Maddie": (DOOR[0] + 110.0, DOOR[1] - 540.0), "Danny": (DOOR[0] + 260.0, DOOR[1] - 640.0), "Jazz": (DOOR[0] - 260.0, DOOR[1] - 640.0)}
        for who in ("Vlad", "Jack", "Maddie", "Jazz", "Danny"):
            mp, sc = (FEN, DS) if who == "Danny" else mesh_path("Guest" if who == "Vlad" else who)
            p = S.person(who, mp, sc); sp = spots[who]; aim = spots["Jack"] if who == "Vlad" else spots["Vlad"]; yaw = face(sp, aim)
            S.transform(p, [(0.0, *cine.AWAY, yaw, 0), (DRIVE - 0.05, *cine.AWAY, yaw, 0), (DRIVE, sp[0], sp[1], 0.0, yaw, 0), (S.T, sp[0], sp[1], 0.0, yaw, 0)])
            try_anim(S, p, idle_path("Guest" if who == "Vlad" else who) if who != "Danny" else "/Game/Characters/danny/DannyFenton/Animations/Breathing_Idle", 0.0, S.T)
        v, d, j = spots["Vlad"], spots["Danny"], spots["Jack"]
        cams = {"Vlad": ((v[0] + 60.0, v[1] - 330.0, 165.0), (v[0], v[1], 150.0), 40.0), "Jack": ((j[0] + 200.0, j[1] + 260.0, 170.0), (j[0], j[1], 150.0), 40.0),
                "Danny": ((d[0] - 120.0, d[1] + 280.0, 160.0), (d[0], d[1], 135.0), 50.0), "*": ((DOOR[0], DOOR[1] - 1100.0, 190.0), (DOOR[0], DOOR[1] - 450.0, 150.0), 28.0)}
        S.cuts([S.shot("Cam 0 the drive at dusk", (GATE_X + 520.0, 3300.0, 330.0), (GATE_X, 7000.0, 500.0), 0.0, DRIVE, 24.0, pos2=(GATE_X + 420.0, 3900.0, 300.0))] + line_cuts(S, "RT_Vlad", cams, DRIVE))
        S.fade([(0.0, 1), (0.8, 0), (S.T - 0.8, 0), (S.T, 1)]); S.save()
    scene("LS_M12_Arrival", arrival)

    def truce():
        S = cine.Scene("LS_M12_Truce", scene_len("RT_End") + 4.0, CS[:-1])
        car = S.prop("RV", "Cube", MAT + "Metal"); S.transform(car, [(0.0, GATE_X, 8100.0, 205.0, 90.0, 0), (S.T, GATE_X, 3900.0, 205.0, 90.0, 0)], scale=(9.0, 3.0, 3.1))
        mp, sc = mesh_path("Guest"); v = S.person("Vlad", mp, sc); vp = (DOOR[0], DOOR[1] - 380.0, 0.0); stand(S, v, vp, face(vp, (GATE_X, 3000.0))); try_anim(S, v, idle_path("Guest"), 0.0, S.T)
        half = S.T * 0.5
        S.cuts([S.shot("Cam 1 Vlad watches them go", (vp[0] + 170.0, vp[1] + 260.0, 215.0), (GATE_X, 6800.0, 180.0), 0.0, half, 30.0),
                S.shot("Cam 2 the RV at the gate", (GATE_X + 480.0, 3300.0, 190.0), (GATE_X, 5200.0, 230.0), half, S.T, 35.0, pos2=(GATE_X + 430.0, 3500.0, 180.0))])
        S.fade([(0.0, 1), (0.8, 0), (S.T - 1.0, 0), (S.T, 1)]); S.save()
    scene("LS_M12_Truce", truce)
    print("Wisconsin: mission pieces placed | save_map:", unreal.EditorLoadingAndSavingUtils.save_map(w, MAPS["Wisconsin"]))

# ------------------------------------------------------------------ Vlad's mansion: the party, the lab, both fights
FZ = -174.0
HALL = (300.0, -500.0)           # open floor of the entrance hall: the first fight
HOVER = (250.0, 3250.0)          # where Plasmius hovers in the ballroom
JACK = (-350.0, 4150.0)          # Jack at the punch bowl
def do_mansion():
    open_map("VladsMansion")
    b = blockout.Build("M12 Set", FZ)             # this mission's own stand-in props; clears and rebuilds only its own folder
    # twelve portraits on the gallery wall (the plan: "a gallery of portraits of Maddie")
    for x in (1560, 1720, 1880, 2260, 2420, 2580, 2740, 2900, 3060, 3460, 3620, 3780):      # between the gallery doors at 2100 and 3300
        b.box("Portrait Of Maddie", x - 55, x + 55, 1262, 1268, 500, 680, "Curtain", "Gallery", collide=False); b.box("Portrait Of Maddie Frame", x - 65, x + 65, 1266, 1272, 490, 690, "Yellow", "Gallery", collide=False)
    # unused ghost-hunting gear in the trophy room, and the suit of hunter armour
    for y in (-3050, -2350, -1700): b.box("Hunting Gear Rack", -960, -880, y - 180, y + 180, 0, 230, "Metal", "Trophy Room"); b.box("Hunting Gear", -880, -862, y - 150, y + 150, 50, 200, "Green", "Trophy Room", collide=False)
    ax, ay = 700.0, -1900.0
    b.cyl("Armour Plinth", ax, ay, 0, 40, 220, "Desk", "Trophy Room")
    armour = b.cyl("Hunter Armour", ax, ay, 40, 190, 80, "Metal", "Trophy Room"); armour.tags = ["M12_Armor"]; armour.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    b.box("Hunter Armour Shoulders", ax - 65, ax + 65, ay - 28, ay + 28, 160, 195, "Metal", "Trophy Room", collide=False); b.ball("Hunter Armour Helmet", ax, ay, 225, 60, "Metal", "Trophy Room", collide=False)
    b.box("Hunter Armour Blaster", ax + 50, ax + 130, ay - 12, ay + 12, 120, 145, "Green", "Trophy Room", collide=False)
    # the bookcase across the lab door: solid to a person, but an intangible ghost walks through it
    case = b.box("Bookcase Over The Lab Door", 2890, 3110, -3790, -3740, 0, 290, "Bark", "Library"); case.static_mesh_component.set_collision_profile_name("BlockAllDynamic")
    for zz in (60, 140, 220): b.box("Bookcase Books", 2900, 3100, -3736, -3732, zz, zz + 50, ("Curtain", "Green", "Yellow")[zz // 80 % 3], "Library", collide=False)
    # the punch bowl Jack stands at
    b.table("Punch Table", JACK[0], JACK[1] + 150.0, 240, 90, folder="Ballroom"); b.ball("Punch Bowl", JACK[0], JACK[1] + 150.0, 100, 60, "Curtain", "Ballroom", collide=False)
    # the mansion's front door used to lead to Amity Park; the castle is in Wisconsin, so it leads to its own forecourt
    for d in [a for a in acts.values() if isinstance(a, unreal.DPLevelDoor) and str(a.get_editor_property("level_name")) in ("OpenWorldMap", "Wisconsin")]:
        level_door(d, "Wisconsin", "Spawn_Castle", "Step outside"); print("mansion front door leads to Wisconsin:", d.get_actor_label())
    # points and people
    point("M12 Mansion Arrive", "M12_MansionArrive", (-700.0, 45.0, FZ + 100.0), 0.0)
    point("M12 Guest Exit", "M12_GuestExit", (-900.0, 45.0, FZ + 100.0))
    point("M12 Duel Hall", "M12_DuelHall", (HALL[0], HALL[1], FZ + 220.0))
    point("M12 Duel Ballroom", "M12_DuelBallroom", (HOVER[0], HOVER[1], FZ + 380.0))
    jack = cast("M12 Jack (ballroom)", "Jack", (JACK[0], JACK[1], FZ + 92.0), 90.0, ("M12_Jack", "DP_Jack"))
    ji = jack.get_editor_property("interactable")
    for k, v in (("interact_tag", "M12_JackGo"), ("prompt_text", unreal.Text("Tell Dad it's time to go")), ("interact_radius", 320.0), ("only_during_objective", True)): ji.set_editor_property(k, v)
    cast("M12 Maddie (dining room)", "Maddie", (2150.0, 2700.0, FZ + 92.0), 0.0, ("DP_Maddie",)); cast("M12 Jazz (dining room)", "Jazz", (2150.0, 2950.0, FZ + 92.0), 0.0, ("DP_Jazz",))
    cast("M12 Vlad Masters (stand-in)", "Guest", (250.0, 5650.0, FZ + 92.0), -90.0, ("KnowsSecret", "NoOvershadow", "DP_Vlad"), gone_after="M12_BatsOut")
    for name, a0, a1, n, look_at in (("Hall Guests", (-300.0, -950.0), (900.0, -950.0), 4, "M12_DuelHall"), ("Ballroom Guests", (-450.0, 2350.0), (850.0, 2350.0), 5, "M12_DuelBallroom"), ("Dining Guests", (3150.0, 2700.0), (3150.0, 4500.0), 4, "M12_DuelBallroom")):
        g = b.people(name, a0, a1, n, look_at)
        for k, v in (("show_only_during_missions", [MID]), ("flee_on_story_flag", "M12_BatsOut"), ("flee_to_tag", "M12_GuestExit")):
            try: g.set_editor_property(k, v)
            except Exception as ex: print("   guests:", k, "not set:", str(ex)[:70])
    # the three odd things, the lab and its portal
    talk("M12 Portraits", "M12_OddPortraits", (2650.0, 1130.0, FZ + 520.0), "Look at the portraits", radius=420.0, person=False)
    talk("M12 Hunting Gear", "M12_OddTrophies", (-650.0, -2350.0, FZ + 100.0), "Look at the hunting gear", radius=420.0, person=False)
    talk("M12 Bookcase Draft", "M12_OddBookcase", (3000.0, -3600.0, FZ + 100.0), "Feel the cold draft", radius=320.0, person=False)
    trigger("M12 Lab", "M12_Lab", (3000.0, -4250.0, FZ + 180.0), (600, 320, 200))
    talk("M12 Vlad Portal", "M12_Portal", (1440.0, -5600.0, FZ + 100.0), "Look at the machine", radius=380.0, person=False)
    # ghost bats (small generic ghosts for now) and the two fights
    wave("M12 Ghost Bats (library)", "M12_Bats1", (2800.0, -2600.0, FZ + 260.0), (800, 800, 80), 6, scale=0.45, health=0.5, indoor=True)
    wave("M12 Ghost Bats (hall)", "M12_Bats2", (HALL[0], HALL[1], FZ + 300.0), (900, 600, 90), 8, scale=0.45, health=0.5, indoor=True)
    trigger("M12 Ballroom", "M12_Ballroom", (HOVER[0], HOVER[1], FZ + 250.0), (950, 1350, 300))
    duel = spawn(unreal.DPPlasmiusDuel, "M12 Plasmius Duel", (HALL[0], HALL[1], FZ + 100.0))
    duel.set_editor_property("plasmius_class", eal.load_blueprint_class(BP["Plasmius"]))

    PM, PS = mesh_path("Plasmius"); P_IDLE = idle_path("Plasmius"); PA = "/Game/Characters/danny/DannyPhantom/Animations/"
    def portal():
        S = cine.Scene("LS_M12_Portal", scene_len("RT_Lab") + 1.0, CS[:-1])
        d = S.person("Danny (Phantom)", PHA, DS); dp = (1440.0, -5250.0, FZ); stand(S, d, dp, face(dp, (1440.0, -5900.0))); try_anim(S, d, PA + "Idle", 0.0, S.T)
        m = marks("RT_Lab")
        S.cuts([S.shot("Cam 1 the portal", (1440.0, -4650.0, FZ + 240.0), (1440.0, -5900.0, FZ + 260.0), 0.0, m[1], 24.0, pos2=(1440.0, -4850.0, FZ + 220.0)),
                S.shot("Cam 2 Danny", (1560.0, -5600.0, FZ + 165.0), (dp[0], dp[1], FZ + 140.0), m[1], S.T, 45.0)])
        S.fade([(0.0, 1), (0.6, 0), (S.T - 0.6, 0), (S.T, 1)]); S.save()
    scene("LS_M12_Portal", portal)
    def reveal():
        S = cine.Scene("LS_M12_Reveal", scene_len("RT_Reveal") + 1.0, CS[:-1])
        dp, vp = (HALL[0], HALL[1], FZ), (HALL[0] + 260.0, HALL[1], FZ + 70.0)
        d = S.person("Danny (Phantom)", PHA, DS); stand(S, d, dp, face(dp, vp)); try_anim(S, d, PA + "Idle", 0.0, S.T)
        v = S.person("Plasmius", PM, PS); stand(S, v, vp, face(vp, dp)); try_anim(S, v, P_IDLE, 0.0, S.T)
        cams = {"Vlad": ((dp[0] - 150.0, dp[1] - 170.0, FZ + 150.0), (vp[0], vp[1], FZ + 210.0), 40.0), "Danny": ((vp[0] + 130.0, vp[1] + 150.0, FZ + 190.0), (dp[0], dp[1], FZ + 135.0), 45.0),
                "*": ((HALL[0] + 130.0, HALL[1] - 620.0, FZ + 170.0), (HALL[0] + 130.0, HALL[1], FZ + 150.0), 28.0)}
        S.cuts(line_cuts(S, "RT_Reveal", cams)); S.fade([(0.0, 1), (0.6, 0), (S.T - 0.6, 0), (S.T, 1)]); S.save()
    scene("LS_M12_Reveal", reveal)
    print("mansion: stand-in props %d, mission pieces placed | save_map:" % b.n, unreal.EditorLoadingAndSavingUtils.save_map(w, MAPS["VladsMansion"]))

# ------------------------------------------------------------------ Fenton Works: the kitchen
def do_fenton_works():
    open_map("FentonWorks")
    kz = floor_z(8712.0, -112.0, 200.0, -200.0)
    if kz is None: kz = -27.0
    trigger("M12 Kitchen", "M12_Kitchen", (8650.0, -150.0, kz + 110.0), (380, 380, 170))
    if "M10 Jack" not in acts: cast("M12 Jack (kitchen)", "Jack", (8712.0, -22.0, kz + 92.0), 180.0, ("DP_Jack",))      # Jack already stands here in M9 to M12 on most copies
    else:
        j = acts["M10 Jack"]
        if "DP_Jack" not in [str(t) for t in j.tags]: j.modify(); j.tags = list(j.tags) + ["DP_Jack"]
    cast("M12 Maddie (kitchen)", "Maddie", (8712.0, -210.0, kz + 92.0), 180.0, ("DP_Maddie",)); cast("M12 Jazz (kitchen)", "Jazz", (8560.0, -340.0, kz + 92.0), 120.0, ("DP_Jazz",))
    fd = acts.get("Front Door (to the town)")
    if fd and "WP_ToRV" not in [str(t) for t in fd.tags]: fd.modify(); fd.tags = list(fd.tags) + ["WP_ToRV"]
    def invite():
        S = cine.Scene("LS_M12_Invite", scene_len("RT_Home") + 1.0, CS[:-1])
        spots = {"Jack": (8712.0, -22.0), "Maddie": (8712.0, -210.0), "Jazz": (8560.0, -340.0), "Danny": (8470.0, -110.0)}
        for who in ("Jack", "Maddie", "Jazz", "Danny"):
            mp, sc = (FEN, DS) if who == "Danny" else mesh_path(who)
            p = S.person(who, mp, sc); sp = spots[who]; aim = spots["Danny"] if who != "Danny" else spots["Jack"]
            stand(S, p, (sp[0], sp[1], kz), face(sp, aim)); try_anim(S, p, idle_path(who) if who != "Danny" else "/Game/Characters/danny/DannyFenton/Animations/Breathing_Idle", 0.0, S.T)
        cams = {who: ((8500.0, spots[who][1] + 40.0, kz + 165.0), (spots[who][0], spots[who][1], kz + 150.0), 40.0) for who in ("Jack", "Maddie")}
        cams["Jazz"] = ((8640.0, -120.0, kz + 160.0), (spots["Jazz"][0], spots["Jazz"][1], kz + 140.0), 40.0); cams["*"] = ((8380.0, -120.0, kz + 175.0), (8712.0, -120.0, kz + 140.0), 24.0)
        S.cuts(line_cuts(S, "RT_Home", cams)); S.fade([(0.0, 1), (0.6, 0), (S.T - 0.6, 0), (S.T, 1)]); S.save()
    scene("LS_M12_Invite", invite)
    print("Fenton Works: kitchen floor z %.0f, front door marked: %s | save_map:" % (kz, bool(fd)), unreal.EditorLoadingAndSavingUtils.save_map(w, MAPS["FentonWorks"]))

# ------------------------------------------------------------------ the town: the RV outside the house
def do_town():
    global acts
    open_map("OpenWorldMap")
    WP = unreal.WorldPartitionBlueprintLibrary
    WP.load_actors([d.guid for d in WP.get_actor_descs() if str(d.label).startswith(("M12 ", "M10 Van", "Fenton Works", "PlayerStart", "LandscapeStreamingProxy")) or (d.native_class and d.native_class.get_name() in ("DPLevelDoor", "PlayerStart"))])
    acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
    doors = [a for a in eas.get_all_level_actors() if isinstance(a, unreal.DPLevelDoor)]
    door = next((a for a in doors if "WP_ToFentonWorks" in [str(t) for t in a.tags]), None) or next((a for a in doors if str(a.get_editor_property("level_name")) == "FentonWorks"), None)
    if not door: raise RuntimeError("the Fenton Works front door was not found in town")
    for d in [a for a in doors if str(a.get_editor_property("level_name")) == "VladsMansion"]:
        level_door(d, "VladsMansion", "Spawn_1", "Go into the mansion", TOWN_FLAG, "Locked: nobody has moved in yet"); print("town mansion door locked until", TOWN_FLAG)
    dl = door.get_actor_location()
    start = next((a for a in eas.get_all_level_actors() if isinstance(a, unreal.PlayerStart) and str(a.get_editor_property("player_start_tag")) == "Spawn_1"), None)
    out = unreal.Vector(start.get_actor_location().x - dl.x, start.get_actor_location().y - dl.y, 0).normal() if start else unreal.Vector(1, 0, 0)
    vx, vy = dl.x + out.x * 1100.0, dl.y + out.y * 1100.0 + 350.0          # the same kerb the van uses in M10
    vz = floor_z(vx, vy, 3000.0, -3000.0) or 0.0
    rv = talk("M12 Fenton RV (at the house)", "M12_RVHome", (vx, vy, vz + 160.0), "Get in the Fenton RV", radius=460.0, person=True, prop=("Cube", "Metal", (9.0, 3.0, 3.1)))
    rv.set_actor_rotation(unreal.Rotator(0, 0, math.degrees(math.atan2(out.y, out.x)) + 90.0), False)      # parked along the street
    rv.tags = ["WP_ToRV"]
    print("town: the RV waits at (%.0f, %.0f) | saved:" % (vx, vy), unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))

# ------------------------------------------------------------------ the mission
def obj(text, typ, tag="", **kw):
    o = unreal.DPObjective(); o.set_editor_property("text", unreal.Text(text)); o.set_editor_property("type", typ); o.set_editor_property("target_tag", tag)
    names = {"start": "dialogue_on_start", "done": "dialogue_on_complete", "wp": "waypoint_tag", "count": "count", "tip": "tip_on_complete", "flags": "set_story_flags", "secret_off": "secret_rule_off", "open_map": "open_map_on_complete",
             "arrive": "open_map_arrival_tag", "night": "night", "tp": "teleport_player_to", "when": "complete_when_player_is", "delay": "dialogue_delay", "overshadow": "allow_overshadow_tag", "card": "time_card"}
    for k, v in kw.items():
        if k == "cutscene":
            if eal.does_asset_exist(CS + v): o.set_editor_property("cutscene", eal.load_asset(CS + v))
            else: print("   cutscene not built, the step plays its lines without it:", v)
        else: o.set_editor_property(names[k], unreal.Text(v) if k in ("tip", "card") else v)
    return o
def set_mission():
    STEPS = [
     obj("Go home to Fenton Works", T.REACH_MAP, "FentonWorks", start="RT_Call", wp="WP_ToFentonWorks"),
     obj("Join the family in the kitchen", T.REACH_AREA, "M12_Kitchen"),
     obj("", T.CUTSCENE, "M12_Invite", start="RT_Home", cutscene="LS_M12_Invite", secret_off=True),
     obj("Get in the Fenton RV outside the house", T.INTERACT, "M12_RVHome", wp="WP_ToRV", open_map="Wisconsin", arrive="M12_RoadStop"),
     # --- Wisconsin: the road stop (the secret rule: the family must not see him change)
     obj("", T.PLAY_DIALOGUE, "RT_RoadStop", card="Nine hours later, somewhere in Wisconsin", tip="Your family must not see you change. Get behind the diner before you go ghost."),
     obj("Get out of your family's sight and go ghost", T.CUSTOM, "M12_WentGhost", when="GoneGhost?"),
     obj("Chase the ghosts away from the RV", T.DEFEAT_GHOSTS, "M12_RoadGhosts", count=0, done="RT_RoadDone", tip="Change back where nobody can see you before you go back to the RV."),
     obj("Change back out of sight, then get in the RV", T.INTERACT, "M12_RVBoard", flags=["M12_LeftRoadStop"]),
     obj("", T.CUTSCENE, "M12_Arrival", start="RT_Vlad", cutscene="LS_M12_Arrival", delay=5.0, tp="M12_Forecourt", night=True, secret_off=True, card="Vlad Masters' castle, at dusk"),
     obj("Follow the family inside", T.REACH_AREA, "M12_CastleDoor", night=True, open_map="VladsMansion", arrive="M12_MansionArrive"),
     # --- the party: three odd things
     obj("Look around the party: the portraits up on the gallery", T.INTERACT, "M12_OddPortraits", done="RT_OddPortraits"),
     obj("Look around the party: the trophy room", T.INTERACT, "M12_OddTrophies", done="RT_OddTrophies"),
     obj("Look around the party: the library", T.INTERACT, "M12_OddBookcase", done="RT_OddBookcase", tip="Nobody is in the library. Go ghost, turn intangible and walk through the bookcase."),
     obj("Phase through the bookcase", T.REACH_AREA, "M12_Lab"),
     obj("Find out what Vlad is hiding", T.INTERACT, "M12_Portal", secret_off=True),
     obj("", T.CUTSCENE, "M12_PortalScene", start="RT_Lab", cutscene="LS_M12_Portal", secret_off=True, flags=["M12_BatsOut"]),
     # --- ghost bats pour out of the portal
     obj("Stop the ghost bats in the library", T.DEFEAT_GHOSTS, "M12_Bats1", count=0, secret_off=True),
     obj("Clear the ghost bats out of the entrance hall", T.DEFEAT_GHOSTS, "M12_Bats2", count=0, secret_off=True),
     # --- Plasmius, fight 1: a scripted loss
     obj("Hold out against Plasmius", T.CUSTOM, "M12_VladLoss", start="RT_Fight", wp="M12_DuelHall", secret_off=True),
     obj("", T.CUTSCENE, "M12_Reveal", start="RT_Reveal", cutscene="LS_M12_Reveal", secret_off=True),
     # --- Plasmius, fight 2: protect Jack, turn the gear, crack the shield
     obj("Get to the ballroom before Plasmius reaches Jack", T.REACH_AREA, "M12_Ballroom", done="RT_BallStart", secret_off=True),
     obj("Protect Jack: get between him and Plasmius's shots", T.CUSTOM, "M12_ProtectJack", wp="M12_Jack", secret_off=True, tip="His shield is up and nothing of yours gets through. The hunter armour in the trophy room could break it: overshadow it."),
     obj("Overshadow the hunter armour in the trophy room", T.CUSTOM, "M12_Armor", overshadow="M12_Armor", wp="M12_Armor", secret_off=True, tip="The armour's blaster cracked his shield. Two Ecto-Balls will finish it."),
     obj("Hit Plasmius with two Ecto-Balls", T.CUSTOM, "M12_CrackShield", wp="M12_DuelBallroom", secret_off=True),
     obj("", T.PLAY_DIALOGUE, "RT_Truce", secret_off=True),
     obj("Tell Dad it's time to go", T.INTERACT, "M12_JackGo", done="RT_Leave", secret_off=True, flags=["M12_PartyOver"], open_map="Wisconsin", arrive="M12_Forecourt"),
     # --- back to the RV, and home
     obj("", T.CUTSCENE, "M12_TruceScene", start="RT_End", cutscene="LS_M12_Truce", night=True, secret_off=True, open_map="FentonWorks", arrive="M6_Morning"),
     obj("", T.PLAY_DIALOGUE, "RT_Phone", card="Home, late the next night"),
    ]
    P = "/Game/Missions/Act1/DA_M12_TheReunion"; m = eal.load_asset(P)
    m.set_editor_property("title", unreal.Text("Road Trip")); m.set_editor_property("objectives", STEPS)
    flags = [str(f) for f in m.get_editor_property("reward_story_flags")]
    if "VladRevealed" not in flags: m.set_editor_property("reward_story_flags", flags + ["VladRevealed"])
    cut = sum(1 for o in STEPS if o.get_editor_property("type") == T.CUTSCENE); print("M12 Road Trip: %d steps (%d of them cutscenes), saved:" % (len(STEPS), cut), eal.save_asset(P, only_if_is_dirty=False))
    print("it still starts after:", [str(a.asset_name) for a in AR.get_assets_by_path("/Game/Missions/Act1", recursive=False) if "M11" in str(a.asset_name)], "(not changed here)")

# ------------------------------------------------------------------ run
came_from = ues.get_editor_world().get_path_name().split(".")[0]
add_dialogue(); done.append("dialogue")
for label, fn in (("Wisconsin", do_wisconsin), ("Vlad's mansion", do_mansion), ("Fenton Works", do_fenton_works), ("the town", do_town)):
    try: fn(); done.append(label)
    except Exception: print("FAILED:", label); print(traceback.format_exc()[-1500:])
set_mission(); done.append("mission steps")
try:
    if eal.does_asset_exist(came_from): les.load_level(came_from)
except Exception: pass
print("ROAD TRIP DONE:", ", ".join(done))
