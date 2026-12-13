"""Checks a block-out map: are the arrival point, the way out, characters and mission pieces clear of the new shapes?"""
import unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
solid = []
for a in eas.get_all_level_actors():
    if str(a.get_folder_path()).startswith("Blockout") and isinstance(a, unreal.StaticMeshActor) and a.static_mesh_component.get_collision_enabled() != unreal.CollisionEnabled.NO_COLLISION:
        o, e = a.get_actor_bounds(False); solid.append((a.get_actor_label(), o, e))
bad = 0
for a in eas.get_all_level_actors():
    cn = a.get_class().get_name(); f = str(a.get_folder_path())
    if f.startswith("Blockout") and cn != "DPCitizenPath": continue
    if cn in ("PlayerStart", "BP_TeleportZone_C", "DPStoryNPC", "DPInteractPoint", "DPGhostWave", "DPBusStop", "DPCitizenPath", "DPObjectiveTrigger") or cn.startswith("BP_Sam") or cn.startswith("BP_Plasmius"):
        pts = [a.get_actor_location()]
        if cn == "DPCitizenPath":
            sp = a.get_editor_property("spline"); n = max(2, a.get_editor_property("citizen_count")); L = sp.get_spline_length()
            pts = [sp.get_location_at_distance_along_spline(L * i / (n - 1), unreal.SplineCoordinateSpace.WORLD) + unreal.Vector(0, 0, 70) for i in range(n)]
        for p in pts:
            for label, o, e in solid:
                if abs(p.x - o.x) < e.x + 35 and abs(p.y - o.y) < e.y + 35 and abs(p.z - o.z) < e.z + 60 and e.z > 6:
                    print("  BLOCKED:", a.get_actor_label(), "(%d, %d, %d)" % (p.x, p.y, p.z), "by", label); bad += 1; break
print(w.get_name(), "solid pieces:", len(solid), "problems:", bad)
