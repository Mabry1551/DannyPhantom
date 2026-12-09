"""Ember's song comes out of the loudspeakers themselves (each one is a point you can hear it from, and goes quiet
when broken), and out of a stand-in speaker in Jazz's room during M6. Handles whichever map is loaded. Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
SONG = eal.load_asset("/Game/Audio/SFX/E_berSong")
T = unreal.DPBlueprintGraphTools
for path, prop, val in (("/Game/Bosses/Ember/BP_SpeakerStack", "loop_sound", SONG), ("/Game/Bosses/Ember/BP_EmberBoss", "perform_sound", None)):
    bp = eal.load_asset(path); unreal.get_default_object(bp.generated_class()).set_editor_property(prop, val)
    print(path.split("/")[-1], prop, "=", val.get_name() if val else None, "|", T.compile_with_report(bp)[:50], eal.save_asset(path, only_if_is_dirty=False))
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
def speakers(prefix, missions, distance):
    n = 0
    for l, a in acts.items():
        if l.startswith(prefix):
            a.modify(); a.set_editor_property("sound_missions", missions); a.set_editor_property("sound_distance", distance); a.set_editor_property("loop_sound", SONG); n += 1
    print(prefix, "speakers playing the song during", missions, ":", n)
if w.get_name() == "Casper_High":
    speakers("M5 Speaker Stack", ["M5"], 4000.0)
    print("saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/CasperHigh/Casper_High"))
elif w.get_name() == "OpenWorldMap":
    speakers("M8 Loudspeaker", ["M8"], 6500.0)
    print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
elif w.get_name() == "FentonWorks":
    UP_Z = 359.0
    spot = acts["M6 Jazz Spot (her room, music on)"]; spot.modify(); spot.set_editor_property("sound", None)
    p = spot.get_actor_location()
    def top(x, y):
        h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, UP_Z + 200), unreal.Vector(x, y, UP_Z - 30), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)
        return h.to_tuple()[4].z if h else None
    place = None
    for dx, dy in ((0, -130), (0, 130), (-130, 0), (130, 0), (-110, -110), (110, -110), (-110, 110), (110, 110)):
        f = top(p.x + dx, p.y + dy)
        if f is not None and abs(f - UP_Z) < 12: place = (p.x + dx, p.y + dy); break
    if not place: raise RuntimeError("no floor beside Jazz for the speaker")
    for a in list(eas.get_all_level_actors()):
        if str(a.get_folder_path()) == "Missions/M6/Speaker": eas.destroy_actor(a)
    def box(label, half, z0, z1, mat, shape="Cube"):
        a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(place[0], place[1], UP_Z + (z0 + z1) / 2), unreal.Rotator(0, 0, 0))
        c = a.static_mesh_component; c.set_static_mesh(eal.load_asset("/Engine/BasicShapes/" + shape)); c.set_material(0, eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + mat))
        a.set_actor_scale3d(unreal.Vector(half[0] * 2 / 100.0, half[1] * 2 / 100.0, (z1 - z0) / 100.0)); a.set_actor_label(label); a.set_folder_path("Missions/M6/Speaker")
    box("Jazz's Speaker (stand-in)", (18, 22), 0, 70, "Asphalt"); box("Jazz's Speaker Cone", (13, 13), 36, 62, "Metal", "Sphere")
    sp = acts.get("M6 Jazz Speaker Sound") or eas.spawn_actor_from_class(unreal.DPMissionPlacement, unreal.Vector(place[0], place[1], UP_Z + 50.0), unreal.Rotator(0, 0, 0))
    sp.set_actor_label("M6 Jazz Speaker Sound"); sp.set_actor_location(unreal.Vector(place[0], place[1], UP_Z + 50.0), False, False); sp.set_folder_path("Missions/M6/Speaker")
    sp.set_editor_property("target", None); sp.set_editor_property("missions", ["M6"]); sp.set_editor_property("sound", SONG); sp.set_editor_property("sound_distance", 1500.0)
    print("Jazz's speaker at (%.0f, %.0f), plays the song during M6" % place)
    print("saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))
