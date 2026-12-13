"""Reputation: makes the event table /Game/Balance/DT_ReputationEvents (one row per event; see Tools/README_reputation.txt).
Safe to run again: rows are only ADDED, never overwritten, so numbers edited by hand are kept.
The same numbers are built into the C++ (RepSubsystem.cpp), used for any row the table is missing."""
import unreal
eal = unreal.EditorAssetLibrary
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
TP = "/Game/Balance/DT_ReputationEvents"
HEAD = "---,TownChange,AreaChange,WitnessChange,WitnessRadius"
ROWS = [  # name, town, area (the zone it happened in), each witness, witness radius (cm; 0 = only the one person named)
 ('GhostDefeated', 0.25, 1, 6, 1800),
 ('GhostCaptured', 0.5, 1, 8, 1800),
 ('BossBeaten', 6, 10, 25, 4000),
 ('ZoneFreed', 10, 75, 0, 0),
 ('PersonProtected', 0, 1, 15, 1500),
 ('MissionComplete', 1, 0, 0, 0),
 ('SeenAsGhost', 0, -0.3, -6, 0),
 ('ScaredPeople', 0, -2, -8, 2500),
 ('CarDestroyed', -4, -6, -25, 3000),
 ('PropertyDamage', 0, -1, -8, 2000),
 ('OvershadowWitnessed', 0, 0, -20, 2000),
 ('Caught', 0, 0, -30, 0),
]
def line(r): return '%s,"%s","%s","%s","%s"' % (r[0], float(r[1]), float(r[2]), float(r[3]), float(r[4]))
if not eal.does_asset_exist(TP):
    f = unreal.DataTableFactory(); f.set_editor_property("struct", unreal.RepEventRow.static_struct())
    dt = unreal.AssetToolsHelpers.get_asset_tools().create_asset("DT_ReputationEvents", "/Game/Balance", unreal.DataTable, f)
else: dt = eal.load_asset(TP)
have = [str(n) for n in unreal.DataTableFunctionLibrary.get_data_table_row_names(dt)]
add = [r for r in ROWS if r[0] not in have]
if add:
    before = dt.export_to_csv_string().splitlines() if have else [HEAD]
    ok = unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before + [line(r) for r in add]))
    now = [str(n) for n in unreal.DataTableFunctionLibrary.get_data_table_row_names(dt)]
    if not ok or len(now) != len(have) + len(add):
        if have: unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(dt, "\n".join(before))
        raise RuntimeError("reputation table import went wrong (%s rows, expected %s)" % (len(now), len(have) + len(add)))
    print("reputation table: rows added", len(add), "total", len(now), "saved:", eal.save_asset(TP, only_if_is_dirty=False))
else: print("reputation table: all rows present (%d)" % len(have))
for l in dt.export_to_csv_string().splitlines(): print("  ", l)
# the C++ side is there
print("subsystem class:", unreal.RepSubsystem.static_class().get_name(), "| glue:", unreal.load_class(None, "/Script/DannyPhantom.DPReputationGlue") is not None)
