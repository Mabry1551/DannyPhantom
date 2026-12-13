"""Puts the open world's Ops Center top back the way the user had it (hidden in the editor, hidden in game until story
flag FentonOpsCenterBuilt, collision as the Blueprint's own default) and removes the stand-in Ops Center pieces this
pass had put on the Fenton Works map roof (folder 'OpsCenter Exterior', Claude's own). Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map changes"
# the Blueprint's own setting for the 'top' part
bpa = next((a for a in eal.list_assets("/Game", recursive=True) if a.split("/")[-1].startswith("BP_FentonWorks.") and "_Backups" not in a), None)
default = None
if bpa:
    sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    for h in sds.k2_gather_subobject_data_for_blueprint(eal.load_asset(bpa.split(".")[0])):
        o = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(unreal.SubobjectDataBlueprintFunctionLibrary.get_data(h))
        if o and o.get_name().startswith("top"): default = (o.get_collision_enabled(), o.get_editor_property("visible"))
print("Blueprint", bpa, "top default (collision, visible):", default)
les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap")
WP = unreal.WorldPartitionBlueprintLibrary
WP.load_actors([d.guid for d in WP.get_actor_descs() if str(d.label) in ("BP_FentonWorks", "Fenton Works Top Relay")])
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
bp = acts["BP_FentonWorks"]; relay = acts["Fenton Works Top Relay"]
top = next(c for c in bp.get_components_by_class(unreal.StaticMeshComponent) if c.get_name() == "top")
print("before: visible", top.get_editor_property("visible"), "collision", top.get_collision_enabled(), "| relay hide_until_flag", relay.get_editor_property("hide_until_flag"))
bp.modify(); top.set_visibility(False)
if default: top.set_collision_enabled(default[0])
relay.modify(); relay.set_editor_property("hide_until_flag", True)
print("after: visible", top.get_editor_property("visible"), "collision", top.get_collision_enabled(), "| relay hide_until_flag", relay.get_editor_property("hide_until_flag"))
print("open world saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
les.load_level("/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"); w = ues.get_editor_world()
gone = []
for a in list(eas.get_all_level_actors()):
    if str(a.get_folder_path()) == "OpsCenter Exterior": gone.append(a.get_actor_label()); eas.destroy_actor(a)
print("removed from the Fenton Works roof:", gone, "| saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))
