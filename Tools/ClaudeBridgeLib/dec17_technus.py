"""Dec 17, stage C: Technus's effects (blink, burst, smoke, spider break), his green shock-ring material, his dialogue
(text only, all original) and mission M11 turned into the new fight: one Custom step M11_Technus (machines, then him),
one Interact step M11_TechnusCapture (the thermos), and the upload step passed over if he was destroyed. Backs up the
mission first. Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary; MEL = unreal.MaterialEditingLibrary; W = unreal.DPWorldTools; T = unreal.DPObjectiveType
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
FX = "/Game/Bosses/Technus/FX"; E = "/Niagara/DefaultAssets/Templates/Emitters/"; SPRITE = "/Niagara/DefaultAssets/DefaultSpriteMaterial.DefaultSpriteMaterial"

# ---- the green ring material (a copy of Ember's shield look, tinted green)
MI = FX + "/MI_Shield_Technus"
if not eal.does_asset_exist(MI): eal.duplicate_asset("/Game/Powers/Shields/MI_Shield_Ember", MI)
mi = eal.load_asset(MI)
for n in MEL.get_vector_parameter_names(mi):
    c = MEL.get_material_instance_vector_parameter_value(mi, n)
    MEL.set_material_instance_vector_parameter_value(mi, n, unreal.LinearColor(r=0.15 * max(c.r, c.g, c.b, 1.0), g=1.0 * max(c.r, c.g, c.b, 1.0), b=0.3 * max(c.r, c.g, c.b, 1.0), a=c.a))
    print("  ring colour", n)
eal.save_asset(MI, only_if_is_dirty=False)

def system(name, template, params, material=SPRITE):
    path = FX + "/" + name
    s = eal.load_asset(path) if eal.does_asset_exist(path) else W.create_niagara_system(FX, name, [eal.load_asset(E + template)])
    names = [str(n) for n in W.get_niagara_rapid_parameters(s)]
    missed = [k for k, v in params.items() if W.set_niagara_rapid_parameter(s, "Constants.%s.%s" % (template, k), v if isinstance(v, (list, tuple)) else [v]) == 0]
    W.set_niagara_renderer_property(s, template, "Material", material)
    W.compile_niagara_system(s); eal.save_asset(path, only_if_is_dirty=False)
    print(name, "missed:", missed)
    if missed: print("   knobs:", [n for n in names if template in n])
GREEN = [0.4, 3.0, 0.8, 1.0]
system("NS_TechnusBlink", "OmnidirectionalBurst", {"SpawnBurst_Instantaneous.Spawn Count": 140.0, "InitializeParticle.Color": GREEN,
    "InitializeParticle.Lifetime Min": 0.25, "InitializeParticle.Lifetime Max": 0.6, "InitializeParticle.Uniform Sprite Size Min": 4.0,
    "InitializeParticle.Uniform Sprite Size Max": 12.0, "RandomRangeFloat.Minimum": 300.0, "RandomRangeFloat.Maximum": 900.0,
    "ShapeLocation.Sphere Radius": 70.0, "SolveForcesAndVelocity.Speed Limit": 1500.0})
system("NS_SpiderBreak", "OmnidirectionalBurst", {"SpawnBurst_Instantaneous.Spawn Count": 90.0, "InitializeParticle.Color": [2.5, 2.2, 1.2, 1.0],
    "InitializeParticle.Lifetime Min": 0.4, "InitializeParticle.Lifetime Max": 1.0, "InitializeParticle.Uniform Sprite Size Min": 3.0,
    "InitializeParticle.Uniform Sprite Size Max": 8.0, "RandomRangeFloat.Minimum": 250.0, "RandomRangeFloat.Maximum": 800.0,
    "ShapeLocation.Sphere Radius": 30.0, "GravityForce.Gravity": [0.0, 0.0, -980.0], "SolveForcesAndVelocity.Speed Limit": 1500.0})
system("NS_TechnusBurst", "OmnidirectionalBurst", {"SpawnBurst_Instantaneous.Spawn Count": 400.0, "InitializeParticle.Color": GREEN,
    "InitializeParticle.Lifetime Min": 0.8, "InitializeParticle.Lifetime Max": 1.8, "InitializeParticle.Uniform Sprite Size Min": 8.0,
    "InitializeParticle.Uniform Sprite Size Max": 26.0, "RandomRangeFloat.Minimum": 500.0, "RandomRangeFloat.Maximum": 1600.0,
    "ShapeLocation.Sphere Radius": 100.0, "GravityForce.Gravity": [0.0, 0.0, -150.0], "SolveForcesAndVelocity.Speed Limit": 2200.0, "EmitterState.MaxDistance": 20000.0})
system("NS_TechnusSmoke", "Fountain", {"SpawnRate.SpawnRate": 40.0, "InitializeParticle.Color": [0.25, 0.6, 0.3, 0.5],
    "InitializeParticle.Lifetime Min": 2.0, "InitializeParticle.Lifetime Max": 3.5, "InitializeParticle.Uniform Sprite Size Min": 60.0,
    "InitializeParticle.Uniform Sprite Size Max": 140.0, "AddVelocity.Velocity": [0.0, 0.0, 120.0], "GravityForce.Gravity": [0.0, 0.0, 40.0]})

# ---- dialogue (text only for now; all original)
D = {
 "Technus_Taunt": [("Technus", "Behold! Every machine in this school now obeys ME, TECHNUS! Go forth, my beautiful machines!"),
                   ("Tucker", "Danny, the computers grew legs! Smash them, and don't let them grab onto you!")],
 "Technus_Fight": [("Technus", "You scrapped my creations?! Very well. I, Technus, shall delete you personally!")],
 "Technus_Weak":  [("Technus", "Warning! Warning! My circuits are overheating!"), ("Tucker", "He's fried, Danny! Use the thermos before he reboots!")],
 "Technus_Destroyed": [("Technus", "Error... error... Technus... shutting... dowwwn..."), ("Tucker", "Whoa. He's just smoke now. Guess there's nothing left to catch.")],
}
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue"); before = dt.export_to_csv_string().splitlines()
def row(key, who, line): return '%s,"%s","None","%s","0.000000","None"' % (key, who, line)
have = {l.split(",")[0] for l in before}
add = [row("%s_%d" % (k, i + 1), who, line) for k, lines in D.items() for i, (who, line) in enumerate(lines) if "%s_%d" % (k, i + 1) not in have]
if add:
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add)); after = dt.export_to_csv_string().splitlines()
    if after[:len(before)] != before or len(after) != len(before) + len(add):
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
    print("dialogue rows added:", len(add), eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))

# ---- mission M11
P = "/Game/Missions/Act1/DA_M11_GhostInTheMachine"; B = "/Game/_Backups/Technus/DA_M11_GhostInTheMachine"
if not eal.does_asset_exist(B): eal.duplicate_asset(P, B); eal.save_asset(B, only_if_is_dirty=False)
m = eal.load_asset(P); objs = list(m.get_editor_property("objectives"))
tag = lambda o: str(o.get_editor_property("target_tag"))
for o in objs:
    t = tag(o)
    if t in ("M11_Terminal", "M11_Technus"):
        o.set_editor_property("type", T.CUSTOM); o.set_editor_property("target_tag", "M11_Technus"); o.set_editor_property("count", 1)
        o.set_editor_property("text", unreal.Text("Stop Technus: smash his machines, then wear him down with the Ecto Beam"))
        o.set_editor_property("dialogue_on_start", "M11_Appear"); o.set_editor_property("dialogue_on_complete", "None")
    if t in ("M11_Boss", "M11_TechnusCapture"):
        o.set_editor_property("type", T.INTERACT); o.set_editor_property("target_tag", "M11_TechnusCapture"); o.set_editor_property("count", 1)
        o.set_editor_property("text", unreal.Text("Catch Technus with the thermos"))
    if t == "M11_Upload": o.set_editor_property("skip_if_story_flag", "TechnusDestroyed")
m.set_editor_property("objectives", objs)
print("M11 steps:", [(tag(o), str(o.get_editor_property("type")).split(".")[-1].split(":")[0]) for o in objs])
print("saved:", eal.save_asset(P, only_if_is_dirty=False))
