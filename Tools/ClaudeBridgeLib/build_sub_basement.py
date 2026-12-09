"""Blockout of the Fenton Works sub-basement: a garage under the lab floor that Danny phases down into.
Placeholder boxes only. The Fenton vehicle (GAV) is a stand-in; it moves up to the vehicle pad later in the game.
Run again to rebuild: it removes everything in the SubBasement folder first."""
import unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
MAP = "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"
if les.is_in_play_in_editor():
    raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert w.get_name() == "FentonWorks", w.get_name()
F = "SubBasement"
old = [a for a in eas.get_all_level_actors() if str(a.get_folder_path()).startswith(F)]
for a in old:
    eas.destroy_actor(a)
LAB_Z = -317.0                      # top of the lab floor
X0, X1, Y0, Y1 = 8350.0, 10650.0, -3250.0, -1550.0
ZF, ZC = -800.0, LAB_Z - 22.0       # sub-basement floor top, ceiling underside
mats, n = {}, [0]
def mat(name):
    if name not in mats: mats[name] = eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + name)
    return mats[name]
def box(x0, x1, y0, y1, z0, z1, m, label, shape="Cube", collide=True, rot=None):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), rot or unreal.Rotator(0, 0, 0))
    c = a.static_mesh_component
    c.set_static_mesh(eal.load_asset("/Engine/BasicShapes/" + shape)); c.set_material(0, mat(m))
    a.set_actor_scale3d(unreal.Vector(abs(x1 - x0) / 100.0, abs(y1 - y0) / 100.0, abs(z1 - z0) / 100.0))
    if not collide: c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    a.set_actor_label(label); a.set_folder_path(F); n[0] += 1
    return a
T = 30.0
box(X0 - T, X1 + T, Y0 - T, Y1 + T, ZF - 20, ZF, "Concrete", "Sub-Basement Floor")
box(X0 - T, X1 + T, Y0 - T, Y1 + T, ZC, ZC + 6, "Concrete", "Sub-Basement Ceiling (no collision: Danny falls through it)", collide=False)
box(X0 - T, X0, Y0 - T, Y1 + T, ZF, ZC, "WallInterior", "Sub-Basement Wall West")
box(X1, X1 + T, Y0 - T, Y1 + T, ZF, ZC, "WallInterior", "Sub-Basement Wall East")
box(X0, X1, Y0 - T, Y0, ZF, ZC, "WallInterior", "Sub-Basement Wall South")
box(X0, X1, Y1, Y1 + T, ZF, ZC, "WallInterior", "Sub-Basement Wall North")
# parking bay lines and a hazard strip
for y in (-2700.0, -2100.0):
    box(8750, 9850, y - 6, y + 6, ZF, ZF + 1, "Yellow", "Bay Line", collide=False)
box(X1 - 260, X1 - 240, Y0 + 200, Y1 - 200, ZF, ZF + 1, "Yellow", "Hazard Line", collide=False)
# garage door (closed) on the east wall: where the vehicle will leave from later
box(X1 - 8, X1, -2750, -2050, ZF, ZF + 330, "Metal", "Garage Door (closed)")
# ---- Fenton vehicle stand-in, nose pointing east ----
VX, VY = 9300.0, -2400.0
box(VX - 360, VX + 360, VY - 140, VY + 140, ZF + 55, ZF + 300, "Metal", "Fenton GAV (stand-in) Body")
box(VX - 362, VX + 362, VY - 142, VY + 142, ZF + 120, ZF + 150, "Green", "Fenton GAV Stripe", collide=False)
box(VX + 300, VX + 363, VY - 125, VY + 125, ZF + 190, ZF + 280, "Glass", "Fenton GAV Windshield", collide=False)
box(VX - 250, VX + 150, VY - 100, VY + 100, ZF + 300, ZF + 345, "Trim", "Fenton GAV Roof Gear")
for wx in (-240.0, 240.0):
    box(VX + wx - 50, VX + wx + 50, VY - 150, VY + 150, ZF, ZF + 100, "Asphalt", "Fenton GAV Wheels", shape="Cylinder", rot=unreal.Rotator(90, 0, 0))
t = eas.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(VX, VY - 144, ZF + 220), unreal.Rotator(0, 0, -90))
t.set_actor_label("Fenton GAV Lettering"); t.set_folder_path(F)
t.text_render.set_text(unreal.Text("FENTON")); t.text_render.set_editor_property("world_size", 60.0)
t.text_render.set_editor_property("horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER)
t.text_render.set_editor_property("text_render_color", unreal.Color(20, 120, 40, 255)); n[0] += 1
# clutter
box(8450, 8650, -3200, -3000, ZF, ZF + 120, "Desk", "Crate")
box(8450, 8600, -2980, -2830, ZF, ZF + 90, "Desk", "Crate")
box(8400, 8480, -1900, -1600, ZF, ZF + 220, "Locker", "Tool Cabinet")
box(10300, 10560, -3200, -3120, ZF, ZF + 180, "Metal", "Shelving")
# ladder stand-in on the north wall (the way back up is not wired yet)
box(8880, 8890, Y1 - 14, Y1 - 4, ZF, ZC, "Yellow", "Ladder Rail", collide=False)
box(8950, 8960, Y1 - 14, Y1 - 4, ZF, ZC, "Yellow", "Ladder Rail", collide=False)
z = ZF + 35
while z < ZC - 10:
    box(8880, 8960, Y1 - 13, Y1 - 5, z, z + 6, "Yellow", "Ladder Rung", collide=False); z += 35
# lights
for lx, ly in ((8900, -2000), (9700, -2800), (10300, -1900)):
    l = eas.spawn_actor_from_class(unreal.PointLight, unreal.Vector(lx, ly, ZC - 70), unreal.Rotator(0, 0, 0))
    l.set_actor_label("Sub-Basement Light"); l.set_folder_path(F)
    c = l.point_light_component
    c.set_editor_property("intensity", 4000.0); c.set_editor_property("attenuation_radius", 1400.0)
    c.set_editor_property("light_color", unreal.Color(230, 255, 235, 255)); n[0] += 1
# where Danny lands (under the spot in front of the portal)
p = eas.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(10300, -1852, ZF + 92), unreal.Rotator(0, 0, 180))
p.set_actor_label("Sub-Basement Landing"); p.set_folder_path(F); p.tags = ["SubBasement_Landing"]; n[0] += 1
print("removed:", len(old), " placed:", n[0], " floor z:", ZF, " ceiling z:", ZC)
print("save_map:", unreal.EditorLoadingAndSavingUtils.save_map(w, MAP))
