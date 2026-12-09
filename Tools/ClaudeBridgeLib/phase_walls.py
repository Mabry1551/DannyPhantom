"""Intangibility through interior walls. Danny's intangibility ignores "world dynamic" things, so the walls are
switched to that kind; floors and ceilings stay solid.
 - Casper High: the interior walls, dividers and locked door panels (the outer brick shell stays solid).
 - Fenton Works: the house is one mesh, so the whole mesh becomes phaseable and an invisible copy of every flat
   surface in it (floors, stair steps, bed and counter tops) is added to stand on, plus invisible outer limits.
   The lab floor over the sub-basement is left open so he can sink through it.
Also adds Ember's line for an invisible Danny. Handles whichever map is loaded. Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue")
before = dt.export_to_csv_string().splitlines()
new = ['Ember_Invisible_1,"Ember","None","Vanish all you like, ghost kid. I\'ll just turn the lights on.","0.000000","None"']
have = {l.split(",")[0] for l in before}; add = [l for l in new if l.split(",")[0] not in have]
if add:
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add))
    after = dt.export_to_csv_string().splitlines()
    if after[:len(before)] != before or len(after) != len(before) + len(add):
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
    print("dialogue row added:", eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
if w.get_name() == "Casper_High":
    n = 0
    for a in eas.get_all_level_actors():
        f, l = str(a.get_folder_path()), a.get_actor_label()
        if f.startswith("School/Interior") and isinstance(a, unreal.StaticMeshActor) and any(k in l for k in ("Wall", "Divider", "Door")):
            a.modify(); a.static_mesh_component.set_collision_profile_name("BlockAllDynamic"); n += 1
    print("Casper High: interior wall pieces Danny can phase through:", n)
    print("saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/CasperHigh/Casper_High"))
elif w.get_name() == "FentonWorks":
    house = acts["Boolean3"]; hc = house.static_mesh_component
    o, e = house.get_actor_bounds(False)
    x0, x1, y0, y1, z0, z1 = o.x - e.x, o.x + e.x, o.y - e.y, o.y + e.y, o.z - e.z, o.z + e.z
    STEP = 25.0
    def hits_down(x, y):
        """Every upward-facing surface under (x, y), top to bottom: [(z, actor)]"""
        out, z = [], z1 + 50.0
        for _ in range(12):
            h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, z), unreal.Vector(x, y, z0 - 700.0), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)
            if not h: break
            t = h.to_tuple()
            if t[7].z > 0.85: out.append((t[4].z, t[9]))
            z = t[4].z - 4.0
        return out
    nx, ny = int((x1 - x0) / STEP), int((y1 - y0) / STEP)
    layers = {}          # height bucket -> set of (ix, iy)
    open_cells = 0
    for ix in range(nx):
        for iy in range(ny):
            hs = hits_down(x0 + (ix + 0.5) * STEP, y0 + (iy + 0.5) * STEP)
            over_basement = any(a and str(a.get_folder_path()).startswith("SubBasement") for _, a in hs)
            for z, a in hs:
                if a != house: continue
                if over_basement and abs(z - (-317.0)) < 12.0: open_cells += 1; continue          # the lab floor over the sub-basement stays open
                layers.setdefault(round(z / 4.0) * 4.0, set()).add((ix, iy))
    boxes = []
    for z, cells in sorted(layers.items()):
        if len(cells) < 3: continue
        cells = set(cells)
        while cells:          # greedy rectangles
            ix, iy = min(cells)
            w_ = 1
            while (ix + w_, iy) in cells: w_ += 1
            h_ = 1
            while all((ix + k, iy + h_) in cells for k in range(w_)): h_ += 1
            for k in range(w_):
                for m in range(h_): cells.discard((ix + k, iy + m))
            boxes.append(unreal.Box(unreal.Vector(x0 + ix * STEP, y0 + iy * STEP, z - 12.0), unreal.Vector(x0 + (ix + w_) * STEP, y0 + (iy + h_) * STEP, z - 1.5)))
    TH = 120.0          # outer limits: he cannot walk out of the house into nothing
    limits = [unreal.Box(unreal.Vector(x0 - TH, y0 - TH, z0 - 700), unreal.Vector(x0, y1 + TH, z1 + TH)), unreal.Box(unreal.Vector(x1, y0 - TH, z0 - 700), unreal.Vector(x1 + TH, y1 + TH, z1 + TH)),
              unreal.Box(unreal.Vector(x0, y0 - TH, z0 - 700), unreal.Vector(x1, y0, z1 + TH)), unreal.Box(unreal.Vector(x0, y1, z0 - 700), unreal.Vector(x1, y1 + TH, z1 + TH)),
              unreal.Box(unreal.Vector(x0, y0, z1), unreal.Vector(x1, y1, z1 + TH))]
    for label, bs in (("Phase Floors (solid surfaces while intangible)", boxes), ("Phase Limits (edge of the house)", limits)):
        a = acts.get(label) or eas.spawn_actor_from_class(unreal.DPCollisionBoxes, unreal.Vector(o.x, o.y, o.z), unreal.Rotator(0, 0, 0))
        a.set_actor_label(label); a.set_folder_path("Phasing"); a.set_editor_property("boxes", bs)
        print(label, "boxes:", len(a.get_editor_property("boxes")))
    house.modify(); hc.set_collision_profile_name("BlockAllDynamic")
    print("house mesh is now phaseable; surface heights kept solid:", [(z, len(c)) for z, c in sorted(layers.items()) if len(c) >= 40][:24], "| lab cells left open over the sub-basement:", open_cells)
    print("saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))
