"""Dec 17, stage B: ice block mesh + material, ice shatter and Ember shield-burst effects, Ember's ring mesh,
new balance rows, and the Ghostly Wail fixed in BP_MainCharacter (its hit went to Danny himself). Rerunnable."""
import unreal
eal = unreal.EditorAssetLibrary; AT = unreal.AssetToolsHelpers.get_asset_tools(); MEL = unreal.MaterialEditingLibrary
W = unreal.DPWorldTools; G = unreal.DPBlueprintGraphTools
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
SRC = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + "SourceAssets/FX/obj/"
TMP = "/Game/FX/_Import"
def import_obj(name, dest):
    final = dest + "/" + name
    if eal.does_asset_exist(final): return eal.load_asset(final)
    t = unreal.AssetImportTask(); t.filename = SRC + name + ".obj"; t.destination_path = TMP; t.automated = True; t.replace_existing = True; t.save = False
    AT.import_asset_tasks([t])
    for a in eal.list_assets(TMP, recursive=False):
        p = a.split(".")[0]
        if p.split("/")[-1] != name: eal.delete_asset(p)          # a material the OBJ importer made in the temp folder
    assert eal.rename_asset(TMP + "/" + name, final), "could not move " + name
    m = eal.load_asset(final); sme = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem); sme.remove_collisions(m)
    eal.save_asset(final, only_if_is_dirty=False); return m

# ---- ice material
P = "/Game/FX/Ice/M_IceBlock"
if not eal.does_asset_exist(P):
    m = AT.create_asset("M_IceBlock", "/Game/FX/Ice", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    tint = MEL.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -900, 0)
    tint.set_editor_property("parameter_name", "Tint"); tint.set_editor_property("default_value", unreal.LinearColor(0.55, 0.82, 1.0, 1.0))
    fade = MEL.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -900, 300)
    fade.set_editor_property("parameter_name", "Fade"); fade.set_editor_property("default_value", 1.0)
    fres = MEL.create_material_expression(m, unreal.MaterialExpressionFresnel, -900, 150); fres.set_editor_property("exponent", 2.2)
    lerp = MEL.create_material_expression(m, unreal.MaterialExpressionLinearInterpolate, -600, 150)
    lerp.set_editor_property("const_a", 0.32); lerp.set_editor_property("const_b", 0.9)
    MEL.connect_material_expressions(fres, "", lerp, "Alpha")
    op = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -400, 200)
    MEL.connect_material_expressions(lerp, "", op, "A"); MEL.connect_material_expressions(fade, "", op, "B")
    glow = MEL.create_material_expression(m, unreal.MaterialExpressionAdd, -600, 0)
    glow.set_editor_property("const_b", 0.18); MEL.connect_material_expressions(fres, "", glow, "A")
    em = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -400, 0)
    MEL.connect_material_expressions(tint, "", em, "A"); MEL.connect_material_expressions(glow, "", em, "B")
    rough = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -400, 400); rough.set_editor_property("r", 0.08)
    MEL.connect_material_property(tint, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(op, "", unreal.MaterialProperty.MP_OPACITY)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(m); eal.save_asset(P, only_if_is_dirty=False)
ice = import_obj("SM_IceBlock", "/Game/FX/Ice"); ice.set_material(0, eal.load_asset(P)); eal.save_asset("/Game/FX/Ice/SM_IceBlock", only_if_is_dirty=False)
ring = import_obj("SM_EmberBurstRing", "/Game/FX/Ember"); ring.set_material(0, eal.load_asset("/Game/Powers/Shields/MI_Shield_Ember")); eal.save_asset("/Game/FX/Ember/SM_EmberBurstRing", only_if_is_dirty=False)
print("meshes:", ice.get_name(), ring.get_name())

# ---- effects (sprite bursts from the engine template, tuned by number)
E = "/Niagara/DefaultAssets/Templates/Emitters/"
def burst(path, folder, name, material, params):
    s = eal.load_asset(path) if eal.does_asset_exist(path) else W.create_niagara_system(folder, name, [eal.load_asset(E + "OmnidirectionalBurst")])
    names = [str(n) for n in W.get_niagara_rapid_parameters(s)]
    missed = [k for k, v in params.items() if W.set_niagara_rapid_parameter(s, "Constants.OmnidirectionalBurst." + k, v if isinstance(v, (list, tuple)) else [v]) == 0]
    W.set_niagara_renderer_property(s, "OmnidirectionalBurst", "Material", material)
    W.compile_niagara_system(s); eal.save_asset(path, only_if_is_dirty=False)
    print(name, "missed:", missed); return names
burst("/Game/FX/Ice/NS_IceShatter", "/Game/FX/Ice", "NS_IceShatter", "/Niagara/DefaultAssets/DefaultSpriteMaterial.DefaultSpriteMaterial", {
    "SpawnBurst_Instantaneous.Spawn Count": 160.0, "InitializeParticle.Color": [1.6, 2.8, 4.0, 1.0], "InitializeParticle.Lifetime Min": 0.6,
    "InitializeParticle.Lifetime Max": 1.4, "InitializeParticle.Uniform Sprite Size Min": 6.0, "InitializeParticle.Uniform Sprite Size Max": 18.0,
    "RandomRangeFloat.Minimum": 250.0, "RandomRangeFloat.Maximum": 900.0, "ShapeLocation.Sphere Radius": 60.0, "SolveForcesAndVelocity.Speed Limit": 2000.0})
burst("/Game/FX/Ember/NS_EmberShieldBurst", "/Game/FX/Ember", "NS_EmberShieldBurst", "/Game/FX/Ember/M_EmberSprite.M_EmberSprite", {
    "SpawnBurst_Instantaneous.Spawn Count": 320.0, "InitializeParticle.Color": [1.0, 0.25, 0.8, 1.0], "InitializeParticle.Lifetime Min": 0.8,
    "InitializeParticle.Lifetime Max": 1.6, "InitializeParticle.Uniform Sprite Size Min": 8.0, "InitializeParticle.Uniform Sprite Size Max": 22.0,
    "RandomRangeFloat.Minimum": 600.0, "RandomRangeFloat.Maximum": 1700.0, "ShapeLocation.Sphere Radius": 120.0, "GravityForce.Gravity": [0.0, 0.0, -200.0],
    "SolveForcesAndVelocity.Speed Limit": 2500.0, "EmitterState.MaxDistance": 20000.0})

# ---- balance rows (added or updated; every other row is left exactly as it is)
ROWS = {
 "EmberShieldBurst": '"Ember shield burst ring","Ember","4.000000","1.000000","0.000000","0.000000","0","Each ring of her breaking shield that reaches Danny. Goes through his shield and safe moment"',
 "WailBoss": '"Ghostly wail on a boss","Danny","60.000000","1.000000","0.000000","0.000000","0","The wail is capped on bosses so it cannot end a fight at once"',
 "Wail": '"Ghostly wail","Danny","150.000000","1.000000","0.000000","0.000000","0","Every enemy within 850 cm of Danny (wired 17 Dec)"',
 "SkulkerSniper": '"Skulker sniper shot","Skulker","35.000000","1.500000","0.000000","0.000000","0","Only the shield stops it"',
 "TechnusBolt": '"Technus bolt","Technus","8.000000","1.000000","0.000000","0.000000","0",""',
 "TechnusShock": '"Technus floor shock","Technus","12.000000","1.300000","0.000000","0.000000","0","The ring on the floor; jump or fly over it"',
 "SpiderBite": '"Robot spider bite","Robot spider","3.000000","1.000000","0.000000","0.000000","0","Each second a spider is latched on"',
 "SpiderLeap": '"Robot spider leap","Robot spider","5.000000","1.000000","0.000000","0.000000","0","The leap itself, when it lands on Danny"',
 "CarRam": '"Fenton vehicle ram","Danny","60.000000","3.000000","0.000000","0.000000","0","Ghosts hit by the Fenton assault vehicle"',
}
dt = eal.load_asset("/Game/Balance/DT_Attacks"); lines = dt.export_to_csv_string().splitlines()
before = list(lines); have = {l.split(",")[0]: i for i, l in enumerate(lines)}
for k, v in ROWS.items():
    if k in have: lines[have[k]] = k + "," + v
    else: lines.append(k + "," + v)
unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(lines))
after = dt.export_to_csv_string().splitlines()
if len(after) != len(lines) or any(a.split(",")[0] != b.split(",")[0] for a, b in zip(after, lines)):
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("balance table changed unexpectedly; put back")
print("balance rows:", len(before) - 1, "->", len(after) - 1, "| saved:", eal.save_asset("/Game/Balance/DT_Attacks", only_if_is_dirty=False))

# ---- the Ghostly Wail: its hit went to Danny himself; now a call that hurts every enemy around him
P = "/Game/ThirdPerson/Blueprints/BP_MainCharacter"; B = "/Game/_Backups/Wail/BP_MainCharacter"
bp = eal.load_asset(P)
desc = G.describe_nodes(bp, "EventGraph", ["K2Node_CallFunction_172"])
print("wail node now:", desc)
if desc and "DamagePawn" in str(desc[0]):
    if not eal.does_asset_exist(B): print("backup:", bool(eal.duplicate_asset(P, B)), eal.save_asset(B, only_if_is_dirty=False))
    new = G.swap_call_for_static(bp, "EventGraph", "K2Node_CallFunction_172", unreal.DPCombatSubsystem.static_class(), "GhostlyWail", "Danny")
    print("swapped for:", new)
    if new:
        print("else wired too:", G.connect_pins(bp, "EventGraph", "K2Node_IfThenElse_48", "else", new.split(" ")[0], "execute"))
        print("compile:", G.compile_with_report(bp)[:200], "| saved:", eal.save_asset(P, only_if_is_dirty=False))
