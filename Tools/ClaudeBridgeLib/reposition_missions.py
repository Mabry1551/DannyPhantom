import unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert world.get_name() == "Casper_High"
FZ = -174.45
for a in eas.get_all_level_actors():
    if a.get_actor_label() == "Front Doors":
        eas.destroy_actor(a)
# label: (x, y, z above floor, yaw, box extent or None)
POS = {
    "M1 Locker": (1000, -2200, 150, 0, (450, 150)),
    "M1 Sam": (850, -1750, 92, -90, None),
    "M1 Tucker": (1150, -1750, 92, -90, None),
    "M1 Paulina (stand-in)": (1350, 300, 92, 180, None),
    "M1 Dash": (1000, 1300, 150, 0, (450, 150)),
    "M1 Dash (stand-in)": (1000, 1650, 92, -90, None),
    "M1 Classroom": (330, 2500, 150, 0, (150, 200)),
    "M1 Mr. Lancer": (-700, 2600, 92, 0, None),
    "M1 Front Doors": (1000, -3650, 150, 0, (450, 250)),
    "M1 Mission Starter": (1000, -6500, 150, 0, None),
    "M5 Gym Entrance": (1700, -500, 150, 0, (150, 300)),
    "M5 Ember": (3650, -500, 192, 180, None),
    "M5 Speaker Stack 1": (3650, 1050, 120, 180, None),
    "M5 Speaker Stack 2": (3650, -2050, 120, 180, None),
    "M5 Speaker Stack 3": (2400, 1350, 120, 180, None),
    "M5 Sam": (1850, -150, 92, 0, None),
    "M5 Tucker": (1850, -850, 92, 0, None),
    "M5 Outside": (1000, -5300, 150, 0, (400, 300)),
    "M5 Mission Starter": (1000, -6500, 150, 0, None),
}
moved = []
for a in eas.get_all_level_actors():
    p = POS.get(a.get_actor_label())
    if not p:
        continue
    x, y, z, yaw, ext = p
    a.set_actor_location(unreal.Vector(x, y, FZ + z), False, False)
    a.set_actor_rotation(unreal.Rotator(0, 0, yaw), False)
    if ext:
        a.get_editor_property("box").set_box_extent(unreal.Vector(ext[0], ext[1], 150))
    moved.append(a.get_actor_label())
missing = sorted(set(POS) - set(moved))
print("moved:", len(moved), " missing:", missing)
print("save_map:", unreal.EditorLoadingAndSavingUtils.save_map(world, "/Game/ThirdPerson/Maps/CasperHigh/Casper_High"))
