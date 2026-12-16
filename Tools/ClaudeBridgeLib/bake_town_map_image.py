"""Bakes the town map picture: a straight-down orthographic shot of the whole open world, saved as the texture the map
screen shows (/Game/UI/Map/T_TownMapTop). The area comes from Content/Data/TownMap.json ("image"). Re-run after big
changes to the town. Leaves the map unchanged (the camera is temporary)."""
import unreal, json
eal = unreal.EditorAssetLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
WP = unreal.WorldPartitionBlueprintLibrary
BIAS = 1.5
def run(source="final", save=True, size=4096):
    if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if w.get_name() != "OpenWorldMap":
        assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
        les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap"); w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    d = json.load(open(unreal.Paths.project_content_dir() + "Data/TownMap.json")); img = d["image"]
    cx, cy = img["center"]; width = img["width"]
    descs = WP.get_actor_descs()
    WP.load_actors([x.guid for x in descs])
    print("actors loaded:", len(descs))
    rt = unreal.RenderingLibrary.create_render_target2d(w, size, size, unreal.TextureRenderTargetFormat.RTF_RGBA8, unreal.LinearColor(0, 0, 0, 1), False)
    cam = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(cx, cy, 20000), unreal.Rotator(0, -90, 0), True)
    c = cam.capture_component2d
    c.set_editor_property("projection_type", unreal.CameraProjectionMode.ORTHOGRAPHIC)
    c.set_editor_property("ortho_width", float(width))
    c.set_editor_property("texture_target", rt)
    c.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_BASE_COLOR if source == "base" else unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    c.set_editor_property("capture_every_frame", False); c.set_editor_property("capture_on_movement", False)
    pp = c.get_editor_property("post_process_settings")
    for k, v in (("override_auto_exposure_method", True), ("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL), ("override_auto_exposure_bias", True), ("auto_exposure_bias", BIAS)):
        try: pp.set_editor_property(k, v)
        except Exception as e: print("pp", k, e)
    c.set_editor_property("post_process_settings", pp); c.set_editor_property("post_process_blend_weight", 1.0)
    c.capture_scene(); c.capture_scene()
    out = unreal.Paths.project_saved_dir() + "ClaudeBridge/tmp/"
    unreal.RenderingLibrary.export_render_target(w, rt, out, "town_map_%s.png" % source)
    if save:
        path = "/Game/UI/Map/T_TownMapTop"
        if eal.does_asset_exist(path): eal.delete_asset(path)
        tex = unreal.RenderingLibrary.render_target_create_static_texture2d_editor_only(rt, path, unreal.TextureCompressionSettings.TC_DEFAULT, unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        print("texture:", tex.get_path_name() if tex else None)
        if tex:
            tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI); eal.save_asset(tex.get_path_name().split(".")[0], only_if_is_dirty=False)
    eas.destroy_actor(cam)
    print("dirty maps after:", [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()])
