"""Pass 2 set-up. (1) Sprint: new input IA_Sprint on the left stick click and the C key; the speed boost is taken
out of the player Blueprint's AttackMode/Sprint function (backup first), so LB / Left Shift only toggles attack mode.
(2) Secret rule: marks the mission steps where being seen changing form must NOT fail the player.
Any map. Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
G = unreal.DPBlueprintGraphTools; tools = unreal.AssetToolsHelpers.get_asset_tools()
# ---- sprint input
A = "/Game/ThirdPerson/Input/Actions/IA_Sprint"
if not eal.does_asset_exist(A):
    a = tools.create_asset("IA_Sprint", "/Game/ThirdPerson/Input/Actions", unreal.InputAction, None); a.set_editor_property("value_type", unreal.InputActionValueType.BOOLEAN); print("made IA_Sprint", eal.save_asset(A, only_if_is_dirty=False))
sprint = eal.load_asset(A)
def K(n):
    k = unreal.Key(); k.set_editor_property("key_name", n); return k
for path in ("/Game/ThirdPerson/Input/IMC_Default", "/Game/ThirdPerson/Input/IMC_lockedOn"):
    imc = eal.load_asset(path); ms = imc.get_editor_property("default_key_mappings").get_editor_property("mappings")
    have = {(m.get_editor_property("action").get_name() if m.get_editor_property("action") else None, str(m.get_editor_property("key").get_editor_property("key_name"))) for m in ms}; taken = {k for _, k in have}
    for k in ("Gamepad_LeftThumbstick", "C"):
        if ("IA_Sprint", k) in have: continue
        if k in taken: print("  ", path.split("/")[-1], ": key", k, "already used, left alone"); continue
        imc.map_key(sprint, K(k)); print("  ", path.split("/")[-1], ": IA_Sprint ->", k)
    print(path.split("/")[-1], "saved:", eal.save_asset(path, only_if_is_dirty=False))
# ---- take the speed boost out of the attack-mode button
BP = "/Game/ThirdPerson/Blueprints/BP_MainCharacter"; BK = "/Game/_Backups/Sprint/BP_MainCharacter_before_sprint"
if not eal.does_asset_exist(BK): print("backup made:", bool(eal.duplicate_asset(BP, BK)), eal.save_asset(BK, only_if_is_dirty=False))
bp = eal.load_asset(BP); changed = 0
# the boost only ran when "is he moving" was true: three compares against 2.0. Raising the bar so high it is never true
# means the button always goes straight on to toggling attack mode.
for node in ("K2Node_PromotableOperator_1", "K2Node_PromotableOperator_3", "K2Node_PromotableOperator_0"):
    old = G.set_pin_default(bp, "AttackMode/Sprint", node, "B", "100000000.000000"); print(" ", node, "B:", old, "-> 100000000"); changed += 1 if old else 0
if changed != 3: raise RuntimeError("could not change all three compares; Blueprint not saved")
print("compile:", G.compile_with_report(bp)[:160], "saved:", eal.save_asset(BP, only_if_is_dirty=False))
# ---- secret rule off on scripted / forced steps
T = unreal.DPObjectiveType; A1 = "/Game/Missions/Act1/"
RULES = {"DA_M2_ThePortal": "all", "DA_M3_SomethingsWrong": "all",
         "DA_M4_GoingGhost": ("M4_WentGhost", "M4_Rooftop", "M4_Token", "M4_BackDown", "AttackModeOn", "M4_Ghost"),
         "DA_M7_GameDay": "fights", "DA_M8_ConcertInThePark": "after_first", "DA_M9_LunchIsServed": "fights", "DA_M10_TheHunter": "fights",
         "DA_M11_GhostInTheMachine": ("M11_Terminal", "M11_Boss"), "DA_M12_TheReunion": "fights"}
for name, rule in RULES.items():
    m = eal.load_asset(A1 + name); objs = list(m.get_editor_property("objectives")); off = []
    for i, o in enumerate(objs):
        tag = str(o.get_editor_property("target_tag")); typ = o.get_editor_property("type")
        want = rule == "all" or (rule == "fights" and typ == T.DEFEAT_GHOSTS) or (rule == "after_first" and i >= 1) or (isinstance(rule, tuple) and tag in rule)
        o.set_editor_property("secret_rule_off", bool(want))
        if want: off.append(str(o.get_editor_property("text"))[:34] or tag)
    m.set_editor_property("objectives", objs); print(name, "rule off on:", off, "saved:", eal.save_asset(A1 + name, only_if_is_dirty=False))
