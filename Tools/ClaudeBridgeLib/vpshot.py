"""One editor-viewport picture (with the game's real lighting) from a temporary camera; call once per job.
The camera from the previous call is removed first."""
import unreal, math
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
def shot(name, frm, to, fov=80.0, w=1280, h=720):
    for a in eas.get_all_level_actors():
        if a.get_actor_label().startswith("_ClaudeSnapCam"): eas.destroy_actor(a)
    dx, dy, dz = to[0] - frm[0], to[1] - frm[1], to[2] - frm[2]
    rot = unreal.Rotator(roll=0, pitch=math.degrees(math.atan2(dz, math.hypot(dx, dy))), yaw=math.degrees(math.atan2(dy, dx)))
    cam = eas.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(*frm), rot, True)
    cam.set_actor_label("_ClaudeSnapCam"); cam.camera_component.set_editor_property("field_of_view", fov)
    unreal.AutomationLibrary.take_high_res_screenshot(w, h, "ClaudeSnap_%s.png" % name, cam)
def cleanup():
    for a in eas.get_all_level_actors():
        if a.get_actor_label().startswith("_ClaudeSnapCam"): eas.destroy_actor(a)
