"""Removes the old Blueprint mission system (DT_Missions / Bp_GameInstance missions) from the Blueprints that run it.
Set DRY_RUN = True to only list what would be removed. Each Blueprint is backed up to /Game/_Backups/MissionCleanup first.
Left alone on purpose: AC_CutsceneDialogue (Jack/Maddie/Sam's house read their lines from DT_Missions through it),
and the assets DT_Missions, S_MissionData, PopupType, BP_WaypointActor (deleted later, once nothing needs them)."""
import unreal
DRY_RUN = True
T = unreal.DPBlueprintGraphTools
eal = unreal.EditorAssetLibrary
BACKUP = "/Game/_Backups/MissionCleanup/"

# (blueprint, graph, nodes to remove, nodes to remove while keeping the exec chain flowing past them)
PLAN = [
    ("/Game/ThirdPerson/Blueprints/BP_MainCharacter", "EventGraph",          # InitializeHUD: mission HUD update
     ["K2Node_CallFunction_67", "K2Node_VariableGet_241", "K2Node_VariableGet_244", "K2Node_CallFunction_162",
      "K2Node_VariableGet_240", "K2Node_VariableGet_245", "K2Node_VariableGet_203"], ["K2Node_CallFunction_54"]),
    ("/Game/ThirdPerson/Blueprints/BP_MainCharacter", "CreateSaveData", ["K2Node_VariableGet_19"], []),
    ("/Game/ThirdPerson/Blueprints/BP_MainCharacter", "LoadSaveData", ["K2Node_CallFunction_517"], ["K2Node_CallFunction_22", "K2Node_CallFunction_14"]),
    ("/Game/ThirdPerson/Blueprints/BP_MainCharacter", "LevelChange", ["K2Node_CallFunction_613", "K2Node_CallFunction_728"], ["K2Node_CallFunction_5", "K2Node_CallFunction_1"]),
    ("/Game/SaveSystem/Bp_GameInstance", "EventGraph", [], ["K2Node_CallFunction_18"]),   # InitializeMissionSystem call
    ("/Game/AI/Good/MaddieChild/BP_MaddieFriendParentClass_Child", "EventGraph",
     ["K2Node_SwitchString_0", "K2Node_IfThenElse_0", "K2Node_CallFunction_5", "K2Node_CallFunction_7", "K2Node_CallFunction_8",
      "K2Node_CallDelegate_0", "K2Node_VariableGet_0", "K2Node_VariableGet_2", "EdGraphNode_Comment_1"], []),
    ("/Game/AI/Evil/GenericGhost/BP_GenericGhost", "EventGraph", ["K2Node_SwitchString_0", "K2Node_CallFunction_35", "K2Node_VariableGet_29"], []),
    ("/Game/UI/PopUpInstructions/WB_PopUpBase", "EventGraph",
     ["K2Node_CallFunction_5", "K2Node_MacroInstance_1", "K2Node_SwitchName_0", "K2Node_GetDataTableRow_2", "K2Node_BreakStruct_0", "K2Node_CallFunction_0"], []),
    ("/Game/UI/WB_HUD", "EventGraph",
     ["K2Node_CustomEvent_0", "K2Node_CallFunction_44", "K2Node_CallFunction_5", "K2Node_MacroInstance_0", "K2Node_CallFunction_9", "K2Node_CallFunction_45",
      "K2Node_CallFunction_6", "K2Node_VariableGet_0", "K2Node_VariableGet_1", "K2Node_VariableGet_2", "K2Node_CallFunction_12", "K2Node_CallFunction_7",
      "K2Node_Knot_0", "K2Node_SwitchInteger_0", "EdGraphNode_Comment_1"], []),
]
GI_FUNCTIONS = ["InitializeMissionSystem", "StartMission", "UpdateMissionProgress", "CompleteMission", "FailMission"]
GI_VARIABLES = ["ActiveMission", "AvailableMissions", "CompletedMissions", "MissionProgress", "MissionDataTable", "WayPointREF"]
HUD_WIDGETS = ["MissionTitle", "MissionDescription", "MissionProgress"]

touched = []
def bp(path):
    b = eal.load_asset(path)
    if path not in touched:
        touched.append(path)
        if not DRY_RUN:
            dst = BACKUP + path.split("/")[-1]
            if not eal.does_asset_exist(dst):
                eal.duplicate_asset(path, dst)
    return b

print("DRY RUN" if DRY_RUN else "APPLYING")
gi = bp("/Game/SaveSystem/Bp_GameInstance")
print("Bp_GameInstance functions:", [g for g in T.get_graph_names(gi) if g in GI_FUNCTIONS])
if not DRY_RUN:
    print("  removed functions:", T.remove_function_graphs(gi, GI_FUNCTIONS))
for path, graph, nodes, bypass in PLAN:
    b = bp(path)
    print("%s / %s" % (path.split("/")[-1], graph))
    for d in T.describe_nodes(b, graph, nodes + bypass):
        print("   ", d, "(keeps the chain flowing)" if d.split(":")[0] in bypass else "")
    if not DRY_RUN:
        print("    removed:", T.remove_graph_nodes(b, graph, nodes, bypass))
hud = bp("/Game/UI/WB_HUD")
if not DRY_RUN:
    print("WB_HUD widgets hidden:", [w for w in HUD_WIDGETS if T.set_designer_widget_visible(hud, w, False)])
    print("Bp_GameInstance variables removed:", T.remove_member_variables(gi, GI_VARIABLES))
    for path in touched:
        print(T.compile_with_report(eal.load_asset(path)))
    for path in touched:
        eal.save_asset(path, only_if_is_dirty=False)
    print("saved", len(touched), "Blueprints; backups in", BACKUP)
