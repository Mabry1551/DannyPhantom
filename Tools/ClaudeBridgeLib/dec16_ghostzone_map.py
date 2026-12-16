"""Rebuilds the Ghost Zone map round what was there: the arrival platform, the portal back to Fenton Works, the
player start and the checkpoint stay exactly where they are. Adds a black sky with green specks, floating rock
islands, green doors (twelve named ones lead to planned dimensions; the rest just drift), the aurora / cosmos
effects, soft green light, a safety net and invisible outer walls. The old blue sky is switched off, not deleted.
Everything this script makes is in the 'GhostZone' folders and is replaced on a re-run; nothing else is removed."""
import math, random, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = ues.get_editor_world()
if w.get_name() != "GhostZone":
    assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
    les.load_level("/Game/ThirdPerson/Maps/GhostZone/GhostZone"); w = ues.get_editor_world()
G = "/Game/GhostZone"; rnd = random.Random(1216)
def A(p): return eal.load_asset(p)
for a in list(eas.get_all_level_actors()):
    if str(a.get_folder_path()).startswith("GhostZone"): eas.destroy_actor(a)
mine = 0
def spawn(cls_or_asset, label, loc, rot=(0, 0, 0), scale=1.0, folder=""):
    global mine
    r = unreal.Rotator(roll=rot[2], pitch=rot[0], yaw=rot[1])
    a = eas.spawn_actor_from_class(cls_or_asset, unreal.Vector(*loc), r) if isinstance(cls_or_asset, (type, unreal.Class)) else eas.spawn_actor_from_object(cls_or_asset, unreal.Vector(*loc), r)
    a.set_actor_label(label); a.set_folder_path("GhostZone" + ("/" + folder if folder else ""))
    if scale != 1.0: a.set_actor_scale3d(unreal.Vector(scale, scale, scale) if not isinstance(scale, tuple) else unreal.Vector(*scale))
    mine += 1; return a
def mesh(name, label, loc, rot=(0, 0, 0), scale=1.0, mat="M_GZ_Rock", folder="", collide=True, shadow=True):
    a = spawn(unreal.StaticMeshActor, label, loc, rot, scale, folder); c = a.static_mesh_component
    c.set_static_mesh(A(G + "/Meshes/SM_GZ_" + name)); c.set_material(0, A(G + "/Materials/" + mat)); c.set_editor_property("cast_shadow", shadow)
    if not collide: c.set_collision_profile_name("NoCollision")
    return a
# ---------------------------------------------------------------- what was here already
old = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
if "SkyAtmosphere" in old:
    c = old["SkyAtmosphere"].get_component_by_class(unreal.SkyAtmosphereComponent); c.set_editor_property("visible", False); print("old blue sky switched off (still in the map)")
if "Cube" in old: old["Cube"].static_mesh_component.set_material(0, A(G + "/Materials/M_GZ_Pad")); print("arrival platform given the dark pad material")
start = old["PlayerStart"].get_actor_location() if "PlayerStart" in old else unreal.Vector(0, 0, 200)
# ---------------------------------------------------------------- sky, light, look
dome = mesh("Dome", "GZ Sky", (0, 0, 0), scale=5000.0, mat="M_GZ_Sky", folder="Sky", collide=False, shadow=False)
sl = spawn(unreal.SkyLight, "GZ Ambient Light", (0, 0, 600), folder="Sky"); c = sl.light_component
c.set_mobility(unreal.ComponentMobility.MOVABLE); c.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP); c.set_editor_property("cubemap", A("/Engine/EngineResources/GrayLightTextureCube"))
c.set_editor_property("intensity", 0.55); c.set_editor_property("light_color", unreal.Color(120, 255, 170, 255)); c.set_editor_property("lower_hemisphere_is_black", False)
dl = spawn(unreal.DirectionalLight, "GZ Glow From Above", (0, 0, 900), rot=(-55, 35, 0), folder="Sky"); c = dl.light_component
c.set_mobility(unreal.ComponentMobility.MOVABLE); c.set_editor_property("intensity", 3.0); c.set_editor_property("light_color", unreal.Color(150, 255, 190, 255))
pv = spawn(unreal.PostProcessVolume, "GZ Look (fixed exposure, bloom)", (0, 0, 0), folder="Sky"); pv.set_editor_property("unbound", True)
s = pv.get_editor_property("settings")
for k, v in (("override_auto_exposure_method", True), ("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL), ("override_auto_exposure_bias", True), ("auto_exposure_bias", 1.0),
             ("override_bloom_intensity", True), ("bloom_intensity", 1.1), ("override_vignette_intensity", True), ("vignette_intensity", 0.55)):
    s.set_editor_property(k, v)
pv.set_editor_property("settings", s)
# ---------------------------------------------------------------- islands
ISL = {}
def island(key, kind, loc, scale, yaw=0.0):
    ISL[key] = (loc, scale, {"A": 950, "B": 590, "C": 800, "D": 290}[kind] * scale)
    return mesh("Island_" + kind, "GZ Island - " + key, loc, (0, yaw, 0), scale, folder="Islands")
island("Arrival", "A", (0, -150, -100), 2.3, 20)
for key, kind, loc, sc, yaw in (
    ("Crossroads", "C", (1500, 6500, 300), 2.0, 70), ("West Shelf", "B", (-5200, 3800, -600), 1.8, 0), ("East Shelf", "B", (5600, 2200, 900), 2.0, 40),
    ("South-West Rock", "A", (-3000, -6200, 500), 1.5, 110), ("South-East Rock", "C", (4800, -5200, -900), 1.6, 15), ("Far Plateau", "A", (0, 15000, 1500), 2.6, 200),
    ("High West", "B", (-12000, 9000, 2500), 2.2, 80), ("Low East", "C", (12500, 8500, -1500), 2.2, 130), ("Deep West", "A", (-13000, -4000, -2000), 1.8, 10),
    ("High East", "B", (11000, -9000, 2200), 2.4, 300), ("Far South", "C", (-2000, -14000, -500), 1.5, 60)):
    island(key, kind, loc, sc, yaw)
hops = 0
for a_, b_ in (("Arrival", "Crossroads"), ("Arrival", "West Shelf"), ("Arrival", "East Shelf"), ("Arrival", "South-West Rock"), ("Arrival", "South-East Rock"), ("Crossroads", "Far Plateau"),
               ("West Shelf", "High West"), ("East Shelf", "Low East"), ("South-West Rock", "Deep West"), ("South-East Rock", "High East"), ("South-West Rock", "Far South")):
    (pa, sa, ra), (pb, sb, rb) = ISL[a_], ISL[b_]; d = math.dist(pa, pb); n = max(1, int((d - ra - rb) / 1700))
    for i in range(1, n + 1):
        t = (ra + (d - ra - rb) * i / (n + 1)) / d
        p = tuple(pa[k] + (pb[k] - pa[k]) * t + rnd.uniform(-250, 250) for k in range(3))
        hops += 1; mesh("Island_D", "GZ Stepping Rock %d" % hops, p, (0, rnd.uniform(0, 360), 0), rnd.uniform(0.9, 1.5), folder="Islands/Stepping")
# ---------------------------------------------------------------- doors
DOOR = unreal.EditorAssetLibrary.load_blueprint_class(G + "/BP_GZ_Door")
def door(label, loc, yaw, scale, tilt=(0, 0), folder="Doors"):
    return spawn(DOOR, label, loc, (tilt[0], yaw, tilt[1]), scale, folder)
REALMS = (("Skulker's Island", "East Shelf"), ("Walker's Prison", "West Shelf"), ("The Far Frozen", "High West"), ("Clockwork's Tower", "Far Plateau"),
          ("Pariah's Keep", "High East"), ("The Ghost Writer's Library", "Crossroads"), ("Pandora's Acropolis", "Low East"), ("Dora's Kingdom", "Deep West"),
          ("Poindexter's School", "South-West Rock"), ("The Box Ghost's Warehouse", "South-East Rock"), ("Carnivorous Canyon", "Far South"))
def realm_door(name, at, top_z, tag):
    yaw = math.degrees(math.atan2(-at[1], -at[0]))           # facing the arrival island
    d = door("GZ Door - " + name, (at[0], at[1], top_z), yaw, 2.2, folder="Doors/Dimensions"); d.tags = [unreal.Name("GZ_RealmDoor"), unreal.Name(tag)]
    t = spawn(unreal.TextRenderActor, "GZ Door Name - " + name, (at[0], at[1], top_z + 276 * 2.2 + 70), (0, yaw, 0), folder="Doors/Dimensions"); tr = t.text_render
    tr.set_text(name.upper()); tr.set_world_size(85.0); tr.set_text_render_color(unreal.Color(140, 255, 170, 255)); tr.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER)
for name, isl in REALMS:
    (p, sc, rad) = ISL[isl]; back = math.hypot(p[0], p[1]); ux, uy = p[0] / back, p[1] / back
    realm_door(name, (p[0] + ux * rad * 0.25, p[1] + uy * rad * 0.25), p[2] + 12 * sc, "GZ_Realm_" + "".join(ch for ch in name if ch.isalnum()))
# Vlad's portal door floats on its own rock beside the Keep (in the show his portal comes out near Pariah's Keep)
vp = (ISL["High East"][0][0] + 2600, ISL["High East"][0][1] + 900, ISL["High East"][0][2] + 500)
mesh("Island_D", "GZ Island - Vlad's Portal Rock", vp, (0, 0, 0), 1.6, folder="Islands"); realm_door("Vlad's Portal", (vp[0], vp[1]), vp[2] + 12, "GZ_Realm_VladsPortal")
n_plain = 0; placed = []
while n_plain < 36:
    r = rnd.uniform(2600, 21000); th = rnd.uniform(0, 2 * math.pi); z = rnd.uniform(-4500, 6500) * (r / 21000) ** 0.5
    p = (r * math.cos(th), r * math.sin(th), z)
    if any(math.dist(p, q[0]) < q[2] + 700 for q in ISL.values()) or any(math.dist(p, q) < 1500 for q in placed): continue
    placed.append(p); n_plain += 1
    door("GZ Drifting Door %02d" % n_plain, p, rnd.uniform(0, 360), rnd.uniform(1.0, 1.7), (rnd.uniform(-14, 14), rnd.uniform(-24, 24)), "Doors/Drifting")
# ---------------------------------------------------------------- loose rocks
n_rocks = 0
while n_rocks < 150:
    r = rnd.uniform(1500, 23000); th = rnd.uniform(0, 2 * math.pi); p = (r * math.cos(th), r * math.sin(th), rnd.uniform(-6000, 7000) * (r / 23000) ** 0.4)
    if any(math.dist(p, q[0]) < q[2] + 400 for q in ISL.values()) or any(math.dist(p, q) < 500 for q in placed): continue
    n_rocks += 1; s_ = rnd.choice((1.0, 1.4, 2.0, 2.0, 3.0, 4.5, 7.0))
    mesh("Rock_" + rnd.choice("ABC"), "GZ Rock %03d" % n_rocks, p, (rnd.uniform(0, 360), rnd.uniform(0, 360), rnd.uniform(0, 360)), (s_ * rnd.uniform(0.8, 1.3), s_ * rnd.uniform(0.8, 1.3), s_ * rnd.uniform(0.8, 1.3)), folder="Rocks")
# ---------------------------------------------------------------- effects
def fx(name, label, loc, yaw=0.0, scale=1.0):
    return spawn(A(G + "/FX/" + name), label, loc, (0, yaw, 0), scale, "Effects")
cf = spawn(unreal.DPCameraFollowFX, "GZ Specks (follow the camera)", (start.x, start.y, start.z), folder="Effects"); cf.niagara_component.set_asset(A(G + "/FX/NS_GZ_Specks"))
for i, (loc, yaw) in enumerate((((0, 24000, 9000), 0), ((-25000, 5000, 8000), 90), ((23000, -6000, 10500), 90), ((3000, -25000, 7500), 0), ((-14000, 20000, 12000), -40)), 1): fx("NS_GZ_Aurora", "GZ Aurora %d" % i, loc, yaw)
for i, loc in enumerate(((-9000, 27000, -3000), (26000, 12000, 6000), (-20000, -19000, 4000)), 1): fx("NS_GZ_Nebula", "GZ Nebula %d" % i, loc)
for i, loc in enumerate(((15000, 26000, -6000), (-28000, -3000, -5000), (16000, -24000, -2000)), 1): fx("NS_GZ_NebulaViolet", "GZ Violet Nebula %d" % i, loc)
for i, loc in enumerate(((-30000, 27000, 13000), (35000, 14000, -9000), (7000, -37000, 16000)), 1): fx("NS_GZ_Vortex", "GZ Vortex %d" % i, loc)
for i, (loc, yaw) in enumerate((((-2500, 3000, 900), 20), ((4000, 9000, -300), 200), ((-8000, -2000, 1500), -60), ((7500, -3500, 600), 110), ((-1000, 11000, 2600), -150)), 1): fx("NS_GZ_Stream", "GZ Dust Stream %d" % i, loc, yaw)
# ---------------------------------------------------------------- safety: a net far below, and walls far out
fb = spawn(unreal.TargetPoint, "GZ Fallback (arrival platform)", (start.x, start.y, start.z - 60), folder="Safety"); fb.tags = [unreal.Name("GZ_Start")]
net = spawn(unreal.DPSafetyNet, "GZ Safety Net (far below)", (0, 0, -14000), folder="Safety")
net.get_editor_property("net").set_box_extent(unreal.Vector(48000, 48000, 400)); net.set_editor_property("fallback_tag", "GZ_Start")
R, Tk = 40000.0, 1000.0
walls = spawn(unreal.DPCollisionBoxes, "GZ Outer Walls (invisible)", (0, 0, 0), folder="Safety")
walls.set_editor_property("boxes", [unreal.Box(unreal.Vector(*lo), unreal.Vector(*hi)) for lo, hi in (
    ((-R - Tk, -R, -R), (-R, R, R)), ((R, -R, -R), (R + Tk, R, R)), ((-R, -R - Tk, -R), (R, -R, R)), ((-R, R, -R), (R, R + Tk, R)), ((-R, -R, R), (R, R, R + Tk)), ((-R, -R, -R - Tk), (R, R, -R)))])
print("made: %d things (%d islands and stepping rocks, %d named doors, %d drifting doors, %d rocks)" % (mine, len(ISL) + 1 + hops, len(REALMS) + 1, n_plain, n_rocks))
print("saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
