"""Pass B (12 Dec): placeholder game sounds, balance rows, the Lunch Lady boss for M9 (Blueprint, placement in the Nasty
Burger, mission steps, her lines) and parked cars moved off the Fenton Works frontage. All dialogue original.
Each part is safe to run again. Call common() on any map, then nasty_burger(), then open_world()."""
import math, os, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
M = "/Game/ThirdPerson/Maps/"
BP = "/Game/Bosses/LunchLady/BP_LunchLadyBoss"

def guard():
    if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running: nothing changed")

def add_rows(path, rows):
    dt = eal.load_asset(path); before = dt.export_to_csv_string().splitlines()
    have = {l.split(",")[0] for l in before}
    add = [r for r in rows if r.split(",")[0] not in have]
    if add:
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add)); after = dt.export_to_csv_string().splitlines()
        if after[:len(before)] != before or len(after) != len(before) + len(add):
            unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError(path + " changed unexpectedly; restored")
        eal.save_asset(path, only_if_is_dirty=False)
    return [r.split(",")[0] for r in add]

def common():
    guard()
    # ---- sounds: import any placeholder that has no asset yet (your own replacements are never overwritten)
    src = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir() + "SourceAssets/Audio/SFX/Game")
    dest = "/Game/Audio/SFX/Game"; tasks = []
    for f in sorted(os.listdir(src)):
        if not f.lower().endswith(".wav") or eal.does_asset_exist(dest + "/" + f[:-4]): continue
        t = unreal.AssetImportTask()
        for k, v in (("filename", os.path.join(src, f)), ("destination_path", dest), ("automated", True), ("save", True), ("replace_existing", False)): t.set_editor_property(k, v)
        tasks.append(t)
    if tasks: unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    print("sounds imported:", len(tasks), "| now in folder:", len([a for a in eal.list_assets(dest, False) if "/SFX_" in a]))
    # ---- balance rows
    print("balance rows added:", add_rows("/Game/Balance/DT_Attacks", [
        'LunchLadyOrb,"Lunch Lady food orb","Lunch Lady","8.000000","1.000000","0.000000","0.000000","0","Slow glowing food from the tables. The shield blocks it"',
        'CarToughness,"Car toughness (not an attack)","Car","100.000000","1.000000","0.000000","0.000000","0","How much of Danny\'s shot damage a car takes before it blows up. Orb/finger blast 20, ice spikes 50"']))
    # ---- her lines (original)
    lines = {"LL_Barrage1": ("Lunch Lady", "Nobody leaves this restaurant until they've cleared their plate!"),
             "LL_Barrage2": ("Lunch Lady", "Seconds, dear? You're getting seconds whether you like it or not."),
             "LL_Barrage3": ("Lunch Lady", "A balanced meal, flying straight at you. That's the new menu."),
             "LL_Tired1": ("Lunch Lady", "Oh, my feet... even a lunch lady needs a sit-down."),
             "LL_Tired2": ("Lunch Lady", "Fifty years on my feet, and this is the thanks I get..."),
             "LL_Worn": ("Danny", "She's spent. Now, the thermos!")}
    print("dialogue rows added:", add_rows("/Game/DialogueSystem/DT_Dialogue", ['%s_1,"%s","None","%s","0.000000","None"' % (k, w, l) for k, (w, l) in lines.items()]))
    # ---- the Blueprint (stand-in look: the generic ghost)
    G = unreal.DPBlueprintGraphTools
    if not eal.does_asset_exist(BP):
        f = unreal.BlueprintFactory(); f.set_editor_property("parent_class", unreal.DPLunchLadyBoss)
        bp = unreal.AssetToolsHelpers.get_asset_tools().create_asset("BP_LunchLadyBoss", "/Game/Bosses/LunchLady", unreal.Blueprint, f)
        print("hits wired:", G.wire_interface_event_to_function(bp, "/Game/Powers/BPIDamageInteraction", "DamagePawn(Enum)", "ReceiveDPHit"))
    bp = eal.load_asset(BP)
    ghost = unreal.get_default_object(eal.load_blueprint_class("/Game/AI/Evil/GenericGhost/BP_GenericGhost")).mesh
    m = unreal.get_default_object(bp.generated_class()).mesh
    m.set_skeletal_mesh_asset(ghost.get_skeletal_mesh_asset())
    for k in ("anim_class", "relative_location", "relative_rotation", "relative_scale3d"):
        try: m.set_editor_property(k, ghost.get_editor_property(k))
        except Exception as ex: print("  could not copy", k, str(ex)[:60])
    print("BP_LunchLadyBoss:", G.compile_with_report(bp)[:80], "saved:", eal.save_asset(BP, only_if_is_dirty=False))
    # ---- the mission: fight her, then capture her
    P = "/Game/Missions/Act1/DA_M9_LunchIsServed"; m9 = eal.load_asset(P); objs = list(m9.get_editor_property("objectives"))
    tag = lambda o: str(o.get_editor_property("target_tag"))
    i = next((k for k, o in enumerate(objs) if tag(o) == "M9_Boss"), None)
    if i is not None:
        objs[i].set_editor_property("type", unreal.DPObjectiveType.CUSTOM); objs[i].set_editor_property("target_tag", "M9_LunchLady")
    if not any(tag(o) == "M9_LunchLadyCapture" for o in objs):
        j = next(k for k, o in enumerate(objs) if tag(o) == "M9_LunchLady")
        c = unreal.DPObjective()
        for k, v in (("text", unreal.Text("Capture the Lunch Lady with the thermos")), ("type", unreal.DPObjectiveType.INTERACT), ("target_tag", "M9_LunchLadyCapture"),
                     ("secret_rule_off", objs[j].get_editor_property("secret_rule_off"))): c.set_editor_property(k, v)
        objs.insert(j + 1, c)
    m9.set_editor_property("objectives", objs)
    print("M9 steps:", [(str(o.get_editor_property("type")).split(".")[-1].split(":")[0], tag(o)) for o in m9.get_editor_property("objectives")], "saved:", eal.save_asset(P, only_if_is_dirty=False))

def nasty_burger():
    guard()
    w = ues.get_editor_world()
    if w.get_name() != "NastyBurger":
        assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map: nothing changed"
        les.load_level(M + "NastyBurger/NastyBurger"); w = ues.get_editor_world()
    FZ = -174.0
    acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
    tops = []
    for label, a in sorted(acts.items()):
        if label in ("Table", "Booth Table", "Friends Table") or (label.startswith(("Table", "Booth Table", "Friends Table")) and "Leg" not in label):
            o, e = a.get_actor_bounds(False); tops.append(unreal.Vector(o.x, o.y, o.z + e.z + 20.0))
    loc = unreal.Vector(1300.0, 450.0, FZ + 250.0)
    lady = acts.get("M9 Lunch Lady") or eas.spawn_actor_from_class(eal.load_blueprint_class(BP), loc, unreal.Rotator(0, 0, 180))
    lady.modify(); lady.set_actor_label("M9 Lunch Lady"); lady.set_folder_path("Missions/M9"); lady.set_actor_location(loc, False, False)
    lady.set_actor_scale3d(unreal.Vector(1.7, 1.7, 1.7))
    if tops: lady.set_editor_property("orb_spawns", tops)
    old = acts.get("M9 Lunch Lady (stand-in)")
    if old: old.modify(); old.set_editor_property("wave_tag", "M9_Boss_Retired"); old.set_folder_path("Missions/M9/Retired")
    print("Nasty Burger: Lunch Lady placed, orb tables:", len(tops), [(round(v.x), round(v.y), round(v.z)) for v in tops][:8], "| stand-in retired:", bool(old),
          "| save_map:", unreal.EditorLoadingAndSavingUtils.save_map(w, M + "NastyBurger/NastyBurger"))

def open_world():
    guard()
    w = ues.get_editor_world()
    if w.get_name() != "OpenWorldMap":
        assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map: nothing changed"
        les.load_level(M + "OpenWorld/OpenWorldMap"); w = ues.get_editor_world()
    WP = unreal.WorldPartitionBlueprintLibrary
    WP.load_actors([d.guid for d in WP.get_actor_descs() if str(d.label).startswith("Parked Car") or "Fenton" in str(d.label)])
    acts = eas.get_all_level_actors()
    home = unreal.Vector(-46365.0, -28232.0, 0.0)          # the family car's spot
    doors = [a for a in acts if isinstance(a, unreal.DPLevelDoor) and a.get_actor_location().distance(home) < 4000.0]
    door = min(doors, key=lambda a: a.get_actor_location().distance(home)) if doors else None
    C = door.get_actor_location() if door else home; R = 4000.0
    parked = [a for a in acts if isinstance(a, unreal.DPTrafficCar) and a.get_editor_property("parked")]
    def flat(a, b): return math.hypot(a.x - b.x, a.y - b.y)
    moved = []
    for car in parked:
        p = car.get_actor_location()
        if flat(p, C) >= R: continue
        f = car.get_actor_forward_vector(); f = unreal.Vector(f.x, f.y, 0.0)
        best = None
        for sign in (1.0, -1.0):        # along the kerb, whichever way leaves the frontage
            d = 0.0
            while d < 9000.0:
                d += 300.0; q = unreal.Vector(p.x + f.x * d * sign, p.y + f.y * d * sign, p.z)
                if flat(q, C) < R + 200.0: continue
                if any(o is not car and flat(o.get_actor_location(), q) < 650.0 for o in parked): continue
                if best is None or d < best[0]: best = (d, q)
                break
        if not best: print("  could not find room for", car.get_actor_label()); continue
        q = best[1]
        q = unreal.Vector(q.x, q.y, floor_under(w, q, car) + (p.z - floor_under(w, p, car)))      # same height above the ground as before
        car.modify(); car.set_actor_location(q, False, False)
        moved.append((car.get_actor_label(), round(best[0])))
    print("Fenton frontage centre:", (round(C.x), round(C.y)), "door:", door.get_actor_label() if door else None, "| parked cars moved:", moved,
          "| saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))

def floor_under(w, p, car):
    hit = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(p.x, p.y, p.z + 600.0), unreal.Vector(p.x, p.y, p.z - 1500.0), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [car], unreal.DrawDebugTrace.NONE, True)
    return hit.to_tuple()[4].z if hit else p.z
