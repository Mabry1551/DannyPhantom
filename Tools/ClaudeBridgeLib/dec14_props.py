"""Dec 14: reusable prop Blueprints, each put together from separately made parts (SourceAssets/Props/make_props.py
writes the part meshes). /Game/Props/<Prop>/BP_<Prop>. Each part is its own component, so a part's material can be
changed per copy in the Details panel (for example a car's paint). Safe to run again."""
import unreal, importlib
import prop_bp; importlib.reload(prop_bp)
mi = prop_bp.mi; P = "/Game/Props/Materials/"

def materials():
    mi("MI_Prop_CarPaint", (0.08, 0.22, 0.55), 0.3, 0.3); mi("MI_Prop_CarPaintRed", (0.55, 0.05, 0.04), 0.3, 0.3)
    mi("MI_Prop_Rubber", (0.02, 0.02, 0.02), 0.9); mi("MI_Prop_Chrome", (0.8, 0.8, 0.82), 0.15, 1.0)
    mi("MI_Prop_DarkGlass", (0.04, 0.06, 0.08), 0.05, 0.3); mi("MI_Prop_HeadLight", (1.0, 0.95, 0.8), 0.2)
    mi("MI_Prop_TailLight", (0.7, 0.02, 0.02), 0.2); mi("MI_Prop_BlackPlastic", (0.03, 0.03, 0.035), 0.4)
    mi("MI_Prop_Screen", (0.01, 0.015, 0.02), 0.05, 0.5); mi("MI_Prop_Fabric", (0.33, 0.12, 0.09), 0.95)
    mi("MI_Prop_Cushion", (0.42, 0.16, 0.12), 0.95); mi("MI_Prop_Wood", (0.33, 0.19, 0.09), 0.7)
    mi("MI_Prop_Appliance", (0.85, 0.85, 0.83), 0.3); mi("MI_Prop_LampMetal", (0.12, 0.13, 0.14), 0.5, 0.8)
    mi("MI_Prop_LampGlass", (1.0, 0.92, 0.7), 0.2); mi("MI_Prop_Linen", (0.85, 0.85, 0.9), 0.9)
    mi("MI_Prop_Blanket", (0.15, 0.3, 0.55), 0.9); mi("MI_Prop_Beige", (0.75, 0.7, 0.6), 0.5)

def part(name, mesh, mat, loc=(0, 0, 0), rot=(0, 0, 0), scale=(1, 1, 1), **kw):
    d = dict(name=name, mesh=mesh, mat=P + mat, loc=loc, rot=rot, scale=scale); d.update(kw); return d

def car():
    m = prop_bp.import_parts("Car", ["SM_Car_Body", "SM_Car_Cabin", "SM_Car_Roof", "SM_Car_Tire", "SM_Car_Rim", "SM_Car_Light", "SM_Car_Bumper"])
    parts = [part("Body", m["SM_Car_Body"], "MI_Prop_CarPaint"), part("Windows", m["SM_Car_Cabin"], "MI_Prop_DarkGlass"),
             part("Roof", m["SM_Car_Roof"], "MI_Prop_CarPaint")]
    for nm, x, y in (("FL", 140, 1), ("FR", 140, -1), ("RL", -140, 1), ("RR", -140, -1)):
        parts.append(part("Tire_" + nm, m["SM_Car_Tire"], "MI_Prop_Rubber", (x, 86 * y, 34)))
        parts.append(part("Rim_" + nm, m["SM_Car_Rim"], "MI_Prop_Chrome", (x, 88 * y, 34), collision=False))
    for nm, y in (("L", 1), ("R", -1)):
        parts.append(part("HeadLight_" + nm, m["SM_Car_Light"], "MI_Prop_HeadLight", (222, 58 * y, 76), collision=False))
        parts.append(part("TailLight_" + nm, m["SM_Car_Light"], "MI_Prop_TailLight", (-222, 60 * y, 80), collision=False))
    parts += [part("Bumper_Front", m["SM_Car_Bumper"], "MI_Prop_Chrome", (228, 0, 46)), part("Bumper_Rear", m["SM_Car_Bumper"], "MI_Prop_Chrome", (-228, 0, 46))]
    return prop_bp.make_bp("/Game/Props/Car/BP_Car", parts)

def tv():
    m = prop_bp.import_parts("TV", ["SM_TV_Frame", "SM_TV_Screen", "SM_TV_Stand"]); up = 24.5
    return prop_bp.make_bp("/Game/Props/TV/BP_TV", [part("Frame", m["SM_TV_Frame"], "MI_Prop_BlackPlastic", (0, 0, up)),
        part("Screen", m["SM_TV_Screen"], "MI_Prop_Screen", (0, 0, up), collision=False), part("Stand", m["SM_TV_Stand"], "MI_Prop_BlackPlastic", (0, 0, up))])

def sofa():
    m = prop_bp.import_parts("Sofa", ["SM_Sofa_Base", "SM_Sofa_Back", "SM_Sofa_Arm", "SM_Sofa_Cushion", "SM_Sofa_Leg"])
    parts = [part("Base", m["SM_Sofa_Base"], "MI_Prop_Fabric"), part("Back", m["SM_Sofa_Back"], "MI_Prop_Fabric"),
             part("Arm_L", m["SM_Sofa_Arm"], "MI_Prop_Fabric", (0, 100, 0)), part("Arm_R", m["SM_Sofa_Arm"], "MI_Prop_Fabric", (0, -100, 0))]
    for i, y in enumerate((-60, 0, 60)): parts.append(part("Cushion_%d" % (i + 1), m["SM_Sofa_Cushion"], "MI_Prop_Cushion", (6, y, 54), scale=(1, 0.98, 1), collision=False))
    for nm, x, y in (("FL", 36, 92), ("FR", 36, -92), ("BL", -36, 92), ("BR", -36, -92)): parts.append(part("Leg_" + nm, m["SM_Sofa_Leg"], "MI_Prop_Wood", (x, y, 0), collision=False))
    return prop_bp.make_bp("/Game/Props/Sofa/BP_Sofa", parts)

def fridge():
    m = prop_bp.import_parts("Fridge", ["SM_Fridge_Body", "SM_Fridge_DoorTop", "SM_Fridge_DoorBottom", "SM_Fridge_Handle"])
    return prop_bp.make_bp("/Game/Props/Fridge/BP_Fridge", [part("Body", m["SM_Fridge_Body"], "MI_Prop_Appliance"),
        part("Door_Top", m["SM_Fridge_DoorTop"], "MI_Prop_Appliance", (37, 0, 146)), part("Door_Bottom", m["SM_Fridge_DoorBottom"], "MI_Prop_Appliance", (37, 0, 57)),
        part("Handle_Top", m["SM_Fridge_Handle"], "MI_Prop_Chrome", (41, -30, 140), collision=False), part("Handle_Bottom", m["SM_Fridge_Handle"], "MI_Prop_Chrome", (41, -30, 88), collision=False)])

def street_lamp():
    m = prop_bp.import_parts("StreetLamp", ["SM_Lamp_Pole", "SM_Lamp_Arm", "SM_Lamp_Head"])
    return prop_bp.make_bp("/Game/Props/StreetLamp/BP_StreetLamp", [part("Pole", m["SM_Lamp_Pole"], "MI_Prop_LampMetal"),
        part("Arm", m["SM_Lamp_Arm"], "MI_Prop_LampMetal", collision=False), part("Head", m["SM_Lamp_Head"], "MI_Prop_LampMetal", (112, 0, 450), collision=False),
        part("Bulb", m["SM_Lamp_Head"], "MI_Prop_LampGlass", (112, 0, 444), scale=(0.85, 0.85, 0.5), collision=False)])

def computer():
    m = prop_bp.import_parts("Computer", ["SM_PC_Monitor", "SM_PC_Screen", "SM_PC_Stand", "SM_PC_Keyboard", "SM_PC_Tower"])
    return prop_bp.make_bp("/Game/Props/Computer/BP_Computer", [part("Monitor", m["SM_PC_Monitor"], "MI_Prop_Beige"),
        part("Screen", m["SM_PC_Screen"], "MI_Prop_Screen", collision=False), part("Stand", m["SM_PC_Stand"], "MI_Prop_Beige"),
        part("Keyboard", m["SM_PC_Keyboard"], "MI_Prop_Beige", (28, 0, 1.2)), part("Tower", m["SM_PC_Tower"], "MI_Prop_Beige", (-4, 52, 0))])

def bed():
    m = prop_bp.import_parts("Bed", ["SM_Bed_Frame", "SM_Bed_Mattress", "SM_Bed_Pillow", "SM_Bed_Blanket", "SM_Bed_Headboard"])
    return prop_bp.make_bp("/Game/Props/Bed/BP_Bed", [part("Frame", m["SM_Bed_Frame"], "MI_Prop_Wood"), part("Headboard", m["SM_Bed_Headboard"], "MI_Prop_Wood", (-108, 0, 0)),
        part("Mattress", m["SM_Bed_Mattress"], "MI_Prop_Linen"), part("Pillow_L", m["SM_Bed_Pillow"], "MI_Prop_Linen", (-74, 30, 64), collision=False),
        part("Pillow_R", m["SM_Bed_Pillow"], "MI_Prop_Linen", (-74, -30, 64), collision=False), part("Blanket", m["SM_Bed_Blanket"], "MI_Prop_Blanket", (24, 0, 59), collision=False)])

def run():
    if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
    materials()
    return [f().get_path_name() for f in (car, tv, sofa, fridge, street_lamp, computer, bed)]
