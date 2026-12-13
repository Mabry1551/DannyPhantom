"""Pass 1 (12 Dec) level changes. NEEDS BUILD b860 OR LATER and pass1_dec12_assets.py run first. Opens three maps in turn,
so it stops at once if anything is unsaved or Play is running. Prints every change; anything it cannot find is listed, not guessed.
Fenton Works: furniture/props Danny can pass through when intangible (floors, ceilings, walls, stairs, doors and the
'Phase' set-up are left alone); the invitation onto the kitchen table; the bookshelf speaker in Jazz's room; the family's
house routine (Jazz: desk/sofa/kitchen, Maddie: lab/kitchen, Jack: lab/garage/sofa).
Open world: Sam and Tucker walk off after the concert; the family van is the M10 mission van; the old M10 stand-in box is hidden.
Nasty Burger: things on the roof stop casting shadows inside."""
import unreal
eal = unreal.EditorAssetLibrary; eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem); les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
if not hasattr(unreal, "DPHouseRoutine"): raise RuntimeError("this needs build b860 first: nothing was changed")
if not eal.does_asset_exist("/Game/Environment/Props/SM_Speaker_Bookshelf"): raise RuntimeError("run pass1_dec12_assets.py first")
dirty = [str(p.get_name()) for p in list(unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()) + list(unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages())]
if dirty: raise RuntimeError("unsaved changes, nothing done: %s" % dirty[:8])
lab = lambda a: a.get_actor_label(); low = lambda a: a.get_actor_label().lower()
def find(*words, cls=None, acts=None):
    out = [a for a in (acts or eas.get_all_level_actors()) if all(w.lower() in low(a) for w in words)]
    return [a for a in out if cls is None or isinstance(a, cls)]
def bounds(a): o, e = a.get_actor_bounds(False); return o, e
def save():
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True); print("  saved")
def open_map(p):
    les.load_level(p); acts = eas.get_all_level_actors(); print("== %s (%d actors loaded)" % (p.split("/")[-1], len(acts))); return acts
# ---------------- Fenton Works
acts = open_map("/Game/ThirdPerson/Maps/FentonWorks/FentonWorks")
KEEP = ("floor", "ceiling", "wall", "roof", "shell", "phase", "door", "ground", "stair", "step", "landing", "foundation", "limit", "basement", "frame", "window")
changed, kept = [], 0
for a in acts:
    if not isinstance(a, unreal.StaticMeshActor): continue
    c = a.static_mesh_component; o, e = bounds(a); folder = str(a.get_folder_path()).lower()
    if any(k in low(a) or k in folder for k in KEEP) or (e.x > 300 and e.y > 300) or (e.z > 120 and min(e.x, e.y) < 20): kept += 1; continue
    if c.get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION or c.get_collision_object_type() != unreal.CollisionChannel.ECC_WORLD_STATIC: continue
    c.set_collision_object_type(unreal.CollisionChannel.ECC_WORLD_DYNAMIC); a.modify(); changed.append(lab(a))
print("  pass-through when intangible: %d props (left solid: %d structural)" % (len(changed), kept)); print("   ", changed[:60])
inv = find("invitation"); table = find("kitchen", "table") or find("dining", "table") or find("table")
if inv and table:
    o, e = bounds(table[0])
    for i in inv: i.set_actor_location(unreal.Vector(o.x, o.y, o.z + e.z + 1), False, False)
    print("  invitation", [lab(i) for i in inv], "-> on", lab(table[0]))
else: print("  NOT FOUND invitation:", [lab(i) for i in inv], "table:", [lab(t) for t in table])
spk = find("speaker")
for s in spk:
    comps = s.get_components_by_class(unreal.StaticMeshComponent)
    if comps: comps[0].set_static_mesh(eal.load_asset("/Game/Environment/Props/SM_Speaker_Bookshelf")); comps[0].set_editor_property("override_materials", []); s.modify(); print("  speaker model on", lab(s))
if not spk: print("  NOT FOUND: Jazz's room speaker")
def spot(anchor, name):
    """a marker on the floor beside a piece of furniture, on the side with room to stand."""
    o, e = bounds(anchor); world = unreal.EditorLevelLibrary.get_editor_world()
    for d in (unreal.Vector(1, 0, 0), unreal.Vector(-1, 0, 0), unreal.Vector(0, 1, 0), unreal.Vector(0, -1, 0)):
        p = unreal.Vector(o.x + d.x * (abs(d.x) * e.x + abs(d.y) * e.y + 55), o.y + d.y * (abs(d.x) * e.x + abs(d.y) * e.y + 55), o.z - e.z + 90)
        side = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(o.x, o.y, p.z), p, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [anchor], unreal.DrawDebugTrace.NONE, True)
        down = unreal.SystemLibrary.line_trace_single(world, p, p - unreal.Vector(0, 0, 200), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [anchor], unreal.DrawDebugTrace.NONE, True)
        if (side is None or not side.to_tuple()[0]) and down and down.to_tuple()[0]:
            t = eas.spawn_actor_from_class(unreal.TargetPoint, down.to_tuple()[4] + unreal.Vector(0, 0, 2), unreal.Rotator(0, 0, unreal.MathLibrary.find_look_at_rotation(p, o).yaw))
            t.set_actor_label("Routine " + name); t.set_folder_path("Routine"); return t
    print("   no free floor beside", lab(anchor)); return None
for old in find("routine "): eas.destroy_actor(old)
for old in [a for a in eas.get_all_level_actors() if isinstance(a, unreal.DPHouseRoutine)]: eas.destroy_actor(old)
acts = eas.get_all_level_actors(); chars = [a for a in acts if isinstance(a, unreal.Character)]
def person(n): c = [a for a in chars if n.lower() in low(a)]; return c[0] if c else None
def anchor(*alts):
    for words in alts:
        f = [a for a in find(*words, acts=acts) if not isinstance(a, unreal.Character)]
        if f: return f[0]
    return None
plan = {"Jazz": [("Jazz desk", [("jazz", "desk"), ("desk",)]), ("Jazz sofa", [("sofa",), ("couch",)]), ("Jazz kitchen", [("kitchen", "counter"), ("kitchen", "table"), ("fridge",), ("kitchen",)])],
        "Maddie": [("Maddie lab", [("lab", "bench"), ("lab", "table"), ("lab", "console"), ("lab", "computer"), ("lab", "desk")]), ("Maddie kitchen", [("stove",), ("kitchen", "counter"), ("kitchen",)])],
        "Jack": [("Jack lab", [("lab", "workbench"), ("lab", "table"), ("lab", "console")]), ("Jack garage", [("garage",), ("workbench",), ("fridge",)]), ("Jack sofa", [("tv",), ("television",), ("sofa",), ("couch",)])]}
away = {"Jazz": ([], []), "Maddie": ([], []), "Jack": ([], ["M10"])}
members = []
for who, spots in plan.items():
    p = person(who)
    if not p: print("  NOT FOUND:", who); continue
    pts = [t for t in (spot(a, n) for n, alts in spots for a in [anchor(*alts)] if a) if t]
    fol = [a for a in acts if who.lower() in low(a) and a is not p and not isinstance(a, unreal.Character) and any(k in low(a) for k in ("talk", "interact", "chat"))]
    m = unreal.DPRoutineMember(); m.set_editor_property("who", p); m.set_editor_property("spots", pts); m.set_editor_property("followers", fol)
    m.set_editor_property("away_missions", [unreal.Name(x) for x in away[who][0]]); m.set_editor_property("away_at_night_in_missions", [unreal.Name(x) for x in away[who][1]])
    members.append(m); print("  routine", who, "spots:", [lab(t) for t in pts], "talk points follow:", [lab(f) for f in fol])
r = eas.spawn_actor_from_class(unreal.DPHouseRoutine, unreal.Vector(0, 0, 0)); r.set_actor_label("House Routine"); r.set_folder_path("Routine"); r.set_editor_property("members", members)
save()
# ---------------- Open world
acts = open_map("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap")
for n in ("M8 Sam", "M8 Tucker"):
    f = [a for a in acts if lab(a) == n]
    for a in f: a.set_editor_property("walk_off_at_mission_end", True); a.modify()
    print("  walk off after the concert:", n, bool(f))
cars = [a for a in acts if isinstance(a, unreal.VehDrivableCar)]; van = ([c for c in cars if "van" in low(c) or "fenton" in low(c)] or (cars if len(cars) == 1 else [None]))[0]
print("  drivable cars:", [lab(c) for c in cars])
if van:
    van.set_editor_property("story_missions", [unreal.Name("M10")]); van.modify(); print("  M10 uses the family van:", lab(van))
    for a in find("m10", "van", acts=acts) + find("m10", "car", acts=acts):
        if a is van or isinstance(a, unreal.VehDrivableCar): continue
        if isinstance(a, unreal.StaticMeshActor):
            a.set_actor_hidden_in_game(True); a.set_actor_enable_collision(False); a.set_is_temporarily_hidden_in_editor(True); print("   hid old stand-in", lab(a))
        else:
            vo, ve = bounds(van); a.set_actor_location(unreal.Vector(vo.x, vo.y + ve.y + 60, a.get_actor_location().z), False, False); print("   moved", lab(a), "beside the van")
else: print("  NOT SURE which car is the family van; nothing changed")
save()
# ---------------- Nasty Burger
acts = open_map("/Game/ThirdPerson/Maps/NastyBurger/NastyBurger")
ceil = [a for a in acts if any(k in low(a) for k in ("ceiling", "roof"))]
if ceil:
    top = min(bounds(c)[0].z for c in ceil); off = []
    for a in acts:
        if a in ceil: continue
        o, e = bounds(a)
        if o.z - e.z < top - 5: continue
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            if c.get_editor_property("cast_shadow"):
                c.set_editor_property("cast_shadow", False); off.append(lab(a))
    print("  roof things no longer shadow the inside:", sorted(set(off)))
else: print("  NOT FOUND: ceiling/roof in Nasty Burger")
save()
