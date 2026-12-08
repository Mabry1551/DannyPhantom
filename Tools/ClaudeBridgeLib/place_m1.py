import unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
MAP = "/Game/ThirdPerson/Maps/CasperHigh/Casper_High"
FOLDER = "Missions/M1"
Z = -174.45
if les.is_in_play_in_editor():
    raise RuntimeError("Play mode is running")
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
les.load_level(MAP)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
print("editing:", world.get_path_name())
for a in eas.get_all_level_actors():
    if str(a.get_folder_path()).startswith(FOLDER):
        eas.destroy_actor(a)
stand_in = unreal.load_object(None, "/Engine/Tutorial/SubEditors/TutorialAssets/Character/TutorialTPP.TutorialTPP")

def trigger(label, tag, x, y, sx, sy):
    a = eas.spawn_actor_from_class(unreal.DPObjectiveTrigger, unreal.Vector(x, y, Z + 150), unreal.Rotator(0, 0, 0))
    a.set_actor_label(label); a.set_folder_path(FOLDER)
    a.set_editor_property("objective_tag", tag)
    a.get_editor_property("box").set_box_extent(unreal.Vector(sx, sy, 150))

def npc(label, x, y, yaw, mesh, idle=None, tag="NoTalk", scene="", prompt="Talk", only_objective=True, missions=("M1",)):
    a = eas.spawn_actor_from_class(unreal.DPStoryNPC, unreal.Vector(x, y, Z + 92), unreal.Rotator(0, 0, yaw))
    a.set_actor_label(label); a.set_folder_path(FOLDER)
    if mesh: a.get_editor_property("mesh").set_skeletal_mesh_asset(mesh)
    if idle: a.set_editor_property("idle_animation", idle)
    a.set_editor_property("only_during_missions", list(missions))
    i = a.get_editor_property("interactable")
    i.set_editor_property("interact_tag", tag); i.set_editor_property("dialogue_scene", scene)
    i.set_editor_property("prompt_text", unreal.Text(prompt)); i.set_editor_property("only_during_objective", only_objective)

L = eal.load_asset
trigger("M1 Locker", "M1_Locker", 1000, 1700, 300, 150)
trigger("M1 Dash", "M1_Dash", 1000, 3800, 380, 150)
trigger("M1 Classroom", "M1_Class", 1000, 5700, 380, 200)
trigger("M1 Front Doors", "M1_FrontDoors", 3600, -2725, 250, 1300)
npc("M1 Sam", 850, 2150, -90, L("/Game/Characters/Sam/Basic/SamManson"), L("/Game/Characters/Sam/Basic/Animations/Neutral_Idle"), "M1_Friends", prompt="Talk to Sam and Tucker")
npc("M1 Tucker", 1150, 2150, -90, L("/Game/Characters/Tucker/TuckerFoley/TuckerFoley1"), L("/Game/Characters/Tucker/TuckerFoley/Animations/Texting_While_Standing"), "M1_Friends", prompt="Talk to Sam and Tucker")
npc("M1 Paulina (stand-in)", 1280, 2950, 180, stand_in, tag="M1_Paulina", scene="M1_Paulina", prompt="Talk to Paulina", only_objective=False)
npc("M1 Dash (stand-in)", 1000, 4150, -90, stand_in)
npc("M1 Mr. Lancer", 1000, 6000, -90, L("/Game/Characters/Lancer/MrLancer"), L("/Game/Characters/Lancer/Animations/Orc_Idle__1__Anim_mixamo_com"))
s = eas.spawn_actor_from_class(unreal.DPMissionStarter, unreal.Vector(-153, 13, Z + 150), unreal.Rotator(0, 0, 0))
s.set_actor_label("M1 Mission Starter"); s.set_folder_path(FOLDER)
s.set_editor_property("mission", L("/Game/Missions/Act1/DA_M1_ANormalDay"))
s.set_editor_property("start_on_begin_play", True)
print("placed:", len([a for a in eas.get_all_level_actors() if str(a.get_folder_path()).startswith(FOLDER)]))
print("save_map:", unreal.EditorLoadingAndSavingUtils.save_map(world, MAP))
