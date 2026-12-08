import unreal
eal = unreal.EditorAssetLibrary
L = eal.load_asset
speaker_cls = unreal.load_asset("/Game/Bosses/Ember/BP_SpeakerStack").generated_class()
ember_cls = unreal.load_asset("/Game/Bosses/Ember/BP_EmberBoss").generated_class()
m5 = L("/Game/Missions/Act1/DA_M5_EmbersConcert")
# ---- place in Casper High ----
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
MAP = "/Game/ThirdPerson/Maps/CasperHigh/Casper_High"
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert world.get_name() == "Casper_High", world.get_name()
PF = "Missions/M5"
for a in eas.get_all_level_actors():
    if str(a.get_folder_path()).startswith(PF):
        eas.destroy_actor(a)
Z = -174.45
def put(cls, label, x, y, z, yaw=0):
    a = eas.spawn_actor_from_class(cls, unreal.Vector(x, y, z), unreal.Rotator(0, 0, yaw))
    a.set_actor_label(label); a.set_folder_path(PF); return a
def trigger(label, tag, x, y, sx, sy):
    a = put(unreal.DPObjectiveTrigger, label, x, y, Z + 150); a.set_editor_property("objective_tag", tag)
    a.get_editor_property("box").set_box_extent(unreal.Vector(sx, sy, 150))
trigger("M5 Gym Entrance", "M5_Gym", 500, -2725, 250, 1300)
trigger("M5 Outside", "M5_Outside", 0, 700, 300, 300)
put(ember_cls, "M5 Ember", 3300, -2725, Z + 92, 180)
for i, (x, y) in enumerate([(3500, -1750), (3500, -3700), (2200, -1600)], 1):
    s = put(speaker_cls, "M5 Speaker Stack %d" % i, x, y, Z + 120)
    s.set_editor_property("report_tag", "M5_Speaker")
def npc(label, x, y, yaw, mesh, idle):
    a = put(unreal.DPStoryNPC, label, x, y, Z + 92, yaw)
    a.get_editor_property("mesh").set_skeletal_mesh_asset(L(mesh)); a.set_editor_property("idle_animation", L(idle))
    a.set_editor_property("only_during_missions", ["M5"])
    i = a.get_editor_property("interactable"); i.set_editor_property("interact_tag", "NoTalk"); i.set_editor_property("only_during_objective", True)
npc("M5 Sam", 450, -2300, 0, "/Game/Characters/Sam/Basic/SamManson", "/Game/Characters/Sam/Basic/Animations/Neutral_Idle")
npc("M5 Tucker", 450, -3150, 0, "/Game/Characters/Tucker/TuckerFoley/TuckerFoley1", "/Game/Characters/Tucker/TuckerFoley/Animations/Texting_While_Standing")
st = put(unreal.DPMissionStarter, "M5 Mission Starter", -153, 13, Z + 150)
st.set_editor_property("mission", m5); st.set_editor_property("start_on_begin_play", True); st.set_editor_property("requires_mission", "M4")
print("placed:", len([a for a in eas.get_all_level_actors() if str(a.get_folder_path()).startswith(PF)]))
print("save_map:", unreal.EditorLoadingAndSavingUtils.save_map(world, MAP))
