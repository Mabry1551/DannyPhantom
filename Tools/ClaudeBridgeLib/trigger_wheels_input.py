"""Inputs for the two power wheels on the triggers.
- The keys that used to press the Blueprint's attack and shield inputs directly (left mouse, right trigger; F, left trigger)
  now go to IA_TriggerAttack / IA_TriggerDefence, which the C++ power wheels read; they then feed IA_Attack / IA_Shield.
- The old single wheel's keys (right mouse, right bumper) are taken off IA_PowerWheel: the bumper is free.
- Keyboard wheel keys: hold right mouse = attack wheel, hold Tab = defence wheel.
Backs up both mapping files to /Game/_Backups/Wheels first (once). Safe to run again. To undo: copy the backups back."""
import unreal
eal = unreal.EditorAssetLibrary
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
tools = unreal.AssetToolsHelpers.get_asset_tools()
A = "/Game/ThirdPerson/Input/Actions/"
def action(name):
    if not eal.does_asset_exist(A + name):
        a = tools.create_asset(name, A[:-1], unreal.InputAction, None); a.set_editor_property("value_type", unreal.InputActionValueType.BOOLEAN); print("made", name, eal.save_asset(A + name, only_if_is_dirty=False))
    return eal.load_asset(A + name)
trig_a, trig_d, wheel_a, wheel_d = action("IA_TriggerAttack"), action("IA_TriggerDefence"), action("IA_WheelAttack"), action("IA_WheelDefence")
def K(n):
    k = unreal.Key(); k.set_editor_property("key_name", n); return k
MOVE = {"IA_Attack": trig_a, "IA_Shield": trig_d}
for path in ("/Game/ThirdPerson/Input/IMC_Default", "/Game/ThirdPerson/Input/IMC_lockedOn"):
    bk = "/Game/_Backups/Wheels/" + path.split("/")[-1] + "_before_wheels"
    if not eal.does_asset_exist(bk): print("backup:", bk, bool(eal.duplicate_asset(path, bk)), eal.save_asset(bk, only_if_is_dirty=False))
    imc = eal.load_asset(path)
    pairs = [(m.get_editor_property("action"), str(m.get_editor_property("key").get_editor_property("key_name"))) for m in imc.get_editor_property("default_key_mappings").get_editor_property("mappings")]
    have = {(a.get_name() if a else None, k) for a, k in pairs}
    for act, key in pairs:
        n = act.get_name() if act else None
        if n in MOVE:
            imc.unmap_key(act, K(key))
            if (MOVE[n].get_name(), key) not in have: imc.map_key(MOVE[n], K(key))
            print("  ", path.split("/")[-1], ":", key, "moved from", n, "to", MOVE[n].get_name())
        elif n == "IA_PowerWheel":
            imc.unmap_key(act, K(key)); print("  ", path.split("/")[-1], ":", key, "taken off the old wheel")
    if path.endswith("IMC_Default"):
        now = {(m.get_editor_property("action").get_name() if m.get_editor_property("action") else None, str(m.get_editor_property("key").get_editor_property("key_name"))) for m in imc.get_editor_property("default_key_mappings").get_editor_property("mappings")}
        used = {k for _, k in now}
        for act, key in ((wheel_a, "RightMouseButton"), (wheel_d, "Tab")):
            if (act.get_name(), key) in now: continue
            if key in used: print("   key", key, "is taken; left alone"); continue
            imc.map_key(act, K(key)); print("   ", act.get_name(), "->", key)
    print(path.split("/")[-1], "saved:", eal.save_asset(path, only_if_is_dirty=False))
    print("   now:", sorted((m.get_editor_property("action").get_name() if m.get_editor_property("action") else None, str(m.get_editor_property("key").get_editor_property("key_name"))) for m in imc.get_editor_property("default_key_mappings").get_editor_property("mappings") if (m.get_editor_property("action").get_name() if m.get_editor_property("action") else "") in ("IA_Attack", "IA_Shield", "IA_PowerWheel", "IA_TriggerAttack", "IA_TriggerDefence", "IA_WheelAttack", "IA_WheelDefence")))
