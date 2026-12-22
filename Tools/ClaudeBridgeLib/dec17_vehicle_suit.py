"""Dec 17, stage E (items 11 and 12), the parts that are assets: driving controls for the vehicle's extras (horn H or
left stick click, boost Left Shift or X, shield Q or left bumper), the SuitPunch balance row, the Blueprint
BP_FentonAssaultVehicle (a child of the C++ vehicle, for tweaking), and the vehicle parked beside the family car
outside Fenton Works (it only shows once AssaultVehicleUnlocked is set). Safe to run again."""
import unreal, math
eal = unreal.EditorAssetLibrary; tools = unreal.AssetToolsHelpers.get_asset_tools()
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem); ELS = unreal.EditorLoadingAndSavingUtils; WP = unreal.WorldPartitionBlueprintLibrary
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
A = "/Game/ThirdPerson/Input/Actions/"; V = unreal.InputActionValueType
def action(name, kind):
    if not eal.does_asset_exist(A + name):
        a = tools.create_asset(name, A[:-1], unreal.InputAction, None); a.set_editor_property("value_type", kind); eal.save_asset(A + name, only_if_is_dirty=False)
    return eal.load_asset(A + name)
acts = {n: action("IA_Drive_" + n, V.BOOLEAN) for n in ("Horn", "Boost", "Shield")}
imc = eal.load_asset("/Game/ThirdPerson/Input/IMC_Driving")
def K(n):
    k = unreal.Key(); k.set_editor_property("key_name", n); return k
maps = lambda: {(m.get_editor_property("action").get_name() if m.get_editor_property("action") else None, str(m.get_editor_property("key").get_editor_property("key_name"))) for m in imc.get_editor_property("default_key_mappings").get_editor_property("mappings")}
have = maps(); used = {k for _, k in have}
for n, keys in (("Horn", ("H", "Gamepad_LeftThumbstick")), ("Boost", ("LeftShift", "Gamepad_FaceButton_Left")), ("Shield", ("Q", "Gamepad_LeftShoulder"))):
    for k in keys:
        if k in used and (acts[n].get_name(), k) not in have: print("  !! key already used in driving:", k); continue
        if (acts[n].get_name(), k) not in have: imc.map_key(acts[n], K(k))
print("driving extras:", sorted(x for x in maps() if x[0] and x[0].startswith(("IA_Drive_Horn", "IA_Drive_Boost", "IA_Drive_Shield"))), eal.save_asset("/Game/ThirdPerson/Input/IMC_Driving", only_if_is_dirty=False))

dt = eal.load_asset("/Game/Balance/DT_Attacks"); lines = dt.export_to_csv_string().splitlines(); before = list(lines)
row = 'SuitPunch,"Armour punch","Danny","16.000000","2.000000","0.000000","0.000000","0","Any punch while wearing the Fenton armour"'
have = {l.split(",")[0]: i for i, l in enumerate(lines)}
if "SuitPunch" in have: lines[have["SuitPunch"]] = row
else: lines.append(row)
unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(lines)); after = dt.export_to_csv_string().splitlines()
if len(after) != len(lines) or any(a.split(",")[0] != b.split(",")[0] for a, b in zip(after, lines)):
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("balance table changed unexpectedly; put back")
print("balance rows", len(after) - 1, eal.save_asset("/Game/Balance/DT_Attacks", only_if_is_dirty=False))

BP = "/Game/Objects/Vehicles/FentonAssaultVehicle/BP_FentonAssaultVehicle"
if not eal.does_asset_exist(BP):
    f = unreal.BlueprintFactory(); f.set_editor_property("parent_class", unreal.DPFentonAssaultVehicle)
    tools.create_asset("BP_FentonAssaultVehicle", BP.rsplit("/", 1)[0], unreal.Blueprint, f); eal.save_asset(BP, only_if_is_dirty=False)
cls = eal.load_blueprint_class(BP); print("vehicle Blueprint:", cls)

# ---- parked beside the family car outside Fenton Works
came = ues.get_editor_world().get_path_name().split(".")[0]
assert not ELS.get_dirty_map_packages(), "unsaved map"
les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap"); w = ues.get_editor_world()
descs = WP.get_actor_descs()
fam = [d for d in descs if d.native_class and "VehDrivableCar" in d.native_class.get_name()]
WP.load_actors([d.guid for d in fam] + [d.guid for d in descs if str(d.label) == "Fenton Assault Vehicle (parked)"])
cars = [a for a in eas.get_all_level_actors() if isinstance(a, unreal.VehDrivableCar) and str(a.get_editor_property("car_id")) == "FamilyCar"]
assert cars, "no family car in the open world"
fc = cars[0]; l = fc.get_actor_location(); r = fc.get_actor_rotation(); right = fc.get_actor_right_vector()
spot = None
for side in (1.0, -1.0):
    for off in (520.0, 650.0, 800.0):
        p = l + right * side * off
        a_ = unreal.Vector(p.x, p.y, p.z + 120); hit = unreal.SystemLibrary.box_trace_single(w, a_, unreal.Vector(p.x, p.y, p.z + 121), unreal.Vector(300, 150, 80), r, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [fc], unreal.DrawDebugTrace.NONE, True)
        if not (hit and hit.to_tuple()[0]): spot = p; break
    if spot: break
assert spot, "no room beside the family car"
old = [a for a in eas.get_all_level_actors() if a.get_actor_label() == "Fenton Assault Vehicle (parked)"]
v = old[0] if old else eas.spawn_actor_from_class(cls, spot, r)
v.modify(); v.set_actor_location_and_rotation(unreal.Vector(spot.x, spot.y, l.z + 20.0), r, False, False)
v.set_actor_label("Fenton Assault Vehicle (parked)"); v.set_folder_path("Vehicles")
print("parked at", round(spot.x), round(spot.y), "beside the family car at", round(l.x), round(l.y), "| saved:", ELS.save_dirty_packages(True, True))
les.load_level(came)
