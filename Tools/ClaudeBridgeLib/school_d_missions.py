import sys, importlib, unreal
sys.path.insert(0, unreal.Paths.project_saved_dir() + "ClaudeBridge/lib")
import school_common as S; importlib.reload(S)
w = S.world(); eas = S.eas; FZ = S.FZ; LA = S.eal.load_asset

# recreate the story NPCs that are missing from the open map
have = {a.get_actor_label() for a in eas.get_all_level_actors()}
SAM = ("/Game/Characters/Sam/Basic/SamManson", "/Game/Characters/Sam/Basic/Animations/Neutral_Idle")
TUCK = ("/Game/Characters/Tucker/TuckerFoley/TuckerFoley1", "/Game/Characters/Tucker/TuckerFoley/Animations/Texting_While_Standing")
LANC = ("/Game/Characters/Lancer/MrLancer", "/Game/Characters/Lancer/Animations/Orc_Idle__1__Anim_mixamo_com")
NEED = {
    "M1 Sam": (SAM, "Missions/M1", "M1", "M1_Friends", "Talk to Sam and Tucker"),
    "M1 Tucker": (TUCK, "Missions/M1", "M1", "M1_Friends", "Talk to Sam and Tucker"),
    "M1 Mr. Lancer": (LANC, "Missions/M1", "M1", "NoTalk", "Talk"),
    "M5 Sam": (SAM, "Missions/M5", "M5", "NoTalk", "Talk"),
    "M5 Tucker": (TUCK, "Missions/M5", "M5", "NoTalk", "Talk"),
}
made = []
for label, ((mesh, idle), folder, mission, tag, prompt) in NEED.items():
    if label in have:
        continue
    a = eas.spawn_actor_from_class(unreal.DPStoryNPC, unreal.Vector(0, 0, FZ + 92), unreal.Rotator(0, 0, 0))
    a.set_actor_label(label); a.set_folder_path(folder)
    a.get_editor_property("mesh").set_skeletal_mesh_asset(LA(mesh)); a.set_editor_property("idle_animation", LA(idle))
    a.set_editor_property("only_during_missions", [mission])
    i = a.get_editor_property("interactable")
    i.set_editor_property("interact_tag", tag); i.set_editor_property("dialogue_scene", "")
    i.set_editor_property("prompt_text", unreal.Text(prompt)); i.set_editor_property("only_during_objective", True)
    made.append(label)
print("recreated:", made)

# label: (x, y, z above floor, yaw, trigger box half-size or None)  -- Unreal cm, from the floor plan
POS = {
    "M1 Mission Starter": (600, -5600, 150, 0, None),
    "M1 Locker": (600, -1000, 150, 0, (380, 200)),
    "M1 Sam": (450, -650, 92, -90, None),
    "M1 Tucker": (750, -650, 92, -90, None),
    "M1 Paulina NPC": (850, -300, 92, 180, None),
    "M1 Dash": (600, 300, 150, 0, (380, 150)),
    "M1 Dash NPC": (750, 500, 92, -90, None),
    "M1 Classroom": (-100, 600, 150, 0, (150, 200)),
    "M1 Mr. Lancer": (-780, 1050, 92, 0, None),
    "M1 Front Doors": (600, -3750, 150, 0, (400, 200)),
    "M5 Mission Starter": (600, -5600, 150, 0, None),
    "M5 Sam": (3000, 300, 92, 90, None),
    "M5 Tucker": (3400, 300, 92, 90, None),
    "M5 Gym Entrance": (3200, 800, 150, 0, (300, 150)),
    "M5 Ember": (3200, 3700, 192, -90, None),
    "M5 Speaker Stack 1": (2250, 3600, 120, -90, None),
    "M5 Speaker Stack 2": (4150, 3600, 120, -90, None),
    "M5 Speaker Stack 3": (3850, 2600, 120, 180, None),
    "M5 Outside": (600, -4500, 150, 0, (400, 300)),
}
moved = []
for a in eas.get_all_level_actors():
    lab = a.get_actor_label()
    p = POS.get(lab)
    if p:
        x, y, z, yaw, ext = p
        a.set_actor_location(unreal.Vector(x, y, FZ + z), False, False)
        a.set_actor_rotation(unreal.Rotator(0, 0, yaw), False)
        if ext:
            a.get_editor_property("box").set_box_extent(unreal.Vector(ext[0], ext[1], 150))
        moved.append(lab)
    elif lab == "BP_TeleportZone":
        l = a.get_actor_location()          # sat at the old front doors; keep it at the new ones
        a.set_actor_location(unreal.Vector(l.x - 400, l.y, l.z), False, False); moved.append(lab)
    elif lab == "BP_Lancer":
        l = a.get_actor_location()          # was standing in room 103's doorway; now in his office
        a.set_actor_location(unreal.Vector(2300, -3150, l.z), False, False)
        a.set_actor_rotation(unreal.Rotator(0, 0, -90), False); moved.append(lab)
print("moved:", len(moved), " missing:", sorted(set(POS) - set(moved)))
print("save_map:", unreal.EditorLoadingAndSavingUtils.save_map(w, S.MAP))
