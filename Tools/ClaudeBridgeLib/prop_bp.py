"""Helpers for the reusable prop Blueprints: placeholder material instances, OBJ part import, and Blueprints put
together from one static mesh component per part. Safe to run again: a Blueprint that exists keeps its asset (so
placed copies stay linked) and has its parts rebuilt."""
import unreal
eal = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary
SRC = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + "SourceAssets/Props/obj/"
CUBE = "/Engine/BasicShapes/Cube.Cube"
CYL = "/Engine/BasicShapes/Cylinder.Cylinder"
MATS = "/Game/Props/Materials"

def mi(name, color, rough=0.6, metal=0.0):
    path = "%s/%s" % (MATS, name)
    m = eal.load_asset(path) if eal.does_asset_exist(path) else AT.create_asset(name, MATS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    m.set_editor_property("parent", eal.load_asset("/Game/Materials/Master/M_Placeholder"))
    MEL.set_material_instance_vector_parameter_value(m, "Color", unreal.LinearColor(color[0], color[1], color[2], 1.0))
    MEL.set_material_instance_scalar_parameter_value(m, "Roughness", rough)
    MEL.set_material_instance_scalar_parameter_value(m, "Metallic", metal)
    MEL.update_material_instance(m); eal.save_asset(path, only_if_is_dirty=False)
    return m

def import_parts(prop, names):
    """OBJ files from SourceAssets/Props/obj -> /Game/Props/<prop>/Meshes, each with a simple box collision."""
    dest = "/Game/Props/%s/Meshes" % prop; out = {}
    sme = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    for n in names:
        path = "%s/%s" % (dest, n)
        if not eal.does_asset_exist(path):
            t = unreal.AssetImportTask(); t.filename = SRC + n + ".obj"; t.destination_path = dest; t.automated = True; t.replace_existing = True; t.save = False
            AT.import_asset_tasks([t])
            # the OBJ importer can also make a material per file; the Blueprint sets its own, so drop any it made here
            for a in eal.list_assets(dest, recursive=False):
                if not a.split(".")[0].split("/")[-1].startswith("SM_"): eal.delete_asset(a.split(".")[0])
        m = eal.load_asset(path)
        sme.remove_collisions(m); sme.add_simple_collisions(m, unreal.ScriptCollisionShapeType.BOX)
        eal.save_asset(path, only_if_is_dirty=False); out[n] = m
    return out

def make_bp(path, parts, parent_class=unreal.Actor):
    """parts: list of dicts {name, mesh, mat (or list), loc, rot=(pitch,yaw,roll), scale, collision=True, cls=None}."""
    sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    SL = unreal.SubobjectDataBlueprintFunctionLibrary
    folder, name = path.rsplit("/", 1)
    if eal.does_asset_exist(path):
        bp = eal.load_asset(path)
    else:
        f = unreal.BlueprintFactory(); f.set_editor_property("parent_class", parent_class)
        bp = AT.create_asset(name, folder, unreal.Blueprint, f)
    handles = sds.k2_gather_subobject_data_for_blueprint(bp)
    root = None; old = []
    for h in handles:
        d = SL.get_data(h)
        if SL.is_root_actor(d): continue
        if SL.is_default_scene_root(d) or (SL.is_root_component(d)): root = root or h; continue
        if not SL.is_inherited_component(d): old.append(h)
    if old: sds.delete_subobjects(handles[0], old, bp)
    made = {}
    for p in parts:
        parent = made.get(p.get("parent"), root)
        h, why = sds.add_new_subobject(unreal.AddNewSubobjectParams(parent_handle=parent, new_class=p.get("cls", unreal.StaticMeshComponent), blueprint_context=bp))
        if not SL.is_handle_valid(h): raise RuntimeError("could not add %s: %s" % (p["name"], why))
        sds.rename_subobject(h, unreal.Text(p["name"]))
        c = SL.get_object_for_blueprint(SL.get_data(h), bp)
        if p.get("mesh"): c.set_editor_property("static_mesh", eal.load_asset(p["mesh"]) if isinstance(p["mesh"], str) else p["mesh"])
        mats = p.get("mat")
        if mats:
            mats = mats if isinstance(mats, (list, tuple)) else [mats]
            c.set_editor_property("override_materials", [eal.load_asset(m) if isinstance(m, str) else m for m in mats])
        c.set_editor_property("relative_location", unreal.Vector(*p.get("loc", (0, 0, 0))))
        r = p.get("rot", (0, 0, 0)); c.set_editor_property("relative_rotation", unreal.Rotator(roll=r[2], pitch=r[0], yaw=r[1]))
        c.set_editor_property("relative_scale3d", unreal.Vector(*p.get("scale", (1, 1, 1))))
        if p.get("collision", True) is False:
            c.set_collision_profile_name("NoCollision")
        if "props" in p:
            for k, v in p["props"].items(): c.set_editor_property(k, v)
        made[p["name"]] = h
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    eal.save_asset(path, only_if_is_dirty=False)
    return bp

def box(name, x0, x1, y0, y1, z0, z1, mat, **kw):
    """A part made from the engine cube, given as its min/max corners in the Blueprint's space (cm)."""
    d = dict(name=name, mesh=CUBE, mat=mat, loc=((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2),
             scale=((x1 - x0) / 100.0, (y1 - y0) / 100.0, (z1 - z0) / 100.0)); d.update(kw); return d
