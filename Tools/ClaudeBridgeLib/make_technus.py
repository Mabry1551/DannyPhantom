"""Builds BP_TechnusGhost: a child of BP_GenericGhost (same health, damage, ecto-ball and thermos behaviour) with
the Technus model and his own idle / walk / spell-cast loops (DPAnimLoopComponent), and puts him in M11's boss wave."""
import unreal
eal=unreal.EditorAssetLibrary; LA=eal.load_asset; at=unreal.AssetToolsHelpers.get_asset_tools()
# the ghost skeleton was edited in memory by a test: throw that away
gsk=LA("/Game/Characters/Ghosts/GenericGhost_Skeleton")
dirty=[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()]
print("dirty before", dirty)
if "/Game/Characters/Ghosts/GenericGhost_Skeleton" in dirty:
    unreal.EditorLoadingAndSavingUtils.reload_packages([gsk.get_outermost()])
    print("reloaded ghost skeleton; list now", LA("/Game/Characters/Ghosts/GenericGhost_Skeleton").get_editor_property("compatible_skeletons"))
# Technus may play the ghost's montages (bone names match)
tsk=LA("/Game/Characters/Technus/SK_Technus_Skeleton"); tsk.set_editor_property("compatible_skeletons",[LA("/Game/Characters/Ghosts/GenericGhost_Skeleton")])
eal.save_loaded_asset(tsk)
# child Blueprint
PATH="/Game/AI/Evil/Technus/BP_TechnusGhost"
bp=LA(PATH)
if not bp:
    f=unreal.BlueprintFactory(); f.set_editor_property("parent_class", LA("/Game/AI/Evil/GenericGhost/BP_GenericGhost").generated_class())
    bp=at.create_asset("BP_TechnusGhost","/Game/AI/Evil/Technus",None,f)
cdo=unreal.get_default_object(bp.generated_class())
m=cdo.get_editor_property("mesh"); hh=cdo.get_editor_property("capsule_component").get_unscaled_capsule_half_height()
m.set_skeletal_mesh_asset(LA("/Game/Characters/Technus/SK_Technus")); m.set_editor_property("anim_class", None)
m.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
pd=m.get_editor_property("animation_data"); pd.set_editor_property("anim_to_play", LA("/Game/Characters/Technus/Animations/A_Technus_Idle")); pd.set_editor_property("saved_looping", True); pd.set_editor_property("saved_playing", True); m.set_editor_property("animation_data", pd)
m.set_editor_property("relative_scale3d", unreal.Vector(1,1,1)); m.set_editor_property("relative_location", unreal.Vector(0,0,-hh)); m.set_editor_property("relative_rotation", unreal.Rotator(0,0,-90))
m.set_editor_property("override_materials", [])
# the looping-animation component
sds=unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
handles=sds.k2_gather_subobject_data_for_blueprint(bp)
names=[]
for h in handles:
    o=unreal.SubobjectDataBlueprintFunctionLibrary.get_object(sds.k2_find_subobject_data_from_handle(h)); names.append(o.get_name() if o else None)
print("components", names)
comp=None
for h in handles:
    o=unreal.SubobjectDataBlueprintFunctionLibrary.get_object(sds.k2_find_subobject_data_from_handle(h))
    if o and isinstance(o, unreal.DPAnimLoopComponent): comp=o
if not comp:
    p=unreal.AddNewSubobjectParams(parent_handle=handles[0], new_class=unreal.DPAnimLoopComponent, blueprint_context=bp)
    nh,fail=sds.add_new_subobject(p); print("add component", fail)
    comp=unreal.SubobjectDataBlueprintFunctionLibrary.get_object(sds.k2_find_subobject_data_from_handle(nh))
comp.set_editor_property("idle_anim", LA("/Game/Characters/Technus/Animations/A_Technus_Idle"))
comp.set_editor_property("move_anim", LA("/Game/Characters/Technus/Animations/A_Technus_Walk"))
comp.set_editor_property("action_anim", LA("/Game/Characters/Technus/Animations/A_Technus_Cast"))
comp.set_editor_property("action_flag", "isAttacking?")
print("compile", unreal.DPBlueprintGraphTools.compile_with_report(bp)); print("saved", eal.save_asset(PATH, only_if_is_dirty=False))
# M11 boss wave at Casper High
les=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/ThirdPerson/Maps/CasperHigh/Casper_High")
for a in eas.get_all_level_actors():
    if a.get_actor_label()=="M11 Technus (stand-in)":
        a.set_editor_property("ghost_class", bp.generated_class()); a.set_actor_label("M11 Technus"); print("wave now spawns", a.get_editor_property("ghost_class").get_name())
print("level saved", les.save_current_level())
print("dirty after", [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()]+[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()])
