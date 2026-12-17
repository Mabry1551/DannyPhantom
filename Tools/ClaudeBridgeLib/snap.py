"""Editor snapshots for checking placed content: a temporary scene capture renders a view to a PNG in
Saved/ClaudeBridge/tmp/snaps. Nothing is saved to the map."""
import unreal, math, os
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
OUT = unreal.Paths.project_saved_dir() + "ClaudeBridge/tmp/snaps/"

def look(frm, to):
    dx, dy, dz = to[0] - frm[0], to[1] - frm[1], to[2] - frm[2]
    return unreal.Rotator(roll=0, pitch=math.degrees(math.atan2(dz, math.hypot(dx, dy))), yaw=math.degrees(math.atan2(dy, dx)))

def shots(views, w=1280, h=720, fov=75.0, bias=1.0):
    """views: list of (name, (x,y,z) camera, (x,y,z) target)."""
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    os.makedirs(OUT, exist_ok=True)
    rt = unreal.RenderingLibrary.create_render_target2d(world, w, h, unreal.TextureRenderTargetFormat.RTF_RGBA8, unreal.LinearColor(0, 0, 0, 1), False)
    cam = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0), True)
    c = cam.capture_component2d
    c.set_editor_property("fov_angle", fov); c.set_editor_property("texture_target", rt)
    c.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    c.set_editor_property("capture_every_frame", False); c.set_editor_property("capture_on_movement", False)
    pp = c.get_editor_property("post_process_settings")
    for k, v in (("override_auto_exposure_method", True), ("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL), ("override_auto_exposure_bias", True), ("auto_exposure_bias", bias)):
        try: pp.set_editor_property(k, v)
        except Exception: pass
    c.set_editor_property("post_process_settings", pp); c.set_editor_property("post_process_blend_weight", 1.0)
    done = []
    try:
        for name, frm, to in views:
            cam.set_actor_location_and_rotation(unreal.Vector(*frm), look(frm, to), False, False)
            c.capture_scene(); c.capture_scene()
            unreal.RenderingLibrary.export_render_target(world, rt, OUT, name + ".png"); done.append(OUT + name + ".png")
    finally:
        eas.destroy_actor(cam)
    return done

def plan(name, cx, cy, width, hide=(), w=1600, h=1600, top=5000.0):
    """Top-down picture (plain colours, no lighting) centred on cx, cy, width cm across; hide: actors left out."""
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    os.makedirs(OUT, exist_ok=True)
    rt = unreal.RenderingLibrary.create_render_target2d(world, w, h, unreal.TextureRenderTargetFormat.RTF_RGBA8, unreal.LinearColor(0, 0, 0, 1), False)
    cam = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(cx, cy, top), unreal.Rotator(0, -90, 0), True)
    c = cam.capture_component2d
    c.set_editor_property("projection_type", unreal.CameraProjectionMode.ORTHOGRAPHIC); c.set_editor_property("ortho_width", float(width))
    c.set_editor_property("texture_target", rt); c.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_BASE_COLOR)
    c.set_editor_property("capture_every_frame", False); c.set_editor_property("capture_on_movement", False)
    try:
        for a in hide: c.hide_actor_components(a, False)
        c.capture_scene(); c.capture_scene(); unreal.RenderingLibrary.export_render_target(world, rt, OUT, name + ".png")
    finally:
        eas.destroy_actor(cam)
    return OUT + name + ".png"

def flat(views, w=1280, h=720, fov=80.0):
    """Like shots() but plain colours with no lighting (for dark rooms). views: (name, camera xyz, target xyz)."""
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    os.makedirs(OUT, exist_ok=True)
    rt = unreal.RenderingLibrary.create_render_target2d(world, w, h, unreal.TextureRenderTargetFormat.RTF_RGBA8, unreal.LinearColor(0, 0, 0, 1), False)
    cam = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0), True)
    c = cam.capture_component2d
    c.set_editor_property("fov_angle", fov); c.set_editor_property("texture_target", rt); c.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_BASE_COLOR)
    c.set_editor_property("capture_every_frame", False); c.set_editor_property("capture_on_movement", False)
    try:
        for name, frm, to in views:
            cam.set_actor_location_and_rotation(unreal.Vector(*frm), look(frm, to), False, False)
            c.capture_scene(); c.capture_scene(); unreal.RenderingLibrary.export_render_target(world, rt, OUT, name + ".png")
    finally:
        eas.destroy_actor(cam)
