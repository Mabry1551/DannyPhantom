"""Dec 13 (2) mission changes: Sam and Tucker walk home after Ember (M8); after the Lunch Lady goes back through the
portal Danny heads out to the park and waits there for night (M9); M10 opens with a "That night" card. Backs up first."""
import unreal
eal = unreal.EditorAssetLibrary; T = unreal.DPObjectiveType
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
A = "/Game/Missions/Act1/"; BK = "/Game/_Backups/Dec13bMissions/"
def edit(name, fn):
    p = A + name
    if not eal.does_asset_exist(BK + name): eal.duplicate_asset(p, BK + name); eal.save_asset(BK + name, only_if_is_dirty=False)
    m = eal.load_asset(p); o = list(m.get_editor_property("objectives")); n0 = len(o); fn(o); m.set_editor_property("objectives", o)
    print(name, n0, "->", len(o), "saved:", eal.save_asset(p, only_if_is_dirty=False))
def step(text, typ, tag, **kw):
    s = unreal.DPObjective(); s.set_editor_property("text", unreal.Text(text)); s.set_editor_property("type", typ); s.set_editor_property("target_tag", tag)
    for k, v in kw.items(): s.set_editor_property(k, unreal.Text(v) if k in ("tip_on_complete", "tip_on_start", "time_card") else v)
    return s
def has(o, tag): return any(str(x.get_editor_property("target_tag")) == tag for x in o)
def m8(o):
    f = next(x for x in o if str(x.get_editor_property("target_tag")) == "M8_Friends")
    flags = [str(v) for v in f.get_editor_property("set_story_flags")]
    if "M8_FriendsHome" not in flags: f.set_editor_property("set_story_flags", flags + ["M8_FriendsHome"])
def m9(o):
    if not has(o, "M9_WaitNight"):
        o.append(step("Head outside", T.REACH_MAP, "OpenWorldMap", waypoint_tag="DP_WayOut"))
        o.append(step("Go to the park", T.REACH_AREA, "M9_Park", waypoint_tag="WP_Park"))
        o.append(step("Sit on the park bench and wait until night", T.INTERACT, "M9_WaitNight", dialogue_on_complete="M9_WaitNight"))
def m10(o):
    o[0].set_editor_property("time_card", unreal.Text("That night"))
edit("DA_M8_ConcertInThePark", m8); edit("DA_M9_LunchIsServed", m9); edit("DA_M10_TheHunter", m10)
