"""Outfits, first set. Makes colourable COPIES of the two body materials (the originals are not touched), colour
variants as material instances, one outfit data asset per outfit under /Game/Outfits, and a wardrobe in Danny's
bedroom in Fenton Works. Safe to run again (existing assets are updated, the wardrobe is reused)."""
import unreal
eal = unreal.EditorAssetLibrary; mel = unreal.MaterialEditingLibrary; MP = unreal.MaterialProperty
tools = unreal.AssetToolsHelpers.get_asset_tools()
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
ROOT = "/Game/Outfits"; MATS = ROOT + "/Materials"
HUMAN_SRC = "/Game/Characters/danny/DannyFenton/Materials/Body_001"
GHOST_INST = "/Game/Powers/Invisible/Invisible/Materials/InvisTopDown/M_PhantomInvisibleTopDownMAT_Inst"
GHOST_SRC = "/Game/Powers/Invisible/Invisible/Materials/InvisTopDown/M_PhantomInvisibleTopDownMAT"

CODE = """float3 c = Base;
float mx = max(c.r, max(c.g, c.b));
float mn = min(c.r, min(c.g, c.b));
float d = mx - mn;
float h = 0.0;
if (d > 0.0001)
{
    if (mx == c.r) { h = (c.g - c.b) / d; }
    else if (mx == c.g) { h = (c.b - c.r) / d + 2.0; }
    else { h = (c.r - c.g) / d + 4.0; }
    h = frac(h / 6.0 + 1.0);
}
float s = mx > 0.0001 ? d / mx : 0.0;
float coloured = saturate((s - 0.3) * 5.0);
float da = abs(h - HueA); da = min(da, 1.0 - da);
float wa = saturate(1.0 - da / max(WidthA, 0.001)) * coloured * StrA;
float db = abs(h - HueB); db = min(db, 1.0 - db);
float wb = saturate(1.0 - db / max(WidthB, 0.001)) * coloured * StrB;
float grey = saturate(1.0 - s * 4.0);
float wd = saturate((DarkMax - mx) / max(DarkMax, 0.001) * 3.0) * grey * StrDark;
float wl = saturate((mx - LightMin) / max(1.0 - LightMin, 0.001) * 3.0) * grey * StrLight;
float3 o = c;
o = lerp(o, ColA * mx, wa);
o = lerp(o, ColB * mx, wb);
o = lerp(o, DarkCol * (0.35 + mx * 2.0), wd);
o = lerp(o, LightCol * mx, wl);
return o;"""
SCALARS = [("HueA", 0.6), ("WidthA", 0.1), ("StrA", 0.0), ("HueB", 0.0), ("WidthB", 0.04), ("StrB", 0.0), ("DarkMax", 0.25), ("StrDark", 0.0), ("LightMin", 0.6), ("StrLight", 0.0)]
VECTORS = ["ColA", "ColB", "DarkCol", "LightCol"]
ORDER = ["Base", "HueA", "WidthA", "StrA", "ColA", "HueB", "WidthB", "StrB", "ColB", "DarkCol", "DarkMax", "StrDark", "LightCol", "LightMin", "StrLight"]

def recolour_copy(src, name):
    """A copy of a body material whose colours can be shifted by settings. With every strength at 0 it looks the same."""
    dst = MATS + "/" + name
    if eal.does_asset_exist(dst): return eal.load_asset(dst)
    m = eal.duplicate_asset(src, dst)
    node = mel.get_material_property_input_node(m, MP.MP_BASE_COLOR); out = mel.get_material_property_input_node_output_name(m, MP.MP_BASE_COLOR)
    cu = mel.create_material_expression(m, unreal.MaterialExpressionCustom, -500, -700)
    cu.set_editor_property("code", CODE); cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3); cu.set_editor_property("description", "Recolour")
    ins = []
    for n in ORDER:
        ci = unreal.CustomInput(); ci.set_editor_property("input_name", n); ins.append(ci)
    cu.set_editor_property("inputs", ins)
    ok = [mel.connect_material_expressions(node, out, cu, "Base")]
    y = -1400
    for n, v in SCALARS:
        p = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -900, y); p.set_editor_property("parameter_name", n); p.set_editor_property("default_value", v); p.set_editor_property("group", "Recolour")
        ok.append(mel.connect_material_expressions(p, "", cu, n)); y += 90
    for n in VECTORS:
        p = mel.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -900, y); p.set_editor_property("parameter_name", n); p.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1)); p.set_editor_property("group", "Recolour")
        ok.append(mel.connect_material_expressions(p, "", cu, n)); y += 200
    ok.append(mel.connect_material_property(cu, "", MP.MP_BASE_COLOR))
    mel.recompile_material(m)
    print(name, "made from", src.split("/")[-1], "| base colour was fed by", node.get_class().get_name(), "| all wired:", all(ok), "| saved:", eal.save_asset(dst, only_if_is_dirty=False))
    return m

human_mat = recolour_copy(HUMAN_SRC, "M_Body_Human_Recolour")
ghost_mat = recolour_copy(GHOST_SRC, "M_Body_Ghost_Recolour")
ginst = eal.load_asset(GHOST_INST)

def variant(name, parent, scalars=(), colours=(), like=None):
    path = MATS + "/" + name
    mi = eal.load_asset(path) if eal.does_asset_exist(path) else tools.create_asset(name, MATS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    if like:                                    # keep the settings the game's own instance uses (the invisibility fade)
        for p in mel.get_scalar_parameter_names(like): mel.set_material_instance_scalar_parameter_value(mi, p, mel.get_material_instance_scalar_parameter_value(like, p))
        for p in mel.get_vector_parameter_names(like): mel.set_material_instance_vector_parameter_value(mi, p, mel.get_material_instance_vector_parameter_value(like, p))
    for k, v in scalars: mel.set_material_instance_scalar_parameter_value(mi, k, v)
    for k, v in colours: mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(v[0], v[1], v[2], 1.0))
    mel.update_material_instance(mi); eal.save_asset(path, only_if_is_dirty=False)
    return mi

def outfit(name, title, desc, form, swatch, order, material=None, default=False, unlock=unreal.FitUnlock.FREE, flag="None", hint="", note=""):
    path = ROOT + "/" + name
    if eal.does_asset_exist(path): a = eal.load_asset(path)
    else:
        f = unreal.DataAssetFactory(); f.set_editor_property("data_asset_class", unreal.FitOutfitData); a = tools.create_asset(name, ROOT, unreal.FitOutfitData, f)
    slots = []
    if material:
        s = unreal.FitMaterialSlot(); s.set_editor_property("slot_index", 0); s.set_editor_property("material", material); slots.append(s)
    for k, v in (("display_name", unreal.Text(title)), ("description", unreal.Text(desc)), ("form", form), ("swatch", unreal.LinearColor(swatch[0], swatch[1], swatch[2], 1.0)), ("sort_order", order), ("is_default", default),
                 ("materials", slots), ("unlock", unlock), ("unlock_flag", flag), ("unlock_hint", unreal.Text(hint)), ("stat_note", unreal.Text(note))):
        a.set_editor_property(k, v)
    eal.save_asset(path, only_if_is_dirty=False)
    return a

U = unreal.FitUnlock
# ---- Danny (human form). Rule A catches the blue of the jeans, the light rule catches the white of the shirt. ----
outfit("OF_Human_Default", "Everyday Clothes", "What Danny wears every day.", "Human", (0.9, 0.9, 0.9), 0, eal.load_asset(HUMAN_SRC), default=True)
outfit("OF_Human_GreenJeans", "Green Jeans", "The same shirt with green jeans.", "Human", (0.2, 0.6, 0.25), 10,
       variant("MI_Human_GreenJeans", human_mat, [("HueA", 0.6), ("WidthA", 0.12), ("StrA", 1.0)], [("ColA", (0.16, 0.6, 0.22))]))
outfit("OF_Human_GreyDay", "Grey Day", "A grey shirt and dark jeans for a quiet day.", "Human", (0.5, 0.52, 0.56), 20,
       variant("MI_Human_GreyDay", human_mat, [("HueA", 0.6), ("WidthA", 0.12), ("StrA", 1.0), ("LightMin", 0.55), ("StrLight", 0.9)], [("ColA", (0.22, 0.22, 0.26)), ("LightCol", (0.55, 0.58, 0.63))]))
outfit("OF_Human_BeachShirt", "Beach Shirt", "A loud holiday shirt in sunset orange.", "Human", (1.0, 0.5, 0.2), 30,
       variant("MI_Human_BeachShirt", human_mat, [("LightMin", 0.55), ("StrLight", 1.0)], [("LightCol", (1.0, 0.56, 0.22))]),
       unlock=U.BOUGHT, flag="Outfit_BeachShirt", hint="Sold at the beach snack shack")
outfit("OF_Human_Collector", "Collector's Colours", "Purple and black, for someone who checks every rooftop.", "Human", (0.6, 0.4, 0.9), 40,
       variant("MI_Human_Collector", human_mat, [("HueA", 0.6), ("WidthA", 0.12), ("StrA", 1.0), ("LightMin", 0.55), ("StrLight", 1.0)], [("ColA", (0.07, 0.07, 0.09)), ("LightCol", (0.68, 0.5, 0.95))]),
       unlock=U.FLAG, flag="Tokens:3", hint="Find 3 hidden tokens")
# ---- Phantom (ghost form). The dark rule catches the black of the suit, the light rule the white trim. ----
outfit("OF_Ghost_Default", "Classic Suit", "The suit from the accident.", "Ghost", (0.1, 0.1, 0.1), 0, ginst, default=True)
outfit("OF_Ghost_NightSuit", "Night Suit", "Deep blue, for flying after dark.", "Ghost", (0.08, 0.15, 0.5), 10,
       variant("MI_Ghost_NightSuit", ghost_mat, [("DarkMax", 0.3), ("StrDark", 1.0)], [("DarkCol", (0.05, 0.11, 0.4))], like=ginst))
outfit("OF_Ghost_StormGrey", "Storm Grey", "A grey suit that fades into bad weather.", "Ghost", (0.4, 0.42, 0.46), 20,
       variant("MI_Ghost_StormGrey", ghost_mat, [("DarkMax", 0.3), ("StrDark", 1.0)], [("DarkCol", (0.26, 0.28, 0.32))], like=ginst))
outfit("OF_Ghost_VioletSuit", "Violet Suit", "A violet suit, earned by stopping a concert.", "Ghost", (0.45, 0.15, 0.6), 30,
       variant("MI_Ghost_VioletSuit", ghost_mat, [("DarkMax", 0.3), ("StrDark", 1.0)], [("DarkCol", (0.32, 0.09, 0.45))], like=ginst),
       unlock=U.FLAG, flag="Mission:M8", hint="Finish Concert in the Park")
outfit("OF_Ghost_FrostTrim", "Frost Trim", "The classic suit with ice-blue trim.", "Ghost", (0.6, 0.85, 1.0), 40,
       variant("MI_Ghost_FrostTrim", ghost_mat, [("LightMin", 0.6), ("StrLight", 1.0)], [("LightCol", (0.6, 0.86, 1.0))], like=ginst),
       unlock=U.FLAG, flag="Tokens:5", hint="Find 5 hidden tokens")
print("outfits:", sorted(a.split("/")[-1].split(".")[0] for a in eal.list_assets(ROOT, recursive=False)))

# ---- the wardrobe in Danny's bedroom ----
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), "unsaved map"
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if w.get_name() != "FentonWorks": les.load_level("/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"); w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
BED = unreal.Vector(8062.0, 1388.0, 359.0 + 120.0)
def trace(a, b, ignore=()):
    h = unreal.SystemLibrary.line_trace_single(w, a, b, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, list(ignore), unreal.DrawDebugTrace.NONE, True)
    return h.to_tuple() if h else None
old = acts.get("Danny's Wardrobe")
ig = [old] if old else []
down = trace(BED, unreal.Vector(BED.x, BED.y, BED.z - 400), ig); floor = down[4].z if down else 359.0
best = None
for dx, dy, yaw in ((1, 0, 180.0), (-1, 0, 0.0), (0, 1, -90.0), (0, -1, 90.0)):
    for side in (0.0, 260.0, -260.0, 420.0, -420.0, 600.0, -600.0):
        start = unreal.Vector(BED.x + (-dy) * side, BED.y + dx * side, floor + 110.0)        # slide along the wall
        h = trace(start, unreal.Vector(start.x + dx * 1600.0, start.y + dy * 1600.0, start.z), ig)
        if not h: continue
        dist = h[3]
        if dist < 120.0 or (dist < 300.0 and side == 0.0): continue          # not through the bed itself
        spot = unreal.Vector(h[4].x - dx * 38.0, h[4].y - dy * 38.0, floor)
        hits = unreal.SystemLibrary.box_overlap_actors(w, unreal.Vector(spot.x, spot.y, floor + 110.0), unreal.Vector(34.0 if dx else 66.0, 66.0 if dx else 34.0, 95.0), [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY2], None, ig) or []
        crowd = [a.get_actor_label() for a in hits if a and a.get_actor_label() != h[9].get_actor_label()] if h[9] else [a.get_actor_label() for a in hits]
        near_start = any(isinstance(x, unreal.PlayerStart) and ((x.get_actor_location().x - spot.x) ** 2 + (x.get_actor_location().y - spot.y) ** 2) ** 0.5 < 220.0 for x in eas.get_all_level_actors())
        score = len(crowd) * 1000 + (5000 if near_start else 0) + abs(side) + dist
        if best is None or score < best[0]: best = (score, spot, yaw, dist, crowd, h[9].get_actor_label() if h[9] else "?")
if best:
    _, spot, yaw, dist, crowd, wall = best
    a = old or eas.spawn_actor_from_class(unreal.DPWardrobe, spot, unreal.Rotator(0, 0, yaw))
    a.set_actor_label("Danny's Wardrobe"); a.set_actor_location(spot, False, False); a.set_actor_rotation(unreal.Rotator(0, 0, yaw), False); a.set_folder_path("Outfits")
    a.get_editor_property("cabinet").set_material(0, eal.load_asset("/Game/Materials/Placeholder/MI_PH_Desk"))
    print("wardrobe at (%d, %d, %d) facing %d, against %s, %d cm from the bed; touching: %s" % (spot.x, spot.y, spot.z, yaw, wall, dist, crowd))
    print("save_map:", unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/ThirdPerson/Maps/FentonWorks/FentonWorks"))
else: print("NO SPOT FOUND for the wardrobe")
