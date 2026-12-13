"""Combat balance: makes the balance table /Game/Balance/DT_Attacks (one row per attack) and points the Blueprints'
damage calls at the one C++ damage function, so the table's numbers are what the game uses.
Also adds: human Danny's punch notify, and the warning glow / turn-taking before enemies on foot attack.
Every Blueprint is backed up to /Game/_Backups/Damage first (once). Safe to run again: finished steps are skipped,
and the table's rows are only ADDED, never overwritten, so numbers edited by hand are kept."""
import unreal
eal = unreal.EditorAssetLibrary; G = unreal.DPBlueprintGraphTools
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
# ---------------------------------------------------------------- the table
TP = "/Game/Balance/DT_Attacks"
HEAD = "---,Label,Who,Damage,Shove,PowerCost,Cooldown,Effect,Notes"
ROWS = [
 ('FingerBlast', 'Finger blast', 'Danny', 20, 1, 2, 0, 0, 'A ghost has 100 health so this is 5 hits'),
 ('EctoOrb', 'Ecto orb', 'Danny', 20, 1, 5, 0, 0, 'Also what a ghost orb does to another ghost'),
 ('EctoBeam', 'Ecto beam each tick', 'Danny', 5, 1, 0.2, 0, 1, 'Slows the ghost while it is held on it'),
 ('IceBeam', 'Ice beam each tick', 'Danny', 5, 1, 0.2, 0, 2, 'Ices and slows the ghost'),
 ('IceSpikes', 'Ice spikes', 'Danny', 50, 1, 0, 0, 3, 'Freezes the ghost solid for 6 seconds'),
 ('Punch1', 'Punch one', 'Danny', 8, 1, 1, 0, 0, 'Punches did no damage before this table existed'),
 ('Punch2', 'Punch two', 'Danny', 8, 1, 1, 0, 0, ''),
 ('Punch3', 'Finisher (third punch)', 'Danny', 18, 2.2, 1, 0, 0, 'Thrown straight after punch two'),
 ('Wail', 'Ghostly wail', 'Danny', 150, 1, 0, 0, 0, 'NOT WIRED YET: the wail Blueprint sends its hit to Danny himself and needs fixing first'),
 ('EctoOrb_Enemy', 'A ghost orb hitting Danny', 'Generic ghost', 6, 1, 0, 0, 0, 'Its melee swing ends in this same orb. Danny has 100 health'),
 ('PlasmiusOrb', 'Plasmius orb', 'Plasmius', 6, 1, 0, 0, 0, ''),
 ('EmberFireball', 'Ember fireball', 'Ember', 6, 1, 0, 0, 0, ''),
 ('EmberWave', 'Ember guitar wave', 'Ember', 15, 1, 0, 0, 0, 'The shield blocks it and breaks'),
 ('EmberPulse', 'Ember shield pulse', 'Ember', 0, 1, 0, 0, 0, 'Pushes only'),
 ('SkulkerBlaster', 'Skulker blaster shot', 'Skulker', 6, 1, 0, 0, 0, ''),
 ('SkulkerCharge', 'Skulker jet charge', 'Skulker', 25, 1, 0, 0, 0, ''),
 ('SkulkerRocket', 'Skulker seeker rocket', 'Skulker', 15, 1, 0, 0, 0, ''),
 ('SkulkerNet', 'Skulker net', 'Skulker', 0, 1, 0, 0, 0, 'Pins only'),
]
def line(r): return '%s,"%s","%s","%s","%s","%s","%s","%s","%s"' % (r[0], r[1], r[2], float(r[3]), float(r[4]), float(r[5]), float(r[6]), int(r[7]), r[8])
if not eal.does_asset_exist(TP):
    f = unreal.DataTableFactory(); f.set_editor_property("struct", unreal.DPAttackRow.static_struct())
    dt = unreal.AssetToolsHelpers.get_asset_tools().create_asset("DT_Attacks", "/Game/Balance", unreal.DataTable, f)
else: dt = eal.load_asset(TP)
have = [str(n) for n in unreal.DataTableFunctionLibrary.get_data_table_row_names(dt)]
add = [r for r in ROWS if r[0] not in have]
if add:
    before = dt.export_to_csv_string().splitlines() if have else [HEAD]
    ok = unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + [line(r) for r in add]))
    now = [str(n) for n in unreal.DataTableFunctionLibrary.get_data_table_row_names(dt)]
    if not ok or len(now) != len(have) + len(add):
        if have: unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before))
        raise RuntimeError("balance table import went wrong (%s rows, expected %s)" % (len(now), len(have) + len(add)))
    print("balance table: rows added", len(add), "total", len(now), "saved:", eal.save_asset(TP, only_if_is_dirty=False))
else: print("balance table: all rows present (%d)" % len(have))
print(dt.export_to_csv_string().splitlines()[1][:160])

# ---------------------------------------------------------------- Blueprint edits
COMBAT = unreal.DPCombatSubsystem.static_class()
def backup(path):
    bk = "/Game/_Backups/Damage/" + path.split("/")[-1]
    if not eal.does_asset_exist(bk): print("  backup:", bk, bool(eal.duplicate_asset(path, bk)), eal.save_asset(bk, only_if_is_dirty=False))
def finish(path, bp, changed):
    if not changed: print("  nothing to change"); return
    rep = G.compile_with_report(bp); print("  compile:", rep[:160])
    if "0 errors" not in rep:
        unreal.EditorLoadingAndSavingUtils.reload_packages([bp.get_outermost()]); print("  NOT SAVED: put back as it was"); return
    print("  saved:", eal.save_asset(path, only_if_is_dirty=False))
SWAPS = [("/Game/Powers/EctoBall/BP_EctoOrb", [("K2Node_Message_2", "EctoOrb")]),
         ("/Game/Powers/FingerZap/BP_EctoFingerOrb", [("K2Node_Message_2", "FingerBlast")]),
         ("/Game/Powers/IceSpikes/BP_IceSpike", [("K2Node_Message_1", "IceSpikes")]),
         ("/Game/Powers/EctoBallPlasmius/BP_PlasmiusOrb", [("K2Node_Message_2", "PlasmiusOrb")]),
         ("/Game/ThirdPerson/Blueprints/BP_MainCharacter", [("K2Node_Message_5", "IceBeam"), ("K2Node_Message_3", "EctoBeam")])]
INSERTS = [("/Game/ThirdPerson/Blueprints/BP_MainCharacter", [("DannyPunch", "NotifyPunch", "Puncher")]),
           ("/Game/AI/Evil/GenericGhost/BP_GenericGhost", [("Attack", "AttackWindup", "Attacker"), ("Distance attack", "AttackWindup", "Attacker")]),
           ("/Game/AI/Evil/VladMasters/BP_Plasmius", [("Attack", "AttackWindup", "Attacker")])]
for path in dict.fromkeys([p for p, _ in SWAPS] + [p for p, _ in INSERTS]):
    print(path.split("/")[-1]); backup(path); bp = eal.load_asset(path); changed = False
    for node, attack in dict(SWAPS).get(path, []):
        d = G.describe_nodes(bp, "EventGraph", [node]); txt = (d[0] if d else "").replace(" ", "")
        if "DamagePawn" not in txt: print("  ", node, "is not the damage message any more:", txt[:60] or "gone", "(skipped)"); continue
        new = G.swap_call_for_static(bp, "EventGraph", node, COMBAT, "DealAttack", "Target")
        if not new or "not wired" in new: print("  ", node, "swap problem:", new); changed = True; continue
        old = G.set_pin_default(bp, "EventGraph", new, "AttackName", attack)
        print("  ", node, "->", new, "DealAttack", attack, "| name pin was", old); changed = True
    for event, fn, selfpin in dict(INSERTS).get(path, []):
        graphs_before = G.export_graph_text(bp, "EventGraph").count("MemberName=\"%s\"" % fn)
        ok = G.insert_call_after_event(bp, "EventGraph", event, COMBAT, fn, selfpin)
        graphs_after = G.export_graph_text(bp, "EventGraph").count("MemberName=\"%s\"" % fn)
        print("   after event", event, "->", fn, ok, "(calls in graph: %d -> %d)" % (graphs_before, graphs_after)); changed = changed or graphs_after != graphs_before
    finish(path, bp, changed)
print("dirty:", [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages() + unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()])
