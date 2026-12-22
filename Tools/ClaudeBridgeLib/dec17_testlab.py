"""Dec 17: the test map. Every power on entry (the Test Lab actor), every character model on show playing its
animations, and buttons that start each boss fight. The bosses are copies of the ones placed in the real maps
(copied as text, pasted here), so they keep every setting they have there.
Run with nothing unsaved and Play off. REGRAB = True reads the bosses from the real maps again (slow: opens 4 maps)."""
import unreal, json, os, math
REGRAB = globals().get("REGRAB", False)
eal = unreal.EditorAssetLibrary; eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
ar = unreal.AssetRegistryHelpers.get_asset_registry(); W = unreal.DPWorldTools; ELS = unreal.EditorLoadingAndSavingUtils
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert all(p.get_name().endswith("/TestLab") for p in ELS.get_dirty_map_packages()) and not ELS.get_dirty_content_packages(), "something is unsaved"
for need in ("DPTestLab", "DPTestButton", "DPAnimShowcase"): assert hasattr(unreal, need), "build the game first: " + need
M = "/Game/ThirdPerson/Maps/"
MAPS = {"NastyBurger": M + "NastyBurger/NastyBurger", "OpenWorldMap": M + "OpenWorld/OpenWorldMap", "Casper_High": M + "CasperHigh/Casper_High", "FentonWorks": M + "FentonWorks/FentonWorks"}
LAB = M + "TestLab/TestLab"; CACHE = unreal.Paths.project_saved_dir() + "ClaudeBridge/tmp/testlab_sets.json"
came_from = ues.get_editor_world().get_path_name().split(".")[0]
cname = lambda a: a.get_class().get_name()
prop = lambda a, k: str(a.get_editor_property(k))
loc = lambda a: a.get_actor_location()

# ---- 1. read the bosses out of the real maps ----------------------------------------------------------------------
def grab():
    sets = {}
    def take(key, actors, ground, centre=None, extra=None):
        actors = [a for a in actors if a]
        if not actors: print("  !! nothing found for", key); return
        c = centre or [sum(loc(a).x for a in actors) / len(actors), sum(loc(a).y for a in actors) / len(actors)]
        sets[key] = {"text": W.copy_actors_to_text(actors), "centre": c, "ground": ground, "labels": [a.get_actor_label() for a in actors], "extra": extra or {}}
        print("  %s: %d actors, centre %.0f %.0f, ground %.0f: %s" % (key, len(actors), c[0], c[1], ground, sets[key]["labels"]))
    def jack(all_actors):
        if "Jack" in sets: return
        for a in all_actors:
            if isinstance(a, unreal.DPStoryNPC):
                sk = a.get_editor_property("mesh").get_skeletal_mesh_asset()
                if sk and "JackFenton" in sk.get_name(): take("Jack", [a], loc(a).z - 92.0); return
    for name in ("FentonWorks", "NastyBurger", "Casper_High", "OpenWorldMap"):
        assert les.load_level(MAPS[name]), "could not open " + name
        A = list(eas.get_all_level_actors()); print(name, len(A), "actors")
        jack(A)
        if name == "NastyBurger":
            ll = [a for a in A if isinstance(a, unreal.DPLunchLadyBoss)]
            take("LunchLady", ll, -174.0)
        if name == "Casper_High":
            tech = [a for a in A if isinstance(a, unreal.DPTechnusBoss)]
            term = [a for a in A if "TechnusSpawn" in [str(t) for t in a.tags]]
            spots = [a for a in A if any(str(t).startswith("TechnusSpot") for t in a.tags)]
            take("Technus", tech + term + spots, -174.45, centre=[loc(tech[0]).x, loc(tech[0]).y] if tech else None)
        if name == "OpenWorldMap":
            em = [a for a in A if isinstance(a, unreal.DPEmberBoss) and prop(a, "mission_id") == "M8"]
            spk = [a for a in A if isinstance(a, unreal.DPHitTarget) and prop(a, "report_tag") == "M8_Speaker"]
            if em and spk:
                g = min(loc(s).z for s in spk) + 6000.0 - 120.0      # (the speakers are kept 6000 under the ground until their mission)
                take("Ember", em + spk, g, centre=[loc(em[0]).x, loc(em[0]).y], extra={"stage": loc(em[0]).z - 92.0 - g})
            sk = [a for a in A if isinstance(a, unreal.DPSkulkerBoss)]
            lamps = [a for a in A if isinstance(a, unreal.DPFloodLamp)]
            other = [a for a in A if isinstance(a, (unreal.DPGenerator, unreal.DPStakeoutVan))]
            if sk and lamps:
                cx = sum(loc(a).x for a in lamps) / len(lamps); cy = sum(loc(a).y for a in lamps) / len(lamps)
                sk.sort(key=lambda a: (loc(a).x - cx) ** 2 + (loc(a).y - cy) ** 2)
                take("Skulker", sk[:1] + lamps + other, min(loc(a).z for a in lamps), centre=[cx, cy])
    json.dump(sets, open(CACHE, "w"))
    return sets
SETS = grab() if (REGRAB or not os.path.exists(CACHE)) else json.load(open(CACHE))
print("sets:", sorted(SETS))

# ---- 2. the map ---------------------------------------------------------------------------------------------------
new_map = not eal.does_asset_exist(LAB)
if new_map: assert les.new_level_from_template(LAB, "/Engine/Maps/Templates/Template_Default"), "could not make the map"
else: assert les.load_level(LAB)
for a in list(eas.get_all_level_actors()):
    f = str(a.get_folder_path())
    if f.startswith("TestLab") or (new_map and cname(a) == "StaticMeshActor" and a.get_actor_label() == "Floor"): eas.destroy_actor(a)      # (a new map's template floor, or my own earlier build)
MAT = lambda n: eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + n)
UNLIT = eal.load_asset("/Engine/EngineMaterials/UnlitText") if eal.does_asset_exist("/Engine/EngineMaterials/UnlitText") else None      # words that read the same in light and shade
print("unlit words:", bool(UNLIT))
def plain(t):
    if UNLIT: t.set_material(0, UNLIT)
for a in eas.get_all_level_actors():
    if isinstance(a, unreal.DirectionalLight): a.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=-55.0, yaw=70.0), False)      # the sun behind the player's start, so the far signs and walls are lit
def spawn(cls, label, at, yaw=0.0, folder=""):
    a = eas.spawn_actor_from_class(cls, unreal.Vector(*at), unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
    a.set_actor_label(label); a.set_folder_path("TestLab" + ("/" + folder if folder else "")); return a
def box(label, centre, size, mat, folder="Room"):
    a = spawn(unreal.StaticMeshActor, label, centre, 0.0, folder); c = a.static_mesh_component
    c.set_static_mesh(eal.load_asset("/Engine/BasicShapes/Cube")); c.set_material(0, MAT(mat))
    a.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0)); return a
def sign(label, words, at, size=220.0, colour=(255, 255, 255), folder="Signs", yaw=-90.0):
    """Words standing up, read from the south (the side the player starts on) unless yaw says otherwise."""
    a = spawn(unreal.TextRenderActor, label, at, yaw, folder); t = a.text_render
    t.set_text(unreal.Text(words)); t.set_world_size(size); t.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER)
    t.set_text_render_color(unreal.Color(r=colour[0], g=colour[1], b=colour[2], a=255)); plain(t); return a
def point(label, tag, at, yaw=90.0, folder="Points"):
    a = spawn(unreal.TargetPoint, label, at, yaw, folder); a.tags = [tag]; return a
def button(name, commands, at, mat="Green", folder="Buttons"):
    a = spawn(unreal.DPTestButton, "Button: " + name, (at[0], at[1], 45.0), -90.0, folder)
    a.set_editor_property("button_name", unreal.Text(name)); a.set_editor_property("commands", list(commands))
    a.get_editor_property("body").set_material(0, MAT(mat)); a.get_editor_property("label").set_text(unreal.Text(name)); plain(a.get_editor_property("label")); return a

HX, HY = 26000.0, 15000.0
box("Lab Floor", (0, 0, -50), (2 * HX, 2 * HY, 100), "Concrete")
for label, c, s in (("Lab Wall N", (0, HY, 1000), (2 * HX, 100, 2000)), ("Lab Wall S", (0, -HY, 1000), (2 * HX, 100, 2000)),
                    ("Lab Wall E", (HX, 0, 1000), (100, 2 * HY, 2000)), ("Lab Wall W", (-HX, 0, 1000), (100, 2 * HY, 2000))): box(label, c, s, "WallInterior")
ps = next((a for a in eas.get_all_level_actors() if cname(a) == "PlayerStart"), None) or eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, 0, 0), unreal.Rotator())
ps.set_actor_location(unreal.Vector(0, -900, 110), False, True); ps.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0), True)
spawn(unreal.DPTestLab, "Test Lab (all powers, no saving)", (0, 0, 300))
point("Hub", "TestLab_Hub", (0, -900, 110))
nav = spawn(unreal.NavMeshBoundsVolume, "Lab NavMesh Bounds", (0, 0, 400)); nav.set_actor_scale3d(unreal.Vector(2 * HX / 200.0, 2 * HY / 200.0, 6))

# ---- 3. every character model, playing its animations --------------------------------------------------------------
anims = {}
for d in ar.get_assets_by_path("/Game", recursive=True):
    if str(d.asset_class_path.asset_name) == "AnimSequence" and "/_Backups/" not in str(d.package_name):
        s = str(d.get_tag_value("Skeleton") or ""); anims.setdefault(s.split("'")[-2] if "'" in s else s, []).append(str(d.package_name))
chars = sorted([d for d in ar.get_assets_by_path("/Game/Characters", recursive=True) if str(d.asset_class_path.asset_name) == "SkeletalMesh"], key=lambda d: str(d.package_name))
GAP = 380.0; x0 = -GAP * (len(chars) - 1) / 2.0; shown = []
for i, d in enumerate(chars):
    mesh = d.get_asset(); sk = mesh.get_editor_property("skeleton"); mine = sorted(anims.get(sk.get_path_name(), [])) if sk else []
    nice = str(d.asset_name).replace("SK_", "").rstrip("1").replace("__1_", "")
    a = spawn(unreal.DPAnimShowcase, "Show: " + nice, (x0 + i * GAP, -2600.0, 0.0), 0.0, "Characters")
    a.set_editor_property("character_name", unreal.Text(nice)); a.set_editor_property("animations", [eal.load_asset(p) for p in mine])
    m = a.get_editor_property("mesh"); m.set_skeletal_mesh_asset(mesh)
    b = mesh.get_bounds(); h = b.box_extent.z * 2.0; sc = 1.0 if 120.0 <= h <= 280.0 else 180.0 / max(h, 1.0)      # (models imported tiny or huge are shown person-sized)
    m.set_editor_property("relative_scale3d", unreal.Vector(sc, sc, sc)); m.set_editor_property("relative_location", unreal.Vector(0, 0, -(b.origin.z - b.box_extent.z) * sc))
    lab = a.get_editor_property("label"); lab.set_editor_property("relative_rotation", unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0)); lab.set_text(unreal.Text(nice)); plain(lab)
    shown.append((nice, len(mine), round(sc, 2)))
sign("Sign Characters", "CHARACTERS  (each one plays its animations in turn)", (0, -3300, 420), 150.0, (120, 255, 160), yaw=90.0)
print("characters:", shown)

# ---- 4. the boss bays ---------------------------------------------------------------------------------------------
BAYS = {"Skulker": (-19000.0, 9000.0), "Ember": (-9500.0, 8500.0), "LunchLady": (-3500.0, 7500.0), "Technus": (1500.0, 7500.0), "Plasmius": (7000.0, 7500.0), "Ghosts": (12500.0, 7500.0)}
# where the player is put: how far north of the middle of the bay, and which way they look (Ember and Skulker start at the south end of their fights, looking north)
ARRIVE = {"Skulker": (400.0, -90.0), "Ember": (1800.0, -90.0), "LunchLady": (-1500.0, 90.0), "Technus": (-1500.0, 90.0), "Plasmius": (-1500.0, 90.0), "Ghosts": (-1500.0, 90.0)}
def paste(key, at, z=0.0):
    s = SETS.get(key)
    if not s: print("  !! no", key, "to paste"); return []
    out = list(W.paste_actors_from_text(s["text"])); dx, dy, dz = at[0] - s["centre"][0], at[1] - s["centre"][1], z - s["ground"]
    for a in list(out):
        l = loc(a); z2 = l.z + dz
        if isinstance(a, unreal.DPHitTarget) and l.z - s["ground"] < -3000.0: z2 += 6000.0 + (60.0 if key == "Technus" else 0.0)      # things kept under the ground until their mission: up onto the floor
        if abs(l.x + dx - at[0]) > 8000.0 or abs(l.y + dy - at[1]) > 8000.0: out.remove(a); eas.destroy_actor(a); continue             # (a far-off piece of the same mission, e.g. the second van)
        a.set_actor_location(unreal.Vector(l.x + dx, l.y + dy, z2), False, True); a.set_folder_path("TestLab/" + key)
        if isinstance(a, unreal.DPStakeoutVan) and not a.get_editor_property("cage_location_is_local"):
            c = a.get_editor_property("cage_location"); a.set_editor_property("cage_location", unreal.Vector(c.x + dx, c.y + dy, c.z + dz))
    print("  pasted", key, [a.get_actor_label() for a in out]); return out
for key, (bx, by) in BAYS.items():
    north, yaw = ARRIVE[key]
    sign("Sign " + key, key.upper().replace("LUNCHLADY", "LUNCH LADY"), (bx, 4200.0, 700.0), 300.0, (255, 210, 90))
    point("Arrive " + key, "TestLab_" + key, (bx, by + north, 110.0), yaw)
    b = button("Stop the fight (back to the middle)", ["DP.TestFight Stop"], (bx + 320.0, by + north + (260.0 if yaw > 0 else -260.0)), "Brick")
    b.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=0.0, yaw=-yaw), False)
    if key in ("Skulker", "Ember", "LunchLady", "Technus"): paste(key, (bx, by))
e = SETS.get("Ember")
if e and e["extra"].get("stage", 0) > 20: h = e["extra"]["stage"]; box("Ember Stage", (BAYS["Ember"][0], BAYS["Ember"][1], h / 2.0), (1400, 900, h), "GymWood", "Ember")
bx, by = BAYS["Plasmius"]
spawn(unreal.DPPlasmiusDuel, "Plasmius Duel", (bx, by, 100.0), 0.0, "Plasmius")
point("Duel Hall (fight 1 middle)", "M12_DuelHall", (bx, by, 150.0), 90.0, "Plasmius"); point("Duel Ballroom (where he hovers)", "M12_DuelBallroom", (bx, by + 1300.0, 380.0), -90.0, "Plasmius")
for a in paste("Jack", (bx + 700.0, by + 500.0)):
    a.set_actor_label("Jack (Plasmius fires at him)"); a.tags = ["M12_Jack", "DP_Jack"]; a.set_editor_property("only_during_missions", ["M12"]); a.set_folder_path("TestLab/Plasmius")
    for k in ("gone_after_story_flag", "leave_to_tag"): a.set_editor_property(k, "None")
bx, by = BAYS["Ghosts"]
gw = spawn(unreal.DPGhostWave, "Test Ghosts", (bx, by, 250.0), 0.0, "Ghosts")
for k, v in (("wave_tag", "TestLab_Ghosts"), ("ghost_class", eal.load_blueprint_class("/Game/AI/Evil/GenericGhost/BP_GenericGhost")), ("ghost_count", 3)): gw.set_editor_property(k, v)
gw.get_editor_property("area").set_box_extent(unreal.Vector(800, 800, 30))

# ---- 5. the buttons in the middle ---------------------------------------------------------------------------------
COLS = [("LUNCH LADY", "LunchLady", ["Fight", "Capture (she is worn out)"]),
        ("EMBER", "Ember", ["Loudspeakers", "Break her shield", "Finish her", "Capture"]),
        ("SKULKER", "Skulker", ["Street skirmish (sniper)", "Arena fight"]),
        ("TECHNUS", "Technus", ["Machines, then Technus", "Capture (he is worn down)"]),
        ("PLASMIUS", "Plasmius", ["Fight 1 (the loss)", "Protect Jack", "Crack his shield"]),
        ("GHOSTS", "Ghosts", ["Three ghosts"])]
CG = 620.0; cx0 = -CG * (len(COLS) - 1) / 2.0
for i, (title, key, parts) in enumerate(COLS):
    x = cx0 + i * CG
    sign("Sign Buttons " + key, title, (x, 400.0 + 330.0 * len(parts) + 100.0, 330.0), 90.0, (255, 210, 90))
    for j, part in enumerate(parts):
        button(("Start: " if j == 0 else "From: ") + part, ["DP.TestFight %s %d" % (key, j)], (x, 400.0 + 330.0 * j), "Green" if j == 0 else "Yellow")
button("Stop the fight", ["DP.TestFight Stop"], (cx0 - CG, 400.0), "Brick")
sign("Sign Hub", "BOSS FIGHTS: walk up to a button and press Interact", (0, 2300, 620), 130.0, (120, 255, 160))

print("saved:", les.save_current_level(), "| actors:", len(eas.get_all_level_actors()))
