"""20 Dec: pictures of the 10 student and townsperson Blueprints in a row in TestLab. Stage "pose" spawns them as
temporary actors (not saved) playing the town idle animation; stage "shoot" (a later job, after the editor has ticked)
takes the pictures into Saved/ClaudeBridge/tmp/snaps and removes them."""
import unreal, math
STAGE = globals().get("STAGE", "pose")
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem); ELS = unreal.EditorLoadingAndSavingUtils
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
exec(open(unreal.Paths.project_saved_dir() + "ClaudeBridge/lib/snap.py").read())
X0, Y0, GAP = 400.0, 700.0, 125.0
KINDS = [f"/Game/Characters/NPCs/Students/BP_Student_{i}" for i in range(1, 6)] + [f"/Game/Characters/NPCs/Citizens/BP_Citizen_{i}" for i in range(1, 6)]
ANIM = globals().get("ANIM", "/Game/Characters/NPCs/Animations/A_NPC_Idle.A_NPC_Idle")
if STAGE == "pose":
    if not ues.get_editor_world().get_path_name().startswith("/Game/ThirdPerson/Maps/TestLab/TestLab"):
        assert not ELS.get_dirty_map_packages(), "unsaved map"
        assert les.load_level("/Game/ThirdPerson/Maps/TestLab/TestLab")
    world = ues.get_editor_world()
    for a in getattr(unreal, "_npc_show", []):
        try: eas.destroy_actor(a)
        except Exception: pass
    unreal._npc_show = []          # temporary actors are not in the level's actor list, so they are kept here between the two jobs
    anim = unreal.load_asset(ANIM)
    for i, p in enumerate(KINDS):
        x = X0 + i * GAP
        hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, Y0, 3000), unreal.Vector(x, Y0, -3000), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)
        z = hit.to_tuple()[5].z if hit else 0.0
        cls = unreal.EditorAssetLibrary.load_blueprint_class(p)
        a = eas.spawn_actor_from_class(cls, unreal.Vector(x, Y0, z + 88.0), unreal.Rotator(roll=0, pitch=0, yaw=-90), True)
        unreal._npc_show.append(a)
        for c in a.get_components_by_class(unreal.SkeletalMeshComponent):
            try:
                c.set_update_animation_in_editor(True)
                c.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
                c.play_animation(anim, True); c.set_position(0.37 * (i + 1), False)
            except Exception as e: print("anim", e)
        print(p.split("/")[-1], "at", round(x), round(z), "mesh", [c.get_editor_property("skeletal_mesh_asset").get_name() for c in a.get_components_by_class(unreal.SkeletalMeshComponent)])
else:
    acts = list(getattr(unreal, "_npc_show", []))
    assert acts, "nothing posed"
    z = acts[0].get_actor_location().z - 88.0
    mid = X0 + GAP * 4.5
    views = [("npc_row", (mid, Y0 - 820, z + 150), (mid, Y0, z + 95)),
             ("npc_students", (X0 + GAP * 2, Y0 - 430, z + 150), (X0 + GAP * 2, Y0, z + 100)),
             ("npc_citizens", (X0 + GAP * 7, Y0 - 430, z + 150), (X0 + GAP * 7, Y0, z + 100)),
             ("npc_back", (mid, Y0 + 820, z + 150), (mid, Y0, z + 95))]
    for j, k in enumerate((0, 1, 5, 6)):
        x = X0 + GAP * k
        views.append((f"npc_close{j}", (x + 60, Y0 - 165, z + 160), (x, Y0, z + 140)))
    print(shots(views, w=1600, h=900, fov=60.0, bias=globals().get("BIAS", 1.0)))
    for a in acts: eas.destroy_actor(a)
