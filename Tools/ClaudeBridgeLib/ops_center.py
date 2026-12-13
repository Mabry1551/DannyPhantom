"""The Fenton Works Ops Center (the observatory on the roof) as its own map, stand-in shapes:
round room under a dome with a slot, central ghost-tracking console with a town map table (opens the town map),
weapon racks, supply lockers, a receiver station, the ghost shield generator controls, a scanner telescope at the
dome slot (shows how many zones are still haunted), a floor hatch back down to the house, and a sealed launch-bay
door for later. Real lights only, no sun (nothing can leak). Map: /Game/ThirdPerson/Maps/OpsCenter/OpsCenter.
Safe to run again (rebuilds only its own Blockout folder and travel pieces)."""
import math, sys, importlib, unreal
sys.path.insert(0, unreal.Paths.project_saved_dir() + "ClaudeBridge/lib") if not any("ClaudeBridge/lib" in p for p in sys.path) else None
import blockout; importlib.reload(blockout)
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map changes"
MAP = "/Game/ThirdPerson/Maps/OpsCenter/OpsCenter"
if eal.does_asset_exist(MAP): les.load_level(MAP)
else:
    assert les.new_level_from_template(MAP, "/Engine/Maps/Templates/Template_Default")
    for a in list(eas.get_all_level_actors()):
        if isinstance(a, (unreal.StaticMeshActor, unreal.PlayerStart, unreal.DirectionalLight)): eas.destroy_actor(a)   # template floor, start and sun
w = ues.get_editor_world(); assert w.get_name() == "OpsCenter", w.get_name()
w.get_world_settings().set_editor_property("default_game_mode", eal.load_blueprint_class("/Game/ThirdPerson/Blueprints/BP_ThirdPersonGameMode"))
for a in list(eas.get_all_level_actors()):
    if isinstance(a, unreal.DirectionalLight): eas.destroy_actor(a)
    if isinstance(a, unreal.SkyLight): a.get_component_by_class(unreal.SkyLightComponent).set_editor_property("intensity", 0.25)
    if str(a.get_folder_path()).startswith("Ops"): eas.destroy_actor(a)
b = blockout.Build("Blockout", 0.0)
R, H, T = 900.0, 420.0, 30.0           # room radius, wall height, wall thickness
N = 20
def ring_xy(r, ang): return r * math.cos(ang), r * math.sin(ang)
# ---- floor, walls, dome (the dome has a slot facing +X for the scanner) ----
b.cyl("Floor", 0, 0, -30, 0, 2 * R + 80, "Metal", "Shell")
b.cyl("Floor Ring", 0, 0, 0, 1.5, 820, "Green", "Shell", collide=False)
b.cyl("Floor Inner", 0, 0, 1.5, 3, 760, "Chalkboard", "Shell", collide=False)
seg = 2 * R * math.tan(math.pi / N) + 12
for i in range(N):
    ang = 2 * math.pi * i / N; x, y = ring_xy(R + T / 2, ang)
    b.at("Wall", x, y, 0, seg, T, H, "WallInterior", "Shell", yaw=math.degrees(ang) + 90)
    if i % 2 == 0: b.at("Wall Stripe", *ring_xy(R - 2, ang), 280, seg, 4, 18, "Green", "Shell", yaw=math.degrees(ang) + 90, collide=False)
SLOT = (-0.35, 0.35)                     # radians either side of +X left open in the upper dome
def in_slot(ang):
    a = math.atan2(math.sin(ang), math.cos(ang)); return SLOT[0] < a < SLOT[1]
RINGS = [(0, 22), (22, 44), (44, 66)]
for k, (p0, p1) in enumerate(RINGS):
    pm = math.radians((p0 + p1) / 2.0); hr = R * math.cos(pm); z = H + R * 0.75 * math.sin(pm)
    height = R * math.radians(p1 - p0) * 1.02
    width = 2 * hr * math.tan(math.pi / N) + 14
    for i in range(N):
        ang = 2 * math.pi * i / N
        if k >= 1 and in_slot(ang): continue
        x, y = ring_xy(hr + T / 2, ang); yaw = math.degrees(ang) + 90
        # lean the panel's top toward the middle: pick the roll sign that does that
        inward = unreal.Vector(-math.cos(ang), -math.sin(ang), 0)
        roll = math.degrees(pm)
        if unreal.Rotator(roll, 0, yaw).get_up_vector().dot(inward) < 0: roll = -roll
        b.at("Dome Panel", x, y, z - height / 2, width, T, height, "White", "Shell", yaw=yaw, roll=roll)
cap_r = R * math.cos(math.radians(66)) + 40; cap_z = H + R * 0.75 * math.sin(math.radians(66))
b.cyl("Dome Cap", 0, 0, cap_z, cap_z + T, 2 * cap_r, "White", "Shell")
b.cyl("Dome Cap Ring", 0, 0, cap_z - 12, cap_z, 2 * cap_r + 40, "Green", "Shell", collide=False)
# ---- central ghost-tracking console with the town map table ----
C = "Console"
b.cyl("Console Base", 0, 0, 0, 85, 300, "Metal", C)
b.cyl("Map Table", 0, 0, 85, 95, 280, "Chalkboard", C)
for gx in range(-100, 101, 50): b.box("Map Road", gx - 2, gx + 2, -110, 110, 95, 96, "Yellow", C, collide=False)
for gy in range(-100, 101, 50): b.box("Map Road", -110, 110, gy - 2, gy + 2, 95, 96, "Yellow", C, collide=False)
for (zx, zy, m) in ((-75, -75, "Green"), (25, -75, "Curtain"), (-75, 25, "Curtain"), (25, 25, "Green"), (75, 75, "Curtain")):
    b.box("Map Zone", zx, zx + 40, zy, zy + 40, 95, 96.5, m, C, collide=False)
for i in range(4):
    ang = math.pi / 4 + i * math.pi / 2; x, y = ring_xy(190, ang); yaw = math.degrees(ang) + 90
    b.at("Console Screen Post", x, y, 0, 12, 12, 180, "Metal", C, yaw=yaw)
    b.at("Console Screen", *ring_xy(200, ang), 150, 120, 6, 80, "Glass", C, yaw=yaw, collide=False)
b.cyl("Console Beacon", 0, 0, 95, 110, 30, "Green", C, collide=False)
t = eas.spawn_actor_from_class(unreal.DPOpsTerminal, unreal.Vector(0, 0, 100), unreal.Rotator(0, 0, 0)); t.set_actor_label("Ops Console (town map)"); t.set_folder_path("Ops/Use")
t.set_editor_property("mode", unreal.DPOpsTerminalMode.TOWN_MAP); t.get_components_by_class(unreal.DPInteractableComponent)[0].set_editor_property("interact_radius", 260.0)
# ---- weapon racks (west) and supply lockers (south-west) ----
for i, deg in enumerate(range(140, 201, 20)):
    ang = math.radians(deg); x, y = ring_xy(R - 45, ang); yaw = deg + 90
    b.at("Weapon Rack", x, y, 0, 180, 40, 220, "Metal", "Racks", yaw=yaw)
    for j in range(3):
        gx, gy = ring_xy(R - 72, ang + math.radians(-6 + 6 * j))
        b.at("Rack Gadget", gx, gy, 70 + 50 * j, 22, 16, 22, ("Green", "White", "Yellow")[j], "Racks", yaw=yaw, collide=False)
        b.at("Rack Barrel", gx, gy, 92 + 50 * j, 110, 10, 10, "Chalkboard", "Racks", yaw=yaw, collide=False)
for deg in range(215, 286, 14):
    ang = math.radians(deg); x, y = ring_xy(R - 40, ang)
    b.at("Supply Locker", x, y, 0, 120, 60, 230, "Locker", "Lockers", yaw=deg + 90)
    b.at("Locker Label", *ring_xy(R - 72, ang), 180, 60, 3, 18, "Green", "Lockers", yaw=deg + 90, collide=False)
# ---- receiver station (north-west) with a dish above ----
ang = math.radians(115); x, y = ring_xy(R - 120, ang)
b.at("Receiver Desk", x, y, 0, 260, 90, 80, "Metal", "Receiver", yaw=115 + 90)
for k in (-1, 0, 1): b.at("Receiver Screen", *ring_xy(R - 70, ang + math.radians(5 * k)), 100, 70, 6, 50, "Glass", "Receiver", yaw=115 + 90, collide=False)
dx, dy = ring_xy(R - 160, ang)
b.cyl("Dish Mast", dx, dy, 80, 300, 14, "Metal", "Receiver")
b.at("Dish", dx, dy, 290, 160, 160, 60, "White", "Receiver", shape="Cone", pitch=150.0, collide=False)
# ---- ghost shield generator controls (north) ----
ang = math.radians(60); gx, gy = ring_xy(R - 170, ang)
b.cyl("Shield Generator", gx, gy, 0, 300, 160, "Metal", "Shield")
for z in (60, 140, 220): b.cyl("Shield Coil", gx, gy, z, z + 18, 176, "Green", "Shield", collide=False)
b.cyl("Shield Core", gx, gy, 300, 330, 90, "Glass", "Shield", collide=False)
px, py = ring_xy(R - 330, ang)
b.at("Shield Controls", px, py, 0, 110, 70, 105, "Metal", "Shield", yaw=60 + 90)
b.at("Shield Lever Panel", px, py, 105, 90, 50, 8, "Yellow", "Shield", yaw=60 + 90, collide=False)
# ---- scanner telescope aimed out of the dome slot (+X) ----
b.cyl("Scanner Mount", R - 330, 0, 0, 160, 120, "Metal", "Scanner")
tube_len, tilt = 520.0, 48.0
tx, tz = R - 330 + math.cos(math.radians(tilt)) * tube_len / 2, 160 + math.sin(math.radians(tilt)) * tube_len / 2
b.at("Scanner Tube", tx, 0, tz - 35, tube_len, 70, 70, "White", "Scanner", pitch=tilt, collide=False)
b.at("Scanner Lens", R - 330 + math.cos(math.radians(tilt)) * tube_len, 0, 160 + math.sin(math.radians(tilt)) * tube_len - 45, 20, 90, 90, "Glass", "Scanner", pitch=tilt, collide=False)
s = eas.spawn_actor_from_class(unreal.DPOpsTerminal, unreal.Vector(R - 430, 0, 100), unreal.Rotator(0, 0, 0)); s.set_actor_label("Ops Scanner (haunted zones)"); s.set_folder_path("Ops/Use")
s.set_editor_property("mode", unreal.DPOpsTerminalMode.ZONE_SCANNER); sc = s.get_components_by_class(unreal.DPInteractableComponent)[0]
sc.set_editor_property("prompt_text", unreal.Text("Use the scanner")); sc.set_editor_property("interact_radius", 220.0)
b.at("Scanner Panel", R - 430, 0, 0, 60, 80, 100, "Metal", "Scanner")
# ---- floor hatch and ladder down to the house (south) ----
hx, hy = ring_xy(R - 260, math.radians(270))
b.box("Hatch Frame", hx - 85, hx + 85, hy - 85, hy + 85, 0, 6, "Yellow", "Hatch", collide=False)
b.box("Hatch Opening", hx - 65, hx + 65, hy - 65, hy + 65, 6, 7, "Chalkboard", "Hatch", collide=False)
for dxr in (-40, 40): b.box("Ladder Rail", hx + dxr - 4, hx + dxr + 4, hy - 4, hy + 4, 0, 110, "Metal", "Hatch")
b.box("Ladder Top Rung", hx - 44, hx + 44, hy - 3, hy + 3, 100, 106, "Metal", "Hatch", collide=False)
d = eas.spawn_actor_from_class(unreal.DPLevelDoor, unreal.Vector(hx, hy, 90), unreal.Rotator(0, 0, 0)); d.set_actor_label("Ops Hatch (down to the house)"); d.set_folder_path("Ops/Travel")
d.set_editor_property("level_name", "FentonWorks"); d.set_editor_property("arrival_location", "Spawn_OpsHatch")
dc = d.get_components_by_class(unreal.DPInteractableComponent)[0]; dc.set_editor_property("prompt_text", unreal.Text("Climb down to the house")); dc.set_editor_property("interact_radius", 200.0)
ps = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(hx, hy + 160, 100), unreal.Rotator(0, 0, 90)); ps.set_editor_property("player_start_tag", "Spawn_1"); ps.set_actor_label("Ops Arrival (from the hatch)"); ps.set_folder_path("Ops/Travel")
# ---- sealed launch-bay door (east wall, under the slot side) for later ----
ang = math.radians(325); lx, ly = ring_xy(R - 8, ang)
b.at("Launch Bay Door", lx, ly, 0, 300, 16, 320, "Metal", "LaunchBay", yaw=325 + 90)
for k in range(5): b.at("Launch Bay Stripe", *ring_xy(R - 18, ang + math.radians(-7 + 3.5 * k)), 40, 18, 4, 240, ("Yellow", "Chalkboard")[k % 2], "LaunchBay", yaw=325 + 90, collide=False)
lbl = eas.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(*ring_xy(R - 20, ang), 360), unreal.Rotator(0, 0, 325 + 180))
tr = lbl.get_component_by_class(unreal.TextRenderComponent); tr.set_editor_property("text", unreal.Text("LAUNCH BAY")); tr.set_editor_property("world_size", 40.0); tr.set_editor_property("horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER); tr.set_editor_property("text_render_color", unreal.Color(255, 210, 40, 255))
lbl.set_actor_label("Launch Bay Sign"); lbl.set_folder_path("Ops/LaunchBay")
lp = eas.spawn_actor_from_class(unreal.DPInteractPoint, unreal.Vector(*ring_xy(R - 120, ang), 100), unreal.Rotator(0, 0, 0)); lp.set_actor_label("Launch Bay (sealed)"); lp.set_folder_path("Ops/LaunchBay")
lc = lp.get_components_by_class(unreal.DPInteractableComponent)[0]
for k, v in (("interact_tag", "OpsLaunchBay"), ("prompt_text", unreal.Text("Launch bay (sealed)")), ("dialogue_scene", "Ops_LaunchLocked"), ("only_during_objective", False), ("interact_radius", 220.0)): lc.set_editor_property(k, v)
# ---- lights ----
for i in range(8):
    ang = 2 * math.pi * i / 8 + 0.2; x, y = ring_xy(R - 180, ang)
    l = eas.spawn_actor_from_class(unreal.PointLight, unreal.Vector(x, y, 360), unreal.Rotator(0, 0, 0))
    lc2 = l.get_component_by_class(unreal.PointLightComponent); lc2.set_editor_property("intensity", 7000.0); lc2.set_editor_property("attenuation_radius", 1100.0); lc2.set_editor_property("light_color", unreal.Color(225, 245, 235, 255))
    l.set_actor_label("Ops Light"); l.set_folder_path("Ops/Lights")
sp = eas.spawn_actor_from_class(unreal.SpotLight, unreal.Vector(0, 0, 700), unreal.Rotator(0, -90, 0))
spc = sp.get_component_by_class(unreal.SpotLightComponent); spc.set_editor_property("intensity", 30000.0); spc.set_editor_property("outer_cone_angle", 30.0); spc.set_editor_property("light_color", unreal.Color(170, 255, 190, 255))
sp.set_actor_label("Ops Console Light"); sp.set_folder_path("Ops/Lights")
g = eas.spawn_actor_from_class(unreal.PointLight, unreal.Vector(gx, gy, 250), unreal.Rotator(0, 0, 0))
gc = g.get_component_by_class(unreal.PointLightComponent); gc.set_editor_property("intensity", 4000.0); gc.set_editor_property("attenuation_radius", 500.0); gc.set_editor_property("light_color", unreal.Color(80, 255, 120, 255)); g.set_actor_label("Shield Generator Glow"); g.set_folder_path("Ops/Lights")
print("Ops Center pieces:", b.n, "| save_map:", unreal.EditorLoadingAndSavingUtils.save_map(w, MAP))
