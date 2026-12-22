"""Dec 17, stage D item 4a: the rift. Mesh SM_RiftTear (jagged tear, from SourceAssets/FX/make_rift_mesh.py), material
M_Rift (dark core, bright green ragged rim, flicker), effects NS_Rift (sparks drifting off it) and NS_RiftClose (the
burst when it shuts), the dialogue (all original), and mission M10b "The Rift" between M10 and M11. The Subdivision no
longer gives the Ecto Beam (code). Backs up M10 first. Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary; AT = unreal.AssetToolsHelpers.get_asset_tools(); MEL = unreal.MaterialEditingLibrary
W = unreal.DPWorldTools; T = unreal.DPObjectiveType
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
FX = "/Game/FX/Rift"; SRC = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + "SourceAssets/FX/obj/"; TMP = "/Game/FX/_Import"

# ---- mesh
final = FX + "/SM_RiftTear"
if not eal.does_asset_exist(final):
    t = unreal.AssetImportTask(); t.filename = SRC + "SM_RiftTear.obj"; t.destination_path = TMP; t.automated = True; t.replace_existing = True; t.save = False
    AT.import_asset_tasks([t])
    for a in eal.list_assets(TMP, recursive=False):
        p = a.split(".")[0]
        if p.split("/")[-1] != "SM_RiftTear": eal.delete_asset(p)
    assert eal.rename_asset(TMP + "/SM_RiftTear", final), "could not move the rift mesh"
    unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).remove_collisions(eal.load_asset(final))
mesh = eal.load_asset(final); b = mesh.get_bounding_box(); print("tear bounds", b.min, b.max)

# ---- material
MP = FX + "/M_Rift"
if not eal.does_asset_exist(MP):
    m = AT.create_asset("M_Rift", FX, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT); m.set_editor_property("two_sided", True)
    X = unreal.MaterialExpression
    uv = MEL.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -900, 0)
    mask = MEL.create_material_expression(m, unreal.MaterialExpressionComponentMask, -750, 0); mask.set_editor_property("r", True); mask.set_editor_property("g", False)
    MEL.connect_material_expressions(uv, "", mask, "")
    pw = MEL.create_material_expression(m, unreal.MaterialExpressionPower, -600, 0); pw.set_editor_property("const_exponent", 3.0)
    MEL.connect_material_expressions(mask, "", pw, "Base")
    a = MEL.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -600, -200); a.set_editor_property("constant", unreal.LinearColor(r=0.0, g=0.02, b=0.008, a=1.0))
    bb = MEL.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -600, -350); bb.set_editor_property("constant", unreal.LinearColor(r=0.5, g=7.0, b=1.2, a=1.0))
    lerp = MEL.create_material_expression(m, unreal.MaterialExpressionLinearInterpolate, -400, -150)
    MEL.connect_material_expressions(a, "", lerp, "A"); MEL.connect_material_expressions(bb, "", lerp, "B"); MEL.connect_material_expressions(pw, "", lerp, "Alpha")
    tm = MEL.create_material_expression(m, unreal.MaterialExpressionTime, -900, 250)
    sp = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -750, 250); sp.set_editor_property("const_b", 7.0)
    MEL.connect_material_expressions(tm, "", sp, "A")
    sn = MEL.create_material_expression(m, unreal.MaterialExpressionSine, -600, 250); MEL.connect_material_expressions(sp, "", sn, "")
    am = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -450, 250); am.set_editor_property("const_b", 0.15); MEL.connect_material_expressions(sn, "", am, "A")
    ad = MEL.create_material_expression(m, unreal.MaterialExpressionAdd, -300, 250); ad.set_editor_property("const_b", 0.85); MEL.connect_material_expressions(am, "", ad, "A")
    out = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -200, 0)
    MEL.connect_material_expressions(lerp, "", out, "A"); MEL.connect_material_expressions(ad, "", out, "B")
    MEL.connect_material_property(out, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(m); eal.save_asset(MP, only_if_is_dirty=False)
mesh.set_material(0, eal.load_asset(MP)); eal.save_asset(final, only_if_is_dirty=False)

# ---- effects
E = "/Niagara/DefaultAssets/Templates/Emitters/"; SPRITE = "/Niagara/DefaultAssets/DefaultSpriteMaterial.DefaultSpriteMaterial"
def system(name, template, params):
    path = FX + "/" + name
    s = eal.load_asset(path) if eal.does_asset_exist(path) else W.create_niagara_system(FX, name, [eal.load_asset(E + template)])
    names = [str(n) for n in W.get_niagara_rapid_parameters(s)]
    missed = [k for k, v in params.items() if W.set_niagara_rapid_parameter(s, "Constants.%s.%s" % (template, k), v if isinstance(v, (list, tuple)) else [v]) == 0]
    W.set_niagara_renderer_property(s, template, "Material", SPRITE)
    W.compile_niagara_system(s); eal.save_asset(path, only_if_is_dirty=False)
    print(name, "missed:", missed)
    if missed: print("   knobs:", [n for n in names if template in n])
system("NS_Rift", "Fountain", {"SpawnRate.SpawnRate": 35.0, "InitializeParticle.Color": [0.6, 5.0, 1.2, 1.0],
    "InitializeParticle.Lifetime Min": 0.8, "InitializeParticle.Lifetime Max": 1.8, "InitializeParticle.Uniform Sprite Size Min": 3.0,
    "InitializeParticle.Uniform Sprite Size Max": 9.0, "AddVelocity.Velocity": [0.0, 0.0, 60.0], "GravityForce.Gravity": [0.0, 0.0, 30.0]})
system("NS_RiftClose", "OmnidirectionalBurst", {"SpawnBurst_Instantaneous.Spawn Count": 300.0, "InitializeParticle.Color": [0.6, 6.0, 1.2, 1.0],
    "InitializeParticle.Lifetime Min": 0.5, "InitializeParticle.Lifetime Max": 1.3, "InitializeParticle.Uniform Sprite Size Min": 5.0,
    "InitializeParticle.Uniform Sprite Size Max": 16.0, "RandomRangeFloat.Minimum": 400.0, "RandomRangeFloat.Maximum": 1300.0,
    "ShapeLocation.Sphere Radius": 80.0, "SolveForcesAndVelocity.Speed Limit": 2000.0, "EmitterState.MaxDistance": 20000.0})

# ---- dialogue (all original)
D = {
 "M10b_Start": [("Sam", "Danny, it's Sam. There's a weird green light flickering behind my house, and it's humming."),
                ("Danny", "Green and humming usually means ghost. I'm on my way.")],
 "M10b_Touched": [("Danny", "Whoa! Something just went right through me. My hands won't stop glowing.")],
 "M10b_End": [("Danny", "It's gone. And I think it left me a little going-away present.")],
}
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue"); before = dt.export_to_csv_string().splitlines()
def drow(key, who, line): return '%s,"%s","None","%s","0.000000","None"' % (key, who, line)
have = {l.split(",")[0] for l in before}
add = [drow("%s_%d" % (k, i + 1), who, line) for k, ls in D.items() for i, (who, line) in enumerate(ls) if "%s_%d" % (k, i + 1) not in have]
if add:
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add)); after = dt.export_to_csv_string().splitlines()
    if after[:len(before)] != before or len(after) != len(before) + len(add):
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
    print("dialogue rows added:", len(add), eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))

# ---- mission M10b, between M10 and M11
A1 = "/Game/Missions/Act1/"; P = A1 + "DA_M10b_TheRift"
def step(text, typ, tag, **kw):
    o = unreal.DPObjective(); o.set_editor_property("text", unreal.Text(text)); o.set_editor_property("type", typ); o.set_editor_property("target_tag", tag)
    for k, v in kw.items(): o.set_editor_property(k, unreal.Text(v) if k.startswith("tip") else v)
    return o
m = eal.load_asset(P) if eal.does_asset_exist(P) else AT.create_asset("DA_M10b_TheRift", A1[:-1], unreal.DPMissionData, unreal.DataAssetFactory())
m.set_editor_property("mission_id", "M10b"); m.set_editor_property("title", unreal.Text("The Rift"))
m.set_editor_property("objectives", [
    step("Head outside", T.REACH_MAP, "OpenWorldMap", dialogue_on_start="M10b_Start", waypoint_tag="DP_WayOut"),
    step("Find the green light behind Sam's house", T.INTERACT, "M10b_Rift", waypoint_tag="M10b_RiftSpot", open_town_map_at_tag="M10b_RiftSpot", dialogue_on_complete="M10b_Touched"),
    step("Close the rift: hold the Ecto Beam on it", T.CUSTOM, "M10b_RiftClosed", waypoint_tag="M10b_RiftSpot", dialogue_on_complete="M10b_End",
         tip_on_start="Go ghost, pick Ecto Beam on the attack wheel, then hold the attack button with the beam on the rift.")])
m11 = unreal.load_asset(A1 + "DA_M11_GhostInTheMachine"); m.set_editor_property("next_mission", m11)
print("M10b saved:", eal.save_asset(P, only_if_is_dirty=False))
P10 = A1 + "DA_M10_TheHunter"; B10 = "/Game/_Backups/Rift/DA_M10_TheHunter"
if not eal.does_asset_exist(B10): eal.duplicate_asset(P10, B10); eal.save_asset(B10, only_if_is_dirty=False)
m10 = eal.load_asset(P10); print("M10 next was:", m10.get_editor_property("next_mission"))
m10.set_editor_property("next_mission", m); print("M10 -> M10b -> M11 | saved:", eal.save_asset(P10, only_if_is_dirty=False))
