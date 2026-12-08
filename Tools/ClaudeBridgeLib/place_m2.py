"""Places the M2 points in Fenton Works and points DA_M2 at the transformation cutscene. Safe to rerun."""
import unreal
eal=unreal.EditorAssetLibrary; eas=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
acts={a.get_actor_label():a for a in eas.get_all_level_actors()}
def spawn(cls,label,loc,yaw=0):
    a=acts.get(label)
    if not a:
        a=eas.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(0,0,yaw)); a.set_actor_label(label)
    a.set_actor_location(unreal.Vector(*loc),False,False); a.set_actor_rotation(unreal.Rotator(0,0,yaw),False); a.set_folder_path("Missions/M2"); acts[label]=a; return a
t=spawn(unreal.DPObjectiveTrigger,"M2 Lab",(8600,-1850,-167)); t.set_editor_property("objective_tag","M2_Lab"); t.get_editor_property("box").set_box_extent(unreal.Vector(400,220,150))
for label,loc,tag,prompt,rad in (("M2 Portal",(10520,-1852,-225),"M2_Portal","Look at the portal",320),("M2 Jumpsuit",(10350,-2250,-225),"M2_Jumpsuit","Put on the jumpsuit",220),("M2 Switch",(10680,-1950,-180),"M2_Switch","Press the switch",230)):
    a=spawn(unreal.DPInteractPoint,label,loc); i=a.get_editor_property("interactable")
    i.set_editor_property("interact_tag",tag); i.set_editor_property("prompt_text",unreal.Text(prompt)); i.set_editor_property("interact_radius",float(rad)); i.set_editor_property("only_during_objective",True)
tp=spawn(unreal.TargetPoint,"M2 After Transform",(10300,-1852,-225),180); tp.tags=["M2_AfterTransform"]
for label,target,fn,y in (("M2 Relay Portal","BP_Portal","ActivatePortal",-1700),("M2 Relay Switch","BPSwitch","Interact",-1650)):
    r=spawn(unreal.DPStoryFlagRelay,label,(10500,y,-100)); r.set_editor_property("story_flag","PortalOpen"); r.set_editor_property("targets",[acts[target]]); r.set_editor_property("function_name",fn)
d=eal.load_asset("/Game/Missions/Act1/DA_M2_ThePortal"); objs=list(d.get_editor_property("objectives"))
o=objs[4]; o.set_editor_property("set_story_flags",["PortalOpen"]); objs[4]=o
o=objs[5]; o.set_editor_property("type",unreal.DPObjectiveType.CUTSCENE); o.set_editor_property("target_tag","M2_Transform")
o.set_editor_property("cutscene", eal.load_asset("/Game/Cinematics/Act1/LS_M2_Transform")); o.set_editor_property("teleport_player_to","M2_AfterTransform"); objs[5]=o
d.set_editor_property("objectives",objs); print("DA saved", eal.save_asset("/Game/Missions/Act1/DA_M2_ThePortal", only_if_is_dirty=False))
d=eal.load_asset("/Game/Missions/Act1/DA_M2_ThePortal")
for i in (4,5): print(i, d.get_editor_property("objectives")[i].export_text()[:430])
print("level saved", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
for l in ("M2 Lab","M2 Portal","M2 Jumpsuit","M2 Switch","M2 After Transform","M2 Relay Portal","M2 Relay Switch"):
    a=acts[l]; print(l, a.get_class().get_name(), a.get_actor_location())
print("relay targets", [x.get_actor_label() for x in acts["M2 Relay Portal"].get_editor_property("targets")], [x.get_actor_label() for x in acts["M2 Relay Switch"].get_editor_property("targets")])
