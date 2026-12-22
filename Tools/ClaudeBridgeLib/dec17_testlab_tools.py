"""Dec 17: a row of tool buttons in the test map, between the start and the boss buttons (folder TestLab/Tools).
Rebuilt each run. Nothing else in the map is touched."""
import unreal
eal = unreal.EditorAssetLibrary; eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); E = unreal.EditorLoadingAndSavingUtils
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not E.get_dirty_map_packages(), "unsaved map changes"
assert les.load_level("/Game/ThirdPerson/Maps/TestLab/TestLab")
for a in list(eas.get_all_level_actors()):
    if a.get_actor_label().startswith(("Tool: ", "Sign Tools")): eas.destroy_actor(a)      # (by name: the folder is not reliable)
UNLIT = eal.load_asset("/Engine/EngineMaterials/UnlitText")
TOOLS = [("Dash level 1", ["DP.DashLevel 1"], "Glass"), ("Dash level 2", ["DP.DashLevel 2"], "Glass"), ("Dash level 3", ["DP.DashLevel 3"], "Glass"),
         ("Dash: as bought", ["DP.DashLevel 0"], "White"), ("Show hits ON", ["DP.LogHits 1", "DP.ShowDamage 1"], "Yellow"),
         ("Show hits OFF", ["DP.LogHits 0", "DP.ShowDamage 0"], "White"),
         ("Damage check: spawn one of each enemy", ["DP.TestDamageRow"], "Brick"), ("Damage check: clear", ["DP.TestDamageRow clear"], "White")]
GAP = 420.0; x0 = -GAP * (len(TOOLS) - 1) / 2.0
for i, (name, cmds, mat) in enumerate(TOOLS):
    b = eas.spawn_actor_from_class(unreal.DPTestButton, unreal.Vector(-(x0 + i * GAP), -250.0, 45.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0))
    b.set_actor_label("Tool: " + name); b.set_folder_path("TestLab/Tools")
    b.set_editor_property("button_name", unreal.Text(name)); b.set_editor_property("commands", cmds)
    b.get_editor_property("body").set_material(0, eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + mat))
    lab = b.get_editor_property("label"); lab.set_text(unreal.Text(name)); lab.set_material(0, UNLIT)
# second row: the suit, the vehicle, the rift and the tutorial lock
TOOLS2 = [("Wear the armour", ["DP.StoryFlag MechSuitUnlocked 1", "DP.Suit 1"], "Green"), ("Take off the armour", ["DP.Suit 0"], "White"),
          ("Unlock the assault vehicle", ["DP.StoryFlag AssaultVehicleUnlocked 1"], "Green"), ("Rift: start", ["DP.TestFight Rift"], "Green"),
          ("Tutorial lock ON", ["DP.StoryFlag TutorialOver 0"], "Brick"), ("Tutorial lock OFF", ["DP.StoryFlag TutorialOver 1"], "White")]
x1 = -GAP * (len(TOOLS2) - 1) / 2.0
for i, (name, cmds, mat) in enumerate(TOOLS2):
    b = eas.spawn_actor_from_class(unreal.DPTestButton, unreal.Vector(-(x1 + i * GAP), -650.0, 45.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0))
    b.set_actor_label("Tool: " + name); b.set_folder_path("TestLab/Tools")
    b.set_editor_property("button_name", unreal.Text(name)); b.set_editor_property("commands", cmds)
    b.get_editor_property("body").set_material(0, eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + mat))
    lab = b.get_editor_property("label"); lab.set_text(unreal.Text(name)); lab.set_material(0, UNLIT)
RB = (17500.0, 7500.0)
r = eas.spawn_actor_from_class(unreal.DPRift, unreal.Vector(RB[0], RB[1], 0.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0))
r.set_actor_label("Tool: Rift"); r.set_folder_path("TestLab/Rift"); r.tags = ["M10b_RiftSpot"]
ar = eas.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(RB[0], RB[1] - 1200.0, 110.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0))
ar.set_actor_label("Tool: Arrive Rift"); ar.set_folder_path("TestLab/Rift"); ar.tags = ["TestLab_Rift"]
st = eas.spawn_actor_from_class(unreal.DPSuitStation, unreal.Vector(-1500.0, -1100.0, 100.0), unreal.Rotator(0, 0, 0))
st.set_actor_label("Tool: Armour station"); st.set_folder_path("TestLab/Tools")
car = eas.spawn_actor_from_class(unreal.DPFentonAssaultVehicle, unreal.Vector(-4200.0, -1500.0, 160.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0))
car.set_actor_label("Tool: Fenton Assault Vehicle"); car.set_folder_path("TestLab/Tools")
pt = eas.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(2600.0, -1500.0, 150.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0))
pt.set_actor_label("Tool: Damage row point"); pt.set_folder_path("TestLab/Tools"); pt.tags = ["TestLab_DamageRow"]
s = eas.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(0, -60, 230), unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0))
s.set_actor_label("Sign Tools"); s.set_folder_path("TestLab/Tools"); t = s.text_render
t.set_text(unreal.Text("TOOLS (Show hits: every hit is written to the log and shown as a number)")); t.set_world_size(55.0)
t.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER); t.set_text_render_color(unreal.Color(r=120, g=255, b=160, a=255)); t.set_material(0, UNLIT)
print("tool buttons:", len(TOOLS) + len(TOOLS2), "| saved:", les.save_current_level())
