"""Money and shops: the four shop data assets, a money reward on every mission, shop counters in four maps and
money pickups in five. All names and lines are original. Loads each map in turn. Safe to run again (it replaces only
its own pieces: folder Economy in each map, and the DA_Shop_* assets' item lists)."""
import math, unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
tools = unreal.AssetToolsHelpers.get_asset_tools()
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
C = unreal.LinearColor
# ------------------------------------------------------------------ shops (data)
def item(iid, name, price, desc, effect, amount=0.0, colour=(0.9, 0.7, 0.2), limit=0, param="None", needs="None"):
    it = unreal.EcoShopItem()
    for k, v in (("item_id", iid), ("name", unreal.Text(name)), ("description", unreal.Text(desc)), ("price", price), ("effect", effect), ("amount", amount),
                 ("colour", C(colour[0], colour[1], colour[2], 1.0)), ("max_purchases", limit), ("param", param), ("required_flag", needs)):
        it.set_editor_property(k, v)
    return it
SHOPS = {
 "DA_Shop_NastyBurger": ("Nasty Burger", "Welcome to the Nasty Burger. It tastes better than it sounds. Usually.", [
    item("NB_Fries", "Small Fries", 8, "A paper cone of fries. Restores a little health.", "Health", 15, (0.95, 0.8, 0.3)),
    item("NB_Wrap", "Garden Wrap", 12, "From the new greener menu. Restores some health.", "Health", 25, (0.4, 0.8, 0.35)),
    item("NB_Burger", "Classic Burger", 15, "The one the place is named for. Restores a good chunk of health.", "Health", 35, (0.7, 0.4, 0.2)),
    item("NB_Meal", "Double Stack Meal", 28, "Two patties, fries and a shake. Restores most of your health.", "Health", 70, (0.85, 0.25, 0.2))]),
 "DA_Shop_HotDogCart": ("Park Hot Dogs", "Fresh off the cart! Mustard's free, napkins are extra. Kidding.", [
    item("HD_Lemonade", "Lemonade", 4, "Cold and sharp. Restores a sip of health.", "Health", 8, (1.0, 0.95, 0.4)),
    item("HD_Plain", "Plain Dog", 6, "Bun, sausage, done. Restores a little health.", "Health", 12, (0.8, 0.5, 0.3)),
    item("HD_Chili", "Chili Dog", 10, "Messy and worth it. Restores some health.", "Health", 22, (0.8, 0.25, 0.15))]),
 "DA_Shop_BeachShack": ("Sandy's Snack Shack", "Sun's out, shutters are up. What'll it be?", [
    item("BS_Lolly", "Ice Lolly", 5, "Melts fast, so eat faster. Restores a little health.", "Health", 10, (0.4, 0.8, 1.0)),
    item("BS_Coconut", "Coconut Water", 7, "Straight from the shell. Restores some health.", "Health", 15, (0.9, 0.9, 0.8)),
    item("BS_FishBites", "Fish Bites", 12, "Crispy, with a wedge of lemon. Restores a good bit of health.", "Health", 28, (0.95, 0.75, 0.4)),
    item("BS_BeachShirt", "Beach Shirt", 60, "A loud holiday shirt. Put it on at the wardrobe in your bedroom.", "StoryFlag", 0, (1.0, 0.45, 0.2), limit=1, param="Outfit_BeachShirt")]),
 "DA_Shop_Workbench": ("Fenton Works Workbench", "Spare parts, a soldering iron and nobody watching. Time to tinker with the thermos.", [
    item("WB_Funnel", "Wider Funnel", 120, "The thermos pulls ghosts in from 5 metres further away.", "ThermosReach", 500, (0.5, 0.9, 0.6), limit=2),
    item("WB_Seal", "Stronger Seal", 180, "Named ghosts can be captured a little sooner (5% more health left).", "CaptureThreshold", 0.05, (0.5, 0.75, 1.0), limit=2),
    item("WB_Lining", "Padded Lining", 150, "Stitched into the jumpsuit. Every hit hurts 10% less.", "Armour", 0.10, (0.85, 0.85, 0.9), limit=2)]),
}
for name, (title, greeting, items) in SHOPS.items():
    path = "/Game/Economy/Shops/" + name
    da = eal.load_asset(path) if eal.does_asset_exist(path) else tools.create_asset(name, "/Game/Economy/Shops", unreal.EcoShopData, unreal.DataAssetFactory())
    if not da: raise RuntimeError("could not make " + path)
    da.set_editor_property("shop_name", unreal.Text(title)); da.set_editor_property("greeting", unreal.Text(greeting)); da.set_editor_property("items", items)
    print(name, "items:", len(da.get_editor_property("items")), "saved:", eal.save_asset(path, only_if_is_dirty=False))
SHOP = lambda n: eal.load_asset("/Game/Economy/Shops/" + n)
# ------------------------------------------------------------------ mission rewards
PAY = {"M1": 10, "M2": 15, "M3": 20, "M4": 25, "M5": 20, "M6": 15, "M7": 30, "M8": 60, "M9": 50, "M10": 70, "M11": 60, "M12": 80}
paid = {}
for p in eal.list_assets("/Game/Missions/Act1", recursive=False):
    m = eal.load_asset(p.split(".")[0])
    try: mid = str(m.get_editor_property("mission_id"))
    except Exception: continue
    if mid in PAY and m.get_editor_property("reward_money") != PAY[mid]:
        m.set_editor_property("reward_money", PAY[mid]); eal.save_asset(p.split(".")[0], only_if_is_dirty=False)
    if mid in PAY: paid[mid] = m.get_editor_property("reward_money")
print("mission rewards:", paid, "total", sum(paid.values()))
# ------------------------------------------------------------------ level pieces
F = "Economy"
total = {"coins": 0, "value": 0}
def clear():
    for a in list(eas.get_all_level_actors()):
        if str(a.get_folder_path()) == F or str(a.get_folder_path()).startswith(F + "/"): eas.destroy_actor(a)
def trace(w, a, b):
    h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(*a), unreal.Vector(*b), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)
    t = h.to_tuple() if h else None
    return (t[4], t[9]) if t and t[0] else (None, None)
def floor_at(w, x, y, z_from, z_to):
    p, a = trace(w, (x, y, z_from), (x, y, z_to)); return p.z if p else None
def is_free(w, x, y, z, reach=65.0):
    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        p, _ = trace(w, (x, y, z), (x + dx * reach, y + dy * reach, z))
        if p: return False
    return True
def coin(w, tag, x, y, z_from, z_to, amount, lift=75.0, tries=((0, 0), (160, 0), (-160, 0), (0, 160), (0, -160), (220, 220), (-220, -220))):
    for dx, dy in tries:
        fz = floor_at(w, x + dx, y + dy, z_from, z_to)
        if fz is None or not is_free(w, x + dx, y + dy, fz + lift): continue
        a = eas.spawn_actor_from_class(unreal.DPMoneyPickup, unreal.Vector(x + dx, y + dy, fz + lift), unreal.Rotator(0, 0, 0))
        a.set_actor_label("Money - " + tag); a.set_folder_path(F + "/Money"); a.set_editor_property("pickup_id", "Money_%s_%s" % (w.get_name(), tag.replace(" ", ""))); a.set_editor_property("amount", amount)
        total["coins"] += 1; total["value"] += amount; return a
    print("   no clear spot for coin:", tag); return None
def counter(label, shop, loc, prompt, radius=260.0):
    a = eas.spawn_actor_from_class(unreal.DPShopCounter, unreal.Vector(*loc), unreal.Rotator(0, 0, 0)); a.set_actor_label(label); a.set_folder_path(F)
    a.set_editor_property("shop", SHOP(shop)); i = a.get_editor_property("interactable"); i.set_editor_property("prompt_text", unreal.Text(prompt)); i.set_editor_property("interact_radius", radius); return a
def box(label, c, s, mat):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*c), unreal.Rotator(0, 0, 0)); m = a.static_mesh_component
    m.set_static_mesh(eal.load_asset("/Engine/BasicShapes/Cube")); m.set_material(0, eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + mat))
    a.set_actor_scale3d(unreal.Vector(s[0] / 100.0, s[1] / 100.0, s[2] / 100.0)); a.set_actor_label(label); a.set_folder_path(F + "/Workbench"); return a
M = "/Game/ThirdPerson/Maps/"
# ---- Nasty Burger
les.load_level(M + "NastyBurger/NastyBurger"); w = ues.get_editor_world(); clear(); FZ = -174.0
counter("Shop - Nasty Burger counter", "DA_Shop_NastyBurger", (1290, 1400, FZ + 100), "Order food")
for tag, x, y, amt in (("storeroom", 2650, -1800, 10), ("restroom", -420, -1950, 5), ("corner booth", 1000, 2130, 5)): coin(w, tag, x, y, FZ + 200, FZ - 60, amt)
print("NastyBurger saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, M + "NastyBurger/NastyBurger"))
# ---- Beach
les.load_level(M + "Beach/Beach"); w = ues.get_editor_world(); clear()
counter("Shop - Snack shack", "DA_Shop_BeachShack", (-4500, -3470, 100), "Order a snack", 240.0)
for tag, x, y, zf, amt in (("pier end", 5000, 4400, 400, 20), ("tide pool", -6300, 3100, 300, 10), ("sandcastle", 1000, 2100, 300, 5), ("lifeguard deck", 1500, 1260, 480, 15), ("volleyball court", -1450, 300, 300, 5), ("behind the huts", -2250, -3230, 300, 10)):
    coin(w, tag, x, y, zf, -120, amt)
print("Beach saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, M + "Beach/Beach"))
# ---- Casper High
les.load_level(M + "CasperHigh/Casper_High"); w = ues.get_editor_world(); clear(); FZ = -174.45
spots = [("gym corner", 2000, 800, 10), ("gym far corner", 4400, 3800, 10), ("bleachers", 5200, 2300, 15), ("football field", 8200, 1000, 10), ("front walk", 1160, -4870, 5)]
halls = [a for a in eas.get_all_level_actors() if isinstance(a, unreal.DPCitizenPath) and str(a.get_folder_path()) == "School/Students"]
for i, a in enumerate(halls[:3]):
    sp = a.get_editor_property("spline"); p = sp.get_location_at_distance_along_spline(sp.get_spline_length() * 0.5, unreal.SplineCoordinateSpace.WORLD); spots.append(("hallway %d" % (i + 1), p.x, p.y, 5))
for tag, x, y, amt in spots: coin(w, tag, x, y, FZ + 700, FZ - 80, amt)
print("Casper_High saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, M + "CasperHigh/Casper_High"))
# ---- Fenton Works
les.load_level(M + "FentonWorks/FentonWorks"); w = ues.get_editor_world(); clear()
bench = None
for dx, dy in ((0, 320), (320, 0), (-320, 0), (0, -320), (300, 300), (-300, 300), (450, 0), (-450, 0)):
    x, y = 9902 + dx, -3376 + dy; fz = floor_at(w, x, y, -150, -420)
    if fz is not None and abs(fz + 317) < 40 and is_free(w, x, y, fz + 60, 110.0): bench = (x, y, fz); break
if bench:
    x, y, fz = bench
    box("Workbench Top", (x, y, fz + 88), (180, 70, 8), "Desk"); box("Workbench Body", (x, y, fz + 42), (170, 60, 84), "Metal"); box("Workbench Tool Board", (x, y - 32, fz + 150), (170, 6, 100), "Chalkboard")
    box("Workbench Parts Tin", (x - 50, y, fz + 100), (30, 22, 16), "Green"); box("Workbench Parts Tin 2", (x + 40, y + 10, fz + 98), (24, 24, 12), "Yellow")
    counter("Shop - Fenton Works workbench", "DA_Shop_Workbench", (x, y + 70, fz + 100), "Use the workbench", 230.0)
    print("workbench at (%d, %d, %d)" % (x, y, fz))
else: print("   no clear spot for the workbench near the thermos shelf")
for tag, x, y, zf, zt, amt in (("Danny's room", 8400, 1250, 560, 300, 10), ("Jazz's room", 8712, 420, 560, 300, 5), ("kitchen", 8500, 120, 150, -80, 5), ("front hall", 6750, -420, 150, -80, 5),
                               ("lab", 9900, -1500, -150, -400, 10), ("under the lab", 10300, -1900, -560, -900, 25)):
    coin(w, tag, x, y, zf, zt, amt)
print("FentonWorks saved:", unreal.EditorLoadingAndSavingUtils.save_map(w, M + "FentonWorks/FentonWorks"))
# ---- open world
les.load_level(M + "OpenWorld/OpenWorldMap"); w = ues.get_editor_world(); WP = unreal.WorldPartitionBlueprintLibrary
descs = list(WP.get_actor_descs())
WP.load_actors([d.guid for d in descs if (d.native_class and d.native_class.get_name() in ("LandscapeStreamingProxy", "Landscape", "DPBusStop", "DPShopCounter", "DPMoneyPickup")) or str(d.label).startswith(("Park", "Picnic", "Fountain", "Slide", "Sandbox", "Hot", "Shop -", "Money -", "BP_TeleportZone", "Playground"))])
clear()
acts = list(eas.get_all_level_actors())
cart = next((a for a in acts if "hot" in a.get_actor_label().lower() and "cart" in a.get_actor_label().lower() and isinstance(a, unreal.StaticMeshActor)), None) or next((a for a in acts if "hot" in a.get_actor_label().lower() and "dog" in a.get_actor_label().lower()), None)
if cart:
    o, e = cart.get_actor_bounds(False); counter("Shop - Park hot dog cart", "DA_Shop_HotDogCart", (o.x, o.y, o.z + 40), "Buy a hot dog", 280.0); print("hot dog cart found:", cart.get_actor_label(), "(%d, %d, %d)" % (o.x, o.y, o.z))
else: print("   hot dog cart not found: no park shop placed")
PX = -39500.0
town = [("slide roof", PX - 2000, -43150, 15), ("sandbox", PX - 2000, -42350, 5), ("fountain", PX + 2700, -41850, 5), ("picnic tables", PX + 2100, -43650, 5), ("park stage", PX - 600, -45200, 15), ("park gate", PX, -40300, 5)]
for a in acts:
    cn = a.get_class().get_name(); l = a.get_actor_location()
    if cn == "DPBusStop": town.append(("by the %s" % a.get_actor_label().lower(), l.x + 350, l.y + 350, 5))
    elif cn == "BP_TeleportZone_C": town.append(("near %s" % str(a.get_editor_property("LevelName")), l.x + 450, l.y + 300, 10))
for tag, x, y, amt in town: coin(w, tag, x, y, 3000 if tag == "slide roof" else 320, -600, amt)      # from low down, so coins do not land on tree tops
houses = sorted([d for d in descs if str(d.label).startswith("BP_GenericHouse")], key=lambda d: (d.bounds.min.x, d.bounds.min.y))
for i, d in enumerate(houses[::max(1, len(houses) // 6)][:6]):
    b = d.bounds; x, y = (b.min.x + b.max.x) / 2, (b.min.y + b.max.y) / 2
    a = eas.spawn_actor_from_class(unreal.DPMoneyPickup, unreal.Vector(x, y, b.max.z + 90), unreal.Rotator(0, 0, 0)); a.set_actor_label("Money - rooftop %d" % (i + 1)); a.set_folder_path(F + "/Money")
    a.set_editor_property("pickup_id", "Money_OpenWorldMap_Roof%d" % (i + 1)); a.set_editor_property("amount", 20); total["coins"] += 1; total["value"] += 20
print("open world saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
print("money pickups placed:", total["coins"], "worth", total["value"])
