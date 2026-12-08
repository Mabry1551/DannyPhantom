import unreal
eal = unreal.EditorAssetLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
G = unreal.DPBlueprintGraphTools
L = eal.load_asset
FOLDER = "/Game/Bosses/Ember"

def make_bp(name, parent):
    path = FOLDER + "/" + name
    if eal.does_asset_exist(path):
        return L(path)
    f = unreal.BlueprintFactory(); f.set_editor_property("parent_class", parent)
    return at.create_asset(name, FOLDER, unreal.Blueprint, f)

speaker = make_bp("BP_SpeakerStack", unreal.DPHitTarget)
ember = make_bp("BP_EmberBoss", unreal.DPEmberBoss)
for bp in (speaker, ember):
    print(bp.get_name(), "wired:", G.wire_interface_event_to_function(bp, "/Game/Powers/BPIDamageInteraction", "DamagePawn(Enum)", "ReceiveDPHit"))
cdo = unreal.get_default_object(ember.generated_class())
cdo.get_editor_property("mesh").set_skeletal_mesh_asset(L("/Game/Characters/Ember/Ember"))
cdo.set_editor_property("perform_animation", L("/Game/Characters/Ember/Animations/Singing"))
cdo.set_editor_property("fight_animation", L("/Game/Characters/Ember/Animations/Fighting_Idle"))
cdo.set_editor_property("weakened_animation", L("/Game/Characters/Ember/Animations/Female_Standing_Pose"))
for bp in (speaker, ember):
    print(bp.get_name(), "compiles:", G.compile_blueprint(bp), "saved:", eal.save_asset(bp.get_path_name().split(".")[0], only_if_is_dirty=False))

T = unreal.DPObjectiveType
def obj(text, typ, tag="", count=1, start="", done=""):
    o = unreal.DPObjective()
    o.set_editor_property("text", unreal.Text(text)); o.set_editor_property("type", typ); o.set_editor_property("target_tag", tag)
    o.set_editor_property("count", count); o.set_editor_property("dialogue_on_start", start); o.set_editor_property("dialogue_on_complete", done)
    return o
m5 = L("/Game/Missions/Act1/DA_M5_EmbersConcert")
m5.set_editor_property("objectives", [
    obj("Go to the Casper High gym", T.REACH_AREA, "M5_Gym", done="M5_Gym"),
    obj("", T.PLAY_DIALOGUE, "M5_Ember"),
    obj("Fight Ember", T.CUSTOM, "M5_EmberPhase1", start="M5_Fight1"),
    obj("Destroy the speaker stacks", T.CUSTOM, "M5_Speaker", count=3, start="M5_Fight2"),
    obj("Finish Ember", T.CUSTOM, "M5_EmberPhase3", start="M5_Fight3"),
    obj("Capture Ember with the thermos", T.INTERACT, "M5_EmberCapture", done="M5_Win"),
    obj("Meet Sam and Tucker outside", T.REACH_AREA, "M5_Outside", done="M5_Name")])
print("M5 saved:", eal.save_asset("/Game/Missions/Act1/DA_M5_EmbersConcert", only_if_is_dirty=False))

# ---- place in Casper High ----
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
MAP = "/Game/ThirdPerson/Maps/CasperHigh/Casper_High"
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
les.load_level(MAP)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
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
put(ember.generated_class(), "M5 Ember", 3300, -2725, Z + 92, 180)
for i, (x, y) in enumerate([(3500, -1750), (3500, -3700), (2200, -1600)], 1):
    s = put(speaker.generated_class(), "M5 Speaker Stack %d" % i, x, y, Z + 120)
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
