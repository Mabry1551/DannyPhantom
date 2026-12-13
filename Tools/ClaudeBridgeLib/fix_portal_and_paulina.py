"""Two small level fixes. (1) Fenton Works: the portal's left door was hidden when the level starts and never shown
again, while the main menu shows both doors; the 'portal is open' relay now shows the left door as well.
(2) Casper High: Paulina at the dance uses the real Paulina model instead of a tinted stand-in student.
Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem); les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
P = "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"; les.load_level(P); w = ues.get_editor_world()
for a in eas.get_all_level_actors():
    if a.get_class().get_name() == "BP_Portal_C":
        for k in ("PortalActive?", "PortalActive"):
            try: print("portal", k, "=", a.get_editor_property(k))
            except Exception: pass
    if isinstance(a, unreal.DPStoryFlagRelay) and a.get_actor_label() == "M2 Relay Doors":
        t = [str(x) for x in a.get_editor_property("trigger_components")]; print("doors relay sets off:", t)
        if "DoorL" not in t: a.modify(); a.set_editor_property("trigger_components", t + ["DoorL"]); print("   added DoorL")
print("Fenton Works saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, P))
P = "/Game/ThirdPerson/Maps/CasperHigh/Casper_High"; les.load_level(P); w = ues.get_editor_world()
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
p = acts.get("M5 Paulina") or acts.get("M5 Paulina (stand-in)"); sk = eal.load_asset("/Game/Characters/Paulina/SK_Paulina"); idle = eal.load_asset("/Game/Characters/Paulina/Animations/Paulina_Idle")
if p and sk:
    p.modify(); m = p.get_editor_property("mesh")
    m.set_skeletal_mesh_asset(sk); m.set_editor_property("override_materials", []); m.set_editor_property("relative_scale3d", unreal.Vector(1, 1, 1))
    m.set_editor_property("relative_rotation", unreal.Rotator(0, 0, -90)); m.set_editor_property("relative_location", unreal.Vector(0, 0, -90))
    if idle: p.set_editor_property("idle_animation", idle)
    p.set_actor_label("M5 Paulina")
    print("Paulina now uses", m.get_skeletal_mesh_asset().get_name(), "idle:", idle.get_name() if idle else None, "at", p.get_actor_location())
else: print("Paulina actor or model missing:", p, sk)
print("Casper High saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, P))
