"""Moves the Ops Center entrance (frame, lid, padlock, pull-down ladder, the door and the arrival point) from the open space
by Danny's room to the round hatch in the ceiling of the parents' room (on the far side of Jazz's room), and puts two warm
lights in that room. Also turns the Nasty Burger inside lamps down to a normal brightness. Safe to run again."""
import unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if w.get_name() != "FentonWorks":
    assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(); les.load_level("/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"); w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
HX, HY, FIXTURE_BOTTOM, FLOOR = 7137.0, -1188.0, 787.0, 359.0       # the round hatch housing found by tracing the parents' room ceiling
group = [a for a in eas.get_all_level_actors() if str(a.get_folder_path()) == "OpsCenter Hatch"]
frame = next(a for a in group if a.get_actor_label() == "Ops Hatch Frame")
fl = frame.get_actor_location()
if abs(fl.x - HX) > 1 or abs(fl.y - HY) > 1:
    d = unreal.Vector(HX - fl.x, HY - fl.y, (FIXTURE_BOTTOM - 4) - fl.z)
    for a in group:
        a.modify(); a.set_actor_location(a.get_actor_location() + d, False, False)
    print("moved", len(group), "pieces by", [int(v) for v in d.to_tuple()])
removed = 0
for a in list(group):
    l = a.get_actor_location()
    if a.get_actor_label() == "Ops Hatch Ladder Rung" and l.z < FLOOR + 10: eas.destroy_actor(a); removed += 1
print("rungs below the floor taken off:", removed)
for a in eas.get_all_level_actors():
    lab = a.get_actor_label()
    if lab == "Ops Hatch Ladder Rail":
        o, e = a.get_actor_bounds(False); top, bottom = FIXTURE_BOTTOM - 8, FLOOR + 5
        s = a.get_actor_scale3d(); a.set_actor_scale3d(unreal.Vector(s.x, s.y, s.z * (top - bottom) / (2 * e.z)))
        l = a.get_actor_location(); a.set_actor_location(unreal.Vector(l.x, l.y, (top + bottom) / 2), False, False)
    elif lab == "Ops Hatch (up to the Ops Center)":
        a.set_actor_location(unreal.Vector(HX + 40, HY, FLOOR + 80), False, False)
    elif lab == "Arrival from the Ops Center":
        a.set_actor_location(unreal.Vector(HX + 190, HY, FLOOR + 92), False, False); a.set_actor_rotation(unreal.Rotator(0, 0, 180), False)
for a in list(eas.get_all_level_actors()):
    if a.get_actor_label().startswith("Parents Room Lamp"): eas.destroy_actor(a)
for i, (x, y) in enumerate(((7550, -1700), (7550, -1250))):
    l = eas.spawn_actor_from_class(unreal.PointLight, unreal.Vector(x, y, 790), unreal.Rotator(0, 0, 0))
    c = l.get_component_by_class(unreal.PointLightComponent); c.set_mobility(unreal.ComponentMobility.MOVABLE)
    c.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS); c.set_editor_property("intensity", 250.0); c.set_editor_property("attenuation_radius", 900.0)
    c.set_editor_property("light_color", unreal.Color(255, 226, 190, 255)); l.set_actor_label("Parents Room Lamp %d" % (i + 1)); l.set_folder_path("Lights/Parents Room")
for a in eas.get_all_level_actors():
    if a.get_actor_label() in ("Ops Hatch (up to the Ops Center)", "Arrival from the Ops Center", "Ops Hatch Frame"):
        print(" ", a.get_actor_label(), [int(v) for v in a.get_actor_location().to_tuple()])
print("Fenton Works saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))
les.load_level("/Game/ThirdPerson/Maps/NastyBurger/NastyBurger"); w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
for a in eas.get_all_level_actors():
    if a.get_actor_label().startswith("NB Inside Lamp"):
        c = a.get_component_by_class(unreal.PointLightComponent); was = (c.get_editor_property("intensity"), c.get_editor_property("intensity_units"))
        c.set_mobility(unreal.ComponentMobility.MOVABLE); c.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS); c.set_editor_property("intensity", 400.0)
        print("  ", a.get_actor_label(), "was", was, "now 400 cd")
print("Nasty Burger saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/NastyBurger/NastyBurger"))
