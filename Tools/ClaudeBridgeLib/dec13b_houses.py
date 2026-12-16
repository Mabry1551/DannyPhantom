"""Stand-in houses for Paulina, Tucker and Star: each is a copy of the SamsHouse map with Sam's furniture, Sam and
the old exit zone taken out, and a small house of its own built in (living room, kitchen, the owner's bedroom with a
wardrobe that changes the owner's clothes while Danny overshadows them). Run once per house: build(owner)."""
import sys, importlib, unreal
sys.path.insert(0, unreal.Paths.project_saved_dir() + "ClaudeBridge/lib") if not any("ClaudeBridge/lib" in p for p in sys.path) else None
import blockout; importlib.reload(blockout)
eal = unreal.EditorAssetLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
THEMES = {"Paulina": ("Curtain", "White", "Yellow"), "Tucker": ("Green", "Chalkboard", "Metal"), "Star": ("Yellow", "White", "Curtain")}
OUTFITS = {"Paulina": ["/Game/Characters/Paulina/V2/MI_PaulinaV2_%s" % o for o in ("Normal", "Cheer", "Dance", "AtHome", "PhantomFan", "Base")]}
def build(owner):
    if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
    assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
    path = "/Game/ThirdPerson/Maps/Houses/%sHouse" % owner
    if eal.does_asset_exist(path):
        les.load_level(path)
    else:
        # "save as": open Sam's house and save it under the new name (copying a map asset directly crashed the editor)
        les.load_level("/Game/ThirdPerson/Maps/SamsHouse/SamsHouse")
        print("copy saved:", unreal.EditorLoadingAndSavingUtils.save_map(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(), path))
        les.load_level(path)
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    assert w.get_path_name().startswith(path), "not in the new map: " + w.get_path_name()
    for a in list(eas.get_all_level_actors()):
        cn = a.get_class().get_name()
        if cn.startswith(("BP_SamAI", "BP_TeleportZone")) or a.get_actor_label().startswith(("Exit Door", "Wardrobe ("))  : eas.destroy_actor(a)
    main, light, accent = THEMES[owner]
    b = blockout.Build("Blockout", -174.0); H = 400.0
    X0, X1, Y0, Y1 = -1000.0, 2600.0, -2000.0, 2000.0
    b.wall_y("Outer Wall", Y0, X0 - 15, X1 + 15, H); b.wall_y("Outer Wall", Y1, X0 - 15, X1 + 15, H)
    b.wall_x("Outer Wall", X0, Y0, Y1, H, doors=((0, 220),), door_h=250); b.wall_x("Outer Wall", X1, Y0, Y1, H)
    b.box("Ceiling", X0 - 20, X1 + 20, Y0 - 20, Y1 + 20, H, H + 20, "White", "Walls", shadow=False)
    b.box("Front Door Panel", X0 - 18, X0 - 8, -110, 110, 0, 250, "Door", "Walls")
    b.wall_x("Inner Wall", 800, Y0, Y1, H, doors=((-1000, 160), (1000, 160)), door_h=240)
    b.wall_y("Inner Wall", 0, 800, X1, H, doors=((1700, 160),), door_h=240)
    # living room (front, south)
    R = "Living Room"
    b.box("Rug", -700, 500, -1600, -500, 0, 2, accent, R, collide=False)
    b.sofa("Sofa", -100, -1750, 500, 110, "-y", main, R); b.table("Coffee Table", -100, -1150, 220, 90, h=45, folder=R)
    b.box("TV", -400, 200, -560, -550, 90, 280, "Chalkboard", R, collide=False); b.box("TV Unit", -450, 250, -600, -540, 0, 60, "Desk", R)
    b.plant("Plant", -850, -1800); b.plant("Plant", 650, -1800)
    # kitchen (front, north)
    R = "Kitchen"
    b.box("Counter", -900, 600, Y1 - 90, Y1 - 20, 0, 90, light, R); b.box("Counter Top", -910, 610, Y1 - 95, Y1 - 20, 90, 96, "Desk", R)
    b.box("Fridge", 620, 760, Y1 - 110, Y1 - 20, 0, 220, "Metal", R); b.table("Kitchen Table", -150, 1100, 260, 140, folder=R)
    for x in (-250, -50): b.chair("Chair", x, 1000, "-y", folder=R); b.chair("Chair", x, 1200, "+y", folder=R)
    # the owner's bedroom (back, south) and a den (back, north)
    R = "%s's Room" % owner
    b.at("Bed", 2200, -1500, 0, 220, 320, 50, light, R); b.at("Bedspread", 2200, -1450, 50, 215, 230, 12, main, R); b.at("Headboard", 2200, -1660, 0, 230, 20, 140, "Desk", R)
    b.box("Wardrobe", 900, 980, -1700, -1100, 0, 250, main, R); b.table("Desk", 1500, -1900, 240, 90, folder=R); b.chair("Desk Chair", 1500, -1800, "+y", folder=R)
    b.box("Mirror", 2580, 2590, -900, -500, 80, 260, "Glass", R, collide=False); b.box("Rug", 1300, 2300, -1100, -300, 0, 2, accent, R, collide=False)
    R = "Den"
    b.sofa("Couch", 1700, 1850, 600, 110, "+y", accent, R); b.shelf("Bookcase", 2480, 2560, 400, 1500, 260, folder=R); b.plant("Plant", 1000, 1800)
    # the way out, the arrival spot and the wardrobe that dresses the owner
    door = eas.spawn_actor_from_class(unreal.DPLevelDoor, unreal.Vector(X0 + 90, 0, -174 + 100), unreal.Rotator(0, 0, 0))
    door.set_actor_label("Exit Door (to the street)"); door.set_folder_path("Doors")
    door.set_editor_property("level_name", "OpenWorldMap"); door.set_editor_property("arrival_location", "Spawn_%sHouse" % owner)
    door.get_editor_property("interactable").set_editor_property("prompt_text", unreal.Text("Go outside"))
    ward = eas.spawn_actor_from_class(unreal.DPHostWardrobe, unreal.Vector(1060, -1400, -174 + 100), unreal.Rotator(0, 0, 0))
    ward.set_actor_label("Wardrobe (%s's clothes)" % owner); ward.set_folder_path("Doors")
    ward.set_editor_property("owner_name", owner)
    ward.set_editor_property("outfits", [eal.load_asset(p) for p in OUTFITS.get(owner, []) if eal.does_asset_exist(p)])
    for a in eas.get_all_level_actors():
        if a.get_class().get_name() == "PlayerStart":
            a.set_actor_location(unreal.Vector(X0 + 300, 0, -174 + 100), False, False); a.set_actor_rotation(unreal.Rotator(0, 0, 0), False)
    print(owner, "house pieces:", b.n, "outfits:", len(ward.get_editor_property("outfits")), "saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, path))
