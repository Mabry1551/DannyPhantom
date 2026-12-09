"""M4 change: Danny (as Phantom) has no zap yet, so the rooftop step is now "pick up the hidden token" with a tip about
tokens and the shop, then he flies back down, his powers cut out, and he fights the ghost as Danny Fenton.
The ghost uses the outdoor fighting style. Removes the old zap target from the roof. Safe to run again."""
import unreal
eal = unreal.EditorAssetLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
WP = unreal.WorldPartitionBlueprintLibrary
if les.is_in_play_in_editor(): raise RuntimeError("Play mode is running")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if w.get_name() != "OpenWorldMap":
    assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
    les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap")
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
C, R = (-48000.0, -27600.0), 5000.0
WP.load_actors([d.guid for d in WP.get_actor_descs() if d.bounds.max.x > C[0] - R and d.bounds.min.x < C[0] + R and d.bounds.max.y > C[1] - R and d.bounds.min.y < C[1] + R and (d.bounds.max.x - d.bounds.min.x) < 60000])
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}

# ---- dialogue ----
dt = eal.load_asset("/Game/DialogueSystem/DT_Dialogue")
before = dt.export_to_csv_string().splitlines()
def row(key, who, line): return '%s,"%s","None","%s","0.000000","None"' % (key, who, line)
new = [row("M4_Token_1", "Tucker", "Hey, what's that glowing thing up there next to you?"),
       row("M4_Token_2", "Danny", "Some kind of token. It's humming."),
       row("M4_TokenTip_1", "Tucker", "My PDA says there are more of those hidden all over town."),
       row("M4_TokenTip_2", "Sam", "Bring enough of them to that odd little shop and it'll open up for you."),
       row("M4_TokenTip_3", "Tucker", "So keep your eyes open. Rooftops, alleys, anywhere weird."),
       row("M4_Lost_1", "Danny", "And... I'm human again. Great timing.")]
have = {l.split(",")[0] for l in before}
add = [l for l in new if l.split(",")[0] not in have]
if add:
    unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + add))
    after = dt.export_to_csv_string().splitlines()
    if after[:len(before)] != before or len(after) != len(before) + len(add):
        unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before)); raise RuntimeError("dialogue table changed unexpectedly; restored")
    print("dialogue rows added:", len(add), "saved:", eal.save_asset("/Game/DialogueSystem/DT_Dialogue", only_if_is_dirty=False))

# ---- level ----
def spawn(cls, label, loc):
    a = acts.get(label) or eas.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(0, 0, 0))
    a.set_actor_label(label); a.set_actor_location(unreal.Vector(*loc), False, False); a.set_folder_path("Missions/M4"); acts[label] = a
    return a
old = acts.get("M4 Zap Target")
roof = acts["M4 Rooftop"].get_actor_location()
spot = old.get_actor_location() if old else unreal.Vector(roof.x + 400, roof.y + 400, roof.z - 60)
tok = spawn(unreal.DPUpgradePointPickup, "M4 Token", (spot.x, spot.y, spot.z + 30.0))
tok.set_editor_property("pickup_id", "M4_RoofToken"); tok.set_editor_property("report_objective_tag", "M4_Token")
if old:
    eas.destroy_actor(old); acts.pop("M4 Zap Target"); print("old zap target removed from the roof")
mf = acts["M4 Meet Friends"]
back = spawn(unreal.DPObjectiveTrigger, "M4 Back Down", (mf.get_actor_location().x, mf.get_actor_location().y, mf.get_actor_location().z))
back.set_editor_property("objective_tag", "M4_BackDown"); back.get_editor_property("box").set_box_extent(mf.get_editor_property("box").get_unscaled_box_extent())
acts["M4 Ghost"].modify(); acts["M4 Ghost"].set_editor_property("outdoor_skirmish", True)
print("token at (%.0f, %.0f, %.0f); ghost wave outdoor style: %s" % (spot.x, spot.y, spot.z + 30, acts["M4 Ghost"].get_editor_property("outdoor_skirmish")))
print("open world saved:", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))

# ---- mission ----
P = "/Game/Missions/Act1/DA_M4_GoingGhost"
bk = "/Game/_Backups/M4Token/DA_M4_GoingGhost"
if not eal.does_asset_exist(bk): print("M4 backup:", bool(eal.duplicate_asset(P, bk)), eal.save_asset(bk, only_if_is_dirty=False))
da = eal.load_asset(P)
objs = list(da.get_editor_property("objectives"))
tags = [str(o.get_editor_property("target_tag")) for o in objs]
T = unreal.DPObjectiveType
for o in objs:
    if str(o.get_editor_property("target_tag")) == "M4_Rooftop":
        o.set_editor_property("call_on_player_on_start", "GoGhost@GoneGhost?,ResetGoghost")       # he changes back by mistake (only if he is a ghost)
if "M4_TargetHit" in tags:
    i = tags.index("M4_TargetHit")
    tok_o = objs[i]
    tok_o.set_editor_property("text", unreal.Text("Pick up the glowing token on the roof")); tok_o.set_editor_property("type", T.CUSTOM)
    tok_o.set_editor_property("target_tag", "M4_Token"); tok_o.set_editor_property("dialogue_on_start", "M4_Token"); tok_o.set_editor_property("dialogue_on_complete", "M4_TokenTip")
    tok_o.set_editor_property("unlock_powers", [])
    down = unreal.DPObjective()
    down.set_editor_property("text", unreal.Text("Fly back down to Sam and Tucker")); down.set_editor_property("type", T.REACH_AREA); down.set_editor_property("target_tag", "M4_BackDown")
    down.set_editor_property("call_on_player_on_complete", "GoGhost@GoneGhost?,ResetGoghost"); down.set_editor_property("dialogue_on_complete", "M4_Lost")
    objs.insert(i + 1, down)
for o in objs:
    if str(o.get_editor_property("target_tag")) == "M4_Ghost":
        o.set_editor_property("text", unreal.Text("Deal with the ghost Tucker's PDA found"))
        o.set_editor_property("call_on_player_on_complete", "None")
da.set_editor_property("objectives", objs)
print("M4 saved:", eal.save_asset(P, only_if_is_dirty=False))
for n, o in enumerate(eal.load_asset(P).get_editor_property("objectives")):
    g = o.get_editor_property
    print("M4", n, "|", g("text"), "|", str(g("type")).split(".")[-1].split(":")[0], "|", g("target_tag"), "| start:", g("dialogue_on_start"), "| done:", g("dialogue_on_complete"), "| call:", g("call_on_player_on_start"), g("call_on_player_on_complete"))
print("dirty left:", [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()][:6], len(unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()))
