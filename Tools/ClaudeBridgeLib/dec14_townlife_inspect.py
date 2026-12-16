"""Read-only look at the open world for the town life placement: lanes, junctions, houses, doors, parked cars,
the school, the burger place and the park. Writes tmp/townlife_world.json. Puts the editor back on the map it was on."""
import json, math, unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = ues.get_editor_world()
start_map = w.get_outermost().get_name()
dirty = [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()]
print("editor map:", start_map, "unsaved maps:", dirty)
if w.get_name() != "OpenWorldMap":
    assert not dirty, "unsaved map"
    les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap"); w = ues.get_editor_world()
WP = unreal.WorldPartitionBlueprintLibrary
descs = list(WP.get_actor_descs())
out = {"descs": []}
want = []
for d in descs:
    lab = str(d.label); cls = d.native_class.get_name() if d.native_class else "?"
    b = d.bounds
    out["descs"].append([lab, cls, round(b.min.x), round(b.min.y), round(b.min.z), round(b.max.x), round(b.max.y), round(b.max.z)])
    if cls in ("DPTrafficLane", "DPJunction", "DPTrafficCar", "DPLevelDoor", "DPCitizenPath", "DPBusStop", "DPTownLife") or lab.startswith(("BP_GenericHouse", "BP_CasperHigh", "Parked Car")) \
       or any(k in lab.lower() for k in ("burger", "park", "fountain", "bench", "playground", "school", "casper", "hot-dog", "hotdog", "cart")):
        want.append(d.guid)
WP.load_actors(want)
acts = list(eas.get_all_level_actors())
def v(p): return [round(p.x), round(p.y), round(p.z)]
def bounds(a):
    o, e = a.get_actor_bounds(False); return [round(o.x - e.x), round(o.y - e.y), round(o.z - e.z), round(o.x + e.x), round(o.y + e.y), round(o.z + e.z)]
lanes = {}; juncs = {}; houses = []; doors = []; cars = []; paths = []; misc = []
for a in acts:
    lab = a.get_actor_label(); cls = a.get_class().get_name()
    try:
        if isinstance(a, unreal.DPTrafficLane):
            sp = a.get_editor_property("spline"); n = sp.get_number_of_spline_points()
            lanes[lab] = {"pts": [v(sp.get_location_at_spline_point(i, unreal.SplineCoordinateSpace.WORLD)) for i in range(n)], "len": round(sp.get_spline_length()),
                          "next": [x.get_actor_label() for x in a.get_editor_property("next") if x], "end": (a.get_editor_property("end_junction").get_actor_label() if a.get_editor_property("end_junction") else None),
                          "tunnel": bool(a.get_editor_property("ends_in_tunnel")), "street": str(a.get_editor_property("street")), "spatial": bool(a.get_editor_property("is_spatially_loaded")), "speed": a.get_editor_property("speed_limit")}
        elif isinstance(a, unreal.DPJunction):
            juncs[lab] = {"at": v(a.get_actor_location()), "control": str(a.get_editor_property("control")), "spatial": bool(a.get_editor_property("is_spatially_loaded"))}
        elif isinstance(a, unreal.DPTrafficCar):
            cars.append({"label": lab, "at": v(a.get_actor_location()), "yaw": round(a.get_actor_rotation().yaw), "parked": bool(a.get_editor_property("parked")), "folder": str(a.get_folder_path())})
        elif isinstance(a, unreal.DPLevelDoor):
            d = {"label": lab, "at": v(a.get_actor_location()), "yaw": round(a.get_actor_rotation().yaw), "tags": [str(t) for t in a.tags], "folder": str(a.get_folder_path()), "bounds": bounds(a)}
            for p in ("level", "level_name", "target_level", "destination", "spawn_tag", "target_tag", "prompt"):
                try: d[p] = str(a.get_editor_property(p))
                except Exception: pass
            doors.append(d)
        elif isinstance(a, unreal.DPCitizenPath):
            d = {"label": lab, "count": a.get_editor_property("citizen_count")}
            for p in ("walk_animation", "idle_animation"):
                x = a.get_editor_property(p); d[p] = x.get_path_name() if x else None
            for p in ("citizen_classes", "kinds", "citizen_class", "looks", "people"):
                try:
                    x = a.get_editor_property(p); d[p] = [c.get_path_name() if c else None for c in x] if isinstance(x, (list, unreal.Array)) else (x.get_path_name() if x else None)
                except Exception: pass
            paths.append(d)
        elif lab.startswith("BP_GenericHouse"):
            houses.append({"label": lab, "cls": cls, "at": v(a.get_actor_location()), "yaw": round(a.get_actor_rotation().yaw, 1), "scale": round(a.get_actor_scale3d().x, 3), "bounds": bounds(a), "spatial": bool(a.get_editor_property("is_spatially_loaded"))})
        elif any(k in lab.lower() for k in ("burger", "park", "fountain", "bench", "playground", "school", "casper", "hot-dog", "hotdog", "cart")) or isinstance(a, unreal.DPBusStop):
            misc.append({"label": lab, "cls": cls, "at": v(a.get_actor_location()), "yaw": round(a.get_actor_rotation().yaw), "bounds": bounds(a), "folder": str(a.get_folder_path())})
    except Exception as e:
        print("skip", lab, e)
# the citizen Blueprint looks
looks = sorted(str(x) for x in unreal.EditorAssetLibrary.list_assets("/Game/Characters/NPCs/Citizens", recursive=True, include_folder=False))
out.update({"lanes": lanes, "junctions": juncs, "houses": houses, "doors": doors, "cars": cars, "paths": paths[:6], "npaths": len(paths), "misc": misc, "looks": looks})
p = unreal.Paths.project_saved_dir() + "ClaudeBridge/tmp/townlife_world.json"
json.dump(out, open(p, "w"), indent=0)
print("lanes %d junctions %d houses %d doors %d cars %d paths %d misc %d descs %d" % (len(lanes), len(juncs), len(houses), len(doors), len(cars), len(paths), len(misc), len(out["descs"])))
print("spatially loaded lanes:", sum(1 for l in lanes.values() if l["spatial"]), "junctions:", sum(1 for j in juncs.values() if j["spatial"]))
# back to the map the editor was on (nothing was changed here; loading actors does not dirty the map)
now_dirty = [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()]
print("unsaved maps now:", now_dirty)
if start_map != w.get_outermost().get_name() and not now_dirty:
    les.load_level(start_map); print("editor back on", start_map)
