"""
Danny Phantom - Claude bridge (editor startup hook).

Unreal runs this file automatically when the editor opens (it needs the Python Editor Script
Plugin, enabled in DannyPhantom.uproject). While the editor is open, it checks
Saved/ClaudeBridge/inbox every half second. Each .py file Claude drops there is run once inside
the editor, and its printed output (or the error) is written to Saved/ClaudeBridge/outbox.
Only files in that inbox folder are run. Delete this file to turn the bridge off.

It also starts Game Edits (game_edits.py next to this file), which applies the plain text files in the GameEdits
folder to the open map. Delete game_edits.py to turn that off.
"""

import contextlib
import io
import os
import time
import traceback

import unreal

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
BRIDGE = os.path.join(PROJECT_DIR, "Saved", "ClaudeBridge")
INBOX = os.path.join(BRIDGE, "inbox")
OUTBOX = os.path.join(BRIDGE, "outbox")
for _d in (INBOX, OUTBOX):
    os.makedirs(_d, exist_ok=True)

POLL_SECONDS = 0.5
HEARTBEAT_SECONDS = 5.0
WARMUP_TICKS = 60  # let the editor finish loading its startup map first

_state = {"ticks": 0, "since_poll": 0.0, "since_beat": HEARTBEAT_SECONDS, "handle": None}

# Game Edits (the GameEdits folder of plain text files, see GameEdits/START HERE.txt). It is kept apart from the
# bridge: if it cannot start, or keeps failing, it is switched off and the bridge carries on as before.
try:
    import game_edits
    game_edits.start()
except Exception:
    game_edits = None
    unreal.log_error("[GameEdits] could not start:\n" + traceback.format_exc())
_edits = {"errors": 0}


def _write_atomic(path, text):
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        f.write(text)
    os.replace(tmp, path)


def _heartbeat():
    _write_atomic(
        os.path.join(BRIDGE, "heartbeat.txt"),
        "alive {}\nengine {}\nproject {}\n".format(
            time.strftime("%Y-%m-%d %H:%M:%S"),
            unreal.SystemLibrary.get_engine_version(),
            PROJECT_DIR,
        ),
    )


def _run(path):
    name = os.path.basename(path)
    running = path + ".running"
    try:
        os.replace(path, running)  # claim it so it never runs twice
    except OSError:
        return
    buf = io.StringIO()
    ok = True
    started = time.time()
    try:
        with open(running, encoding="utf-8") as f:
            code = f.read()
        scope = {"__name__": "__main__", "__file__": running, "unreal": unreal}
        with contextlib.redirect_stdout(buf), contextlib.redirect_stderr(buf):
            exec(compile(code, name, "exec"), scope)
    except BaseException:
        ok = False
        buf.write("\n" + traceback.format_exc())
    status = "OK" if ok else "ERROR"
    _write_atomic(
        os.path.join(OUTBOX, name[:-3] + ".log"),
        "STATUS: {}\nSECONDS: {:.2f}\n---\n{}".format(status, time.time() - started, buf.getvalue()),
    )
    try:
        os.remove(running)
    except OSError:
        pass
    unreal.log("[ClaudeBridge] {}: {}".format(name, status))


def _tick(delta_seconds):
    _state["ticks"] += 1
    if _state["ticks"] < WARMUP_TICKS:
        return
    if game_edits is not None and _edits["errors"] < 5:
        try:
            game_edits.tick(delta_seconds)
            _edits["errors"] = 0
        except Exception:
            _edits["errors"] += 1
            unreal.log_error("[GameEdits] " + traceback.format_exc())
    _state["since_poll"] += delta_seconds
    _state["since_beat"] += delta_seconds
    try:
        if _state["since_beat"] >= HEARTBEAT_SECONDS:
            _state["since_beat"] = 0.0
            _heartbeat()
        if _state["since_poll"] < POLL_SECONDS:
            return
        _state["since_poll"] = 0.0
        jobs = sorted(f for f in os.listdir(INBOX) if f.endswith(".py"))
        if jobs:
            _run(os.path.join(INBOX, jobs[0]))  # one per tick so the editor keeps drawing
    except Exception:
        unreal.log_error("[ClaudeBridge] " + traceback.format_exc())


_state["handle"] = unreal.register_slate_post_tick_callback(_tick)
unreal.log("[ClaudeBridge] Watching " + INBOX)
