"""
Danny Phantom - Game Edits.

Lets the game be changed by editing plain text files in the GameEdits folder (next to Content and Source), with no
code. While the Unreal editor is open this module watches that folder. When a file in it changes, the edits for the
map that is open are applied to the level, and a plain-English summary is written to GameEdits/Results.txt.

What it understands is written for the person editing in GameEdits/START HERE.txt. In short:
  GameEdits/Settings.txt              game-wide numbers (the DP.* settings) and [Kind ...] blocks
  GameEdits/Maps/<MapName>/*.txt      [Add] [Change] [Hide] [Swap] [Sound] [Sound area] [Ghosts] [Spot] [Route] [Light]
  GameEdits/Sounds/Effects|Ambience|Music   sound files dropped here are imported under the game's sound names
  GameEdits/Models                    model files dropped here are imported and can be used as "thing = <name>"
                                      or put on things that are already in a map: "model = <name>", [Swap ...]
  GameEdits/Lists                     written by this module: what is in each map, what can be added, the settings
  GameEdits/_memory                   this module's notebook (what things looked like before they were changed)

Everything is reversible: a thing this module added carries the tags "GameEdit" and "GE:<id>" and is removed again
when its block is deleted from the text file; a thing it changed is put back the way it was.

It is started by init_unreal.py and adds a "Game Edits" menu to the editor's top bar.
Nothing here runs unless the editor is open. Edits are never applied while the game is playing in the editor.
"""

import difflib
import fnmatch
import json
import math
import os
import re
import time
import traceback

import unreal

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
ROOT = os.path.join(PROJECT_DIR, "GameEdits")
MAPS = os.path.join(ROOT, "Maps")
SOUNDS = os.path.join(ROOT, "Sounds")
MODELS = os.path.join(ROOT, "Models")
LISTS = os.path.join(ROOT, "Lists")
MEMORY_DIR = os.path.join(ROOT, "_memory")
MEMORY_FILE = os.path.join(MEMORY_DIR, "memory.json")
RESULTS = os.path.join(ROOT, "Results.txt")
ENGINE_INI = os.path.join(PROJECT_DIR, "Config", "DefaultEngine.ini")

TAG = "GameEdit"
TAG_ID = "GE:"
POLL_SECONDS = 1.0

SOUND_KINDS = {
    # folder under GameEdits/Sounds: (where it goes in the game, name prefix, loops)
    "effects": ("/Game/Audio/SFX/Game", "SFX_", False),
    "ambience": ("/Game/Audio/Ambience", "Amb_", True),
    "music": ("/Game/Audio/Music", "Mus_", True),
}
SOUND_FILES = (".wav", ".ogg", ".flac", ".mp3", ".aif", ".aiff")
MODEL_FILES = (".fbx", ".glb", ".gltf", ".obj")
MODEL_DEST = "/Game/GameEdits/Models"

VERBS = {
    "add": "add", "new": "add", "place": "add", "put": "add",
    "change": "change", "move": "change", "edit": "change", "set": "change",
    "hide": "hide", "remove": "hide", "delete": "hide",
    "sound": "sound", "ambience": "area",
    "ghosts": "ghosts", "ghost": "ghosts", "spawn": "ghosts",
    "spot": "spot", "point": "spot", "marker": "spot",
    "route": "route", "path": "route",
    "light": "light", "lamp": "light",
    "kind": "kind", "blueprint": "kind", "every": "kind",
    "swap": "swap", "models": "swap", "restyle": "swap", "dress": "swap",
    "settings": "settings", "setting": "settings",
}
MAP_VERBS = ("add", "change", "hide", "swap", "sound", "area", "ghosts", "spot", "route", "light")
COLOURS = {
    "white": (1, 1, 1), "warm": (1, 0.85, 0.65), "cold": (0.7, 0.85, 1), "red": (1, 0.1, 0.1), "green": (0.2, 1, 0.3),
    "ghost green": (0.3, 1, 0.35), "blue": (0.2, 0.4, 1), "yellow": (1, 0.9, 0.2), "orange": (1, 0.5, 0.1),
    "purple": (0.6, 0.2, 1), "pink": (1, 0.4, 0.7),
}


# ------------------------------------------------------------------------------------------------ reading the files

class Block(object):
    def __init__(self, verb, name, source, line):
        self.verb = verb            # one of VERBS' values
        self.name = name            # what the person called it
        self.source = source        # file it came from (as shown to the person)
        self.line = line
        self.items = []             # (key, value, line)

    def get(self, *keys):
        """The value of the first of these keys that the block has (keys are compared without case or spaces)."""
        wanted = [squash(k) for k in keys]
        for key, value, _ in self.items:
            if squash(key) in wanted:
                return value
        return None

    def rest(self, *known):
        """Every item whose key is not one of the known ones."""
        known = [squash(k) for k in known]
        return [(k, v, n) for k, v, n in self.items if squash(k) not in known]


def squash(text):
    return re.sub(r"[^a-z0-9]", "", str(text).lower())


def slug(text):
    return re.sub(r"[^a-z0-9]+", "-", str(text).lower()).strip("-")


def strip_note(line):
    """Drops a trailing note: a # (or ;) at the start of the line or after a space."""
    line = line.rstrip("\r\n")
    if line.lstrip().startswith(("#", ";", "//")):
        return ""
    m = re.search(r"\s[#;]", line)
    return (line[:m.start()] if m else line).strip()


def parse_text(text, source):
    """Returns (settings, blocks, problems). settings: [(key, value, line)] for lines outside any block."""
    settings, blocks, problems = [], [], []
    current = None
    for number, raw in enumerate(text.splitlines(), 1):
        line = strip_note(raw.replace("﻿", ""))
        if not line:
            continue
        if line.startswith("["):
            inside = line.strip("[] \t")
            parts = inside.replace(":", " ", 1).split(None, 1)
            word = parts[0].lower() if parts else ""
            name = parts[1].strip() if len(parts) > 1 else ""
            verb = VERBS.get(word)
            if verb == "sound" and name.lower().startswith("area"):
                verb, name = "area", name[4:].strip(" :")
            if verb == "ghosts" and name.lower().startswith("area"):
                name = name[4:].strip(" :") or name
            if not verb:
                close = difflib.get_close_matches(word, list(VERBS), 1)
                problems.append("%s, line %d: I don't know what [%s ...] means%s. Blocks start with one of: Add, Change, "
                                "Hide, Swap, Sound, Sound area, Ghosts, Spot, Route, Light, Kind."
                                % (source, number, parts[0] if parts else "", " (did you mean %s?)" % close[0].title() if close else ""))
                current = Block("unknown", name, source, number)
                continue
            if verb == "settings":
                current = None
                continue
            if not name:
                problems.append("%s, line %d: this [%s] block needs a name, like [%s Something]." % (source, number, parts[0], parts[0]))
                current = Block("unknown", name, source, number)
                continue
            current = Block(verb, name, source, number)
            blocks.append(current)
            continue
        if "=" not in line:
            problems.append("%s, line %d: I couldn't read \"%s\". Lines look like: name = value" % (source, number, line[:60]))
            continue
        key, value = [p.strip() for p in line.split("=", 1)]
        if not key:
            problems.append("%s, line %d: there is nothing before the = sign." % (source, number))
            continue
        if current is None:
            settings.append((key, value, number))
        elif current.verb != "unknown":
            current.items.append((key, value, number))
    return settings, blocks, problems


def numbers(text):
    """All the numbers in a piece of text, e.g. '-100, 20.5 , 3' -> [-100.0, 20.5, 3.0]. None if something isn't a number."""
    parts = [p for p in re.split(r"[,\s]+", str(text).strip()) if p]
    out = []
    for p in parts:
        try:
            out.append(float(p))
        except ValueError:
            return None
    return out


def yes_no(text):
    t = str(text).strip().lower()
    if t in ("yes", "y", "true", "on", "1"):
        return True
    if t in ("no", "n", "false", "off", "0"):
        return False
    return None


def read_file(path):
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        return f.read()


def write_file(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8", newline="\r\n") as f:
        f.write(text)
    os.replace(tmp, path)


def text_files(folder):
    if not os.path.isdir(folder):
        return []
    return sorted(os.path.join(folder, f) for f in os.listdir(folder)
                  if f.lower().endswith(".txt") and not f.startswith(("_", ".")) and os.path.isfile(os.path.join(folder, f)))


def shown(path):
    """A path the way the person sees it: relative to GameEdits, with forward slashes."""
    return os.path.relpath(path, ROOT).replace("\\", "/")


# ------------------------------------------------------------------------------------------------ the notebook

def load_memory():
    try:
        with open(MEMORY_FILE, "r", encoding="utf-8") as f:
            data = json.load(f)
    except (OSError, ValueError):
        data = {}
    for key in ("maps", "kinds", "settings", "files"):
        data.setdefault(key, {})
    return data


def save_memory(memory):
    os.makedirs(MEMORY_DIR, exist_ok=True)
    tmp = MEMORY_FILE + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        json.dump(memory, f, indent=1, sort_keys=True)
    os.replace(tmp, MEMORY_FILE)


class Report(object):
    def __init__(self):
        self.done, self.problems, self.notes = [], [], []
        self.changed = False

    def ok(self, text, changed=True):
        self.done.append(text)
        self.changed = self.changed or changed

    def problem(self, text):
        self.problems.append(text)

    def note(self, text):
        if text not in self.notes:
            self.notes.append(text)

    def text(self, map_name):
        lines = ["Game Edits results", time.strftime("%A %d %B %Y, %H:%M:%S"), "Map open in the editor: %s" % (map_name or "none"), ""]
        if self.problems:
            lines += ["PROBLEMS (%d) - these edits were not made:" % len(self.problems)] + ["  ! " + p for p in self.problems] + [""]
        else:
            lines += ["No problems.", ""]
        if self.done:
            lines += ["DONE (%d):" % len(self.done)] + ["  - " + d for d in self.done] + [""]
        else:
            lines += ["Nothing needed changing.", ""]
        if self.notes:
            lines += ["NOTES:"] + ["  * " + n for n in self.notes] + [""]
        return "\n".join(lines)


# ------------------------------------------------------------------------------------------------ editor helpers

def _eas():
    return unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def _les():
    return unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def _world():
    return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()


def playing():
    try:
        return bool(_les().is_in_play_in_editor())
    except Exception:
        return False


def map_name():
    try:
        world = _world()
        return str(world.get_name()) if world else ""
    except Exception:
        return ""


def vec(values):
    return unreal.Vector(float(values[0]), float(values[1]), float(values[2]))


def vec_list(v):
    return [round(float(v.x), 2), round(float(v.y), 2), round(float(v.z), 2)]


def rot_list(r):
    return [round(float(r.pitch), 2), round(float(r.yaw), 2), round(float(r.roll), 2)]


def make_rot(values):
    """values is [pitch, yaw, roll] (how the text files give it)."""
    return unreal.Rotator(roll=float(values[2]), pitch=float(values[0]), yaw=float(values[1]))


def tags_of(actor):
    try:
        return [str(t) for t in actor.tags]
    except Exception:
        return []


def actor_label(actor):
    try:
        return str(actor.get_actor_label())
    except Exception:
        return ""


class Level(object):
    """What is in the map that is open: found by the name shown in the editor's Outliner."""

    def __init__(self):
        self.actors = list(_eas().get_all_level_actors())
        self.by_label = {}
        self.by_id = {}
        for a in self.actors:
            self._index(a)
        self.descs = None
        self.desc_list = None

    def reindex(self):
        self.actors = list(_eas().get_all_level_actors())
        self.by_label, self.by_id = {}, {}
        for a in self.actors:
            self._index(a)

    def all_descs(self):
        """In a streamed map (World Partition): a short description of every actor, loaded or not. Otherwise empty."""
        if self.desc_list is None:
            try:
                self.desc_list = list(unreal.WorldPartitionBlueprintLibrary.get_actor_descs())
            except Exception:
                self.desc_list = []
        return self.desc_list

    def load_labels(self, wanted):
        """Loads the not-yet-loaded actors whose Outliner name passes wanted(name)."""
        try:
            guids = [d.guid for d in self.all_descs() if str(d.label) and str(d.label).lower() not in self.by_label and wanted(str(d.label))]
            if guids:
                unreal.WorldPartitionBlueprintLibrary.load_actors(guids)
                self.reindex()
        except Exception:
            pass

    def _index(self, a):
        label = actor_label(a)
        if label:
            self.by_label.setdefault(label.lower(), a)
        for t in tags_of(a):
            if t.startswith(TAG_ID):
                self.by_id[t[len(TAG_ID):]] = a

    def _load_descs(self):
        if self.descs is None:
            self.descs = {}
            for d in self.all_descs():
                label = str(d.label)
                if label:
                    self.descs.setdefault(label.lower(), d)
        return self.descs

    def find(self, label):
        """The actor with this Outliner name. In a streamed map it is loaded first if it is not loaded yet."""
        key = str(label).strip().lower()
        a = self.by_label.get(key)
        if a:
            return a
        d = self._load_descs().get(key)
        if d is not None:
            try:
                unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid])
                for a in _eas().get_all_level_actors():
                    if actor_label(a).lower() == key:
                        self.actors.append(a)
                        self._index(a)
                        return a
            except Exception:
                pass
        return None

    def names(self):
        return sorted(set(list(self.by_label) + list(self._load_descs())))

    def close_to(self, label):
        got = difflib.get_close_matches(str(label).lower(), self.names(), 4, 0.5)
        return [actor_label(self.by_label[g]) if g in self.by_label else str(self.descs[g].label) for g in got]

    def load_around(self, x, y, radius=2500.0):
        """In a streamed map, loads what stands near this spot so the ground can be found under it."""
        try:
            wanted = []
            for d in self.all_descs():
                b = d.bounds
                if (b.max.x - b.min.x) > 60000:
                    continue
                if b.min.x - radius <= x <= b.max.x + radius and b.min.y - radius <= y <= b.max.y + radius:
                    wanted.append(d.guid)
            if wanted:
                unreal.WorldPartitionBlueprintLibrary.load_actors(wanted)
        except Exception:
            pass

    def ground(self, x, y, ignore=()):
        """Height of whatever is under (x, y): the ground, a roof, a car. None if nothing is there."""
        self.load_around(x, y)
        try:
            hit = unreal.SystemLibrary.line_trace_single(
                _world(), unreal.Vector(x, y, 60000.0), unreal.Vector(x, y, -60000.0), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,
                True, list(ignore), unreal.DrawDebugTrace.NONE, True)
            t = hit.to_tuple() if hit else None
            if t and t[0]:
                return float(t[4].z)
        except Exception:
            pass
        return None


    def free_space(self, start, direction, reach, ignore=()):
        """How far it is from start to the first solid thing along a flat arrow (reach if nothing is in the way)."""
        try:
            end = unreal.Vector(start[0] + direction[0] * reach, start[1] + direction[1] * reach, start[2])
            hit = unreal.SystemLibrary.line_trace_single(
                _world(), vec(start), end, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,
                False, list(ignore), unreal.DrawDebugTrace.NONE, True)
            t = hit.to_tuple() if hit else None
            if t and t[0]:
                return min(reach, math.hypot(float(t[4].x) - start[0], float(t[4].y) - start[1]))
        except Exception:
            pass
        return reach


class Assets(object):
    """Finds things by their short name: 'Bench' finds SM_Bench, 'GenericGhost' finds BP_GenericGhost."""
    PREFIXES = ("sm_", "bp_", "sk_", "s_", "sfx_", "amb_", "mus_", "a_", "sc_", "sw_")

    def __init__(self):
        self.index = None

    def _build(self):
        self.index = {}
        try:
            registry = unreal.AssetRegistryHelpers.get_asset_registry()
            for ad in registry.get_assets_by_path("/Game", recursive=True):
                kind = str(ad.asset_class_path.asset_name)
                if kind not in ("StaticMesh", "Blueprint", "SkeletalMesh", "SoundWave", "SoundCue", "MetaSoundSource", "AnimSequence"):
                    continue
                name, package = str(ad.asset_name), str(ad.package_name)
                if "/_Backups/" in package or "/__External" in package:
                    continue
                low = name.lower()
                keys = {low}
                for p in self.PREFIXES:
                    if low.startswith(p):
                        keys.add(low[len(p):])
                for k in keys:
                    self.index.setdefault(squash(k), []).append((name, package, kind))
        except Exception:
            unreal.log_warning("[GameEdits] could not list the project's assets:\n" + traceback.format_exc())

    def everything(self):
        if self.index is None:
            self._build()
        seen, out = set(), []
        for entries in self.index.values():
            for e in entries:
                if e[1] not in seen:
                    seen.add(e[1])
                    out.append(e)
        return sorted(out)

    def find(self, name, kinds):
        """Returns (asset, problem). kinds: asset kinds allowed, best first."""
        name = str(name).strip()
        if name.startswith("/"):
            asset = unreal.EditorAssetLibrary.load_asset(name.split(".")[0])
            return (asset, None) if asset else (None, "there is nothing at %s" % name)
        for attempt in (0, 1):
            if self.index is None:
                self._build()
            entries = [e for e in self.index.get(squash(name), []) if e[2] in kinds]
            exact = [e for e in entries if e[0].lower() == name.lower()]
            entries = exact or entries
            for kind in kinds:
                of_kind = [e for e in entries if e[2] == kind]
                if len(of_kind) == 1 or (of_kind and len(set(e[1] for e in of_kind)) == 1):
                    asset = unreal.EditorAssetLibrary.load_asset(of_kind[0][1])
                    return (asset, None) if asset else (None, "%s would not load" % of_kind[0][1])
                if len(of_kind) > 1:
                    return None, "more than one thing is called \"%s\". Write the full path of the one you mean: %s" % (
                        name, " or ".join(e[1] for e in of_kind[:6]))
            if attempt == 0:
                self.index = None          # it may have been imported a moment ago: look again once
        pool = sorted(set(e[0] for es in self.index.values() for e in es if e[2] in kinds))
        close = difflib.get_close_matches(name, pool, 5, 0.45)
        return None, "I can't find anything called \"%s\"%s" % (name, ". Closest names: " + ", ".join(close) if close else
                                                               ". The names are listed in Lists/Things I can add.txt")


def thing_class(asset):
    """The actor class to spawn for a Blueprint asset."""
    try:
        return asset.generated_class()
    except Exception:
        return None


def native_class(name):
    """A built-in kind of actor by its name, e.g. DPGhostSpawnArea, TargetPoint, PointLight."""
    cls = getattr(unreal, str(name).strip().replace(" ", ""), None)
    try:
        if cls is not None and issubclass(cls, unreal.Actor):
            return cls
    except TypeError:
        pass
    return None


# ------------------------------------------------------------------------------------------------ values

def prop_names(key):
    """The spellings to try for a property: as typed, without spaces, and the way Unreal's Python spells it."""
    key = str(key).strip()
    joined = re.sub(r"\s+", "", key)
    snake = re.sub(r"(?<=[a-z0-9])(?=[A-Z])", "_", re.sub(r"\s+", "_", key)).lower()
    snake_b = re.sub(r"^b_(?=[a-z])", "", snake) if re.match(r"^b[A-Z]", joined) else snake
    out = []
    for n in (key, joined, snake_b, snake, snake.replace("__", "_")):
        if n and n not in out:
            out.append(n)
    return out


def get_prop(obj, key):
    """Returns (real name, value) or (None, None)."""
    for n in prop_names(key):
        try:
            return n, obj.get_editor_property(n)
        except Exception:
            continue
    return None, None


def walk(obj, dotted):
    """'CharacterMovement.MaxWalkSpeed' -> (the movement component, 'MaxWalkSpeed'). (None, part) if a step is missing."""
    parts = [p.strip() for p in str(dotted).split(".") if p.strip()]
    for part in parts[:-1]:
        name, value = get_prop(obj, part)
        if name is None or value is None:
            return None, part
        obj = value
    return obj, parts[-1] if parts else ""


def as_text(value):
    """A value written the way the text files write it, so it can be put back later."""
    if value is None:
        return ""
    if isinstance(value, bool):
        return "yes" if value else "no"
    if isinstance(value, (int, float)):
        return repr(round(value, 4)) if isinstance(value, float) else str(value)
    if isinstance(value, unreal.Vector):
        return "%s, %s, %s" % tuple(vec_list(value))
    if isinstance(value, unreal.Rotator):
        return "%s, %s, %s" % tuple(rot_list(value))
    if isinstance(value, unreal.LinearColor):
        return "%s, %s, %s" % (round(value.r, 3), round(value.g, 3), round(value.b, 3))
    if isinstance(value, unreal.Color):
        return "%s, %s, %s" % (round(value.r / 255.0, 3), round(value.g / 255.0, 3), round(value.b / 255.0, 3))
    if isinstance(value, (list, tuple, unreal.Array)):
        return ", ".join(as_text(v) for v in value)
    if isinstance(value, unreal.EnumBase):
        return str(value.name)
    try:
        if isinstance(value, unreal.Object):
            path = str(value.get_path_name())
            return path.split(".")[0] if path.startswith("/") else path
    except Exception:
        pass
    return str(value)


def colour(text):
    key = str(text).strip().lower()
    if key in COLOURS:
        return COLOURS[key]
    n = numbers(text)
    if n and len(n) >= 3:
        scale = 255.0 if max(n[:3]) > 1.0 else 1.0
        return (n[0] / scale, n[1] / scale, n[2] / scale)
    return None


def convert(current, text, assets):
    """Turns the text after the = sign into a value of the same kind as the one the property holds now.
    Returns (value, problem)."""
    text = str(text).strip()
    if isinstance(current, bool):
        b = yes_no(text)
        return (b, None) if b is not None else (None, "needs yes or no")
    if isinstance(current, int):
        n = numbers(text)
        return (int(round(n[0])), None) if n and len(n) == 1 else (None, "needs a whole number")
    if isinstance(current, float):
        n = numbers(text)
        return (n[0], None) if n and len(n) == 1 else (None, "needs a number")
    if isinstance(current, unreal.Vector):
        n = numbers(text)
        if n and len(n) == 1:
            n = n * 3
        return (vec(n), None) if n and len(n) == 3 else (None, "needs three numbers, like 100, 200, 50")
    if isinstance(current, unreal.Rotator):
        n = numbers(text)
        if n and len(n) == 1:
            n = [0.0, n[0], 0.0]
        return (make_rot(n), None) if n and len(n) == 3 else (None, "needs one number (the facing) or three (tilt, facing, roll)")
    if isinstance(current, unreal.LinearColor):
        c = colour(text)
        return (unreal.LinearColor(c[0], c[1], c[2], 1.0), None) if c else (None, "needs a colour name or three numbers")
    if isinstance(current, unreal.Color):
        c = colour(text)
        return (unreal.Color(int(c[2] * 255), int(c[1] * 255), int(c[0] * 255), 255), None) if c else (None, "needs a colour name or three numbers")
    if isinstance(current, unreal.EnumBase):
        options = [m for m in dir(type(current)) if m.isupper()]
        for m in options:
            if squash(m) == squash(text):
                return getattr(type(current), m), None
        return None, "needs one of: " + ", ".join(o.replace("_", " ").title() for o in options)
    if isinstance(current, unreal.Name):
        return unreal.Name(text), None
    if isinstance(current, unreal.Text):
        return unreal.Text(text), None
    if isinstance(current, str):
        return text, None
    if isinstance(current, (list, tuple, unreal.Array)):
        parts = [p.strip() for p in text.split(",") if p.strip()]
        first = current[0] if len(current) else None
        if first is not None and not isinstance(first, (str, unreal.Name)):
            out = []
            for p in parts:
                v, problem = convert(first, p, assets)
                if problem:
                    return None, problem
                out.append(v)
            return out, None
        return parts, None                 # plain words: Unreal turns them into names itself
    # an asset or a class (or nothing set yet, where the kind cannot be told from the value)
    if text.lower() in ("", "none", "nothing"):
        return None, None
    asset, problem = assets.find(text, ("Blueprint", "StaticMesh", "SkeletalMesh", "SoundWave", "SoundCue", "MetaSoundSource", "AnimSequence"))
    if problem:
        return None, problem
    return asset, None


def set_prop(obj, key, text, assets):
    """Sets one property from text. Returns (real name, old value as text, new value as text, problem)."""
    target, last = walk(obj, key)
    if target is None:
        return None, None, None, "it has no part called \"%s\"" % last
    name, current = get_prop(target, last)
    if name is None:
        pool = [n for n in dir(target) if not n.startswith("_")]
        close = difflib.get_close_matches(prop_names(last)[-1], pool, 4, 0.5)
        return None, None, None, "it has nothing called \"%s\" to change%s" % (last, " (closest: %s)" % ", ".join(close) if close else "")
    value, problem = convert(current, text, assets)
    if problem:
        return None, None, None, "\"%s\" %s" % (last, problem)
    old = as_text(current)
    attempts = [value]
    cls = thing_class(value) if value is not None and current is None or isinstance(value, unreal.Blueprint) else None
    if cls is not None:
        attempts = [cls, value]            # a slot for "a kind of thing" wants the class; a plain slot wants the asset
    error = ""
    for attempt in attempts:
        try:
            target.set_editor_property(name, attempt)
            _, now = get_prop(target, name)
            return name, old, as_text(now), None
        except Exception as e:
            error = str(e).splitlines()[0][:160] if str(e) else type(e).__name__
    return None, None, None, "\"%s\" would not take \"%s\" (%s)" % (last, text, error)


# ------------------------------------------------------------------------------------------------ places

def town_places():
    """Named places from Content/Data/TownMap.json (the same names the in-game town map shows)."""
    try:
        data = json.loads(read_file(os.path.join(PROJECT_DIR, "Content", "Data", "TownMap.json")))
        return {squash(p["name"]): (float(p["at"][0]), float(p["at"][1])) for p in data.get("pois", [])}
    except Exception:
        return {}


def place(text, level, report_height=None):
    """'x, y, z', 'x, y' or the name of a place or of a thing in the map. Returns ([x, y, z or None], problem)."""
    n = numbers(text)
    if n is not None:
        if len(n) == 3:
            return n, None
        if len(n) == 2:
            return [n[0], n[1], None], None
        return None, "a place needs two numbers (left-right, forward-back) or three (plus height)"
    other = level.find(text)
    if other:
        loc = other.get_actor_location()
        return vec_list(loc), None
    spot = town_places().get(squash(text))
    if spot:
        return [spot[0], spot[1], None], None
    return None, "I don't know where \"%s\" is. Use numbers, the name of something in this map, or a town place such as Nasty Burger" % text


def settle(point, block, level, default_height=0.0, ignore=()):
    """Fills in the height. 'height = 300' means 300 above whatever is under the spot."""
    height = block.get("height", "above ground", "height above ground")
    lift = numbers(height)[0] if height and numbers(height) else None
    if point[2] is not None and lift is None:
        return point
    base = level.ground(point[0], point[1], ignore)
    if base is None:
        base = point[2] if point[2] is not None else 0.0
    return [point[0], point[1], base + (lift if lift is not None else default_height)]


# ------------------------------------------------------------------------------------------------ models

MODEL_KEYS = ("model", "model size", "model scale", "model turn", "front", "fit")
COMPASS = {"east": 0.0, "north": 90.0, "west": 180.0, "south": 270.0}


def mesh_part(obj):
    """The part of a thing that shows its model. Returns (part, "skeletal" or "static"), or (None, None)."""
    for prop in ("mesh", "skeletal_mesh_component", "static_mesh_component"):
        try:
            part = obj.get_editor_property(prop)
        except Exception:
            part = getattr(obj, prop, None)
        if isinstance(part, unreal.SkeletalMeshComponent):
            return part, "skeletal"
        if isinstance(part, unreal.StaticMeshComponent):
            return part, "static"
    for cls, kind in ((unreal.SkeletalMeshComponent, "skeletal"), (unreal.StaticMeshComponent, "static")):
        try:
            part = obj.get_component_by_class(cls)
        except Exception:
            part = None
        if part is not None:
            return part, kind
    return None, None


def part_mesh(part, kind):
    try:
        return part.get_skeletal_mesh_asset() if kind == "skeletal" else part.get_editor_property("static_mesh")
    except Exception:
        return None


def mesh_box(mesh):
    """The smallest box around a model, in the model's own measure: ([low x, y, z], [high x, y, z]) or None."""
    try:
        b = mesh.get_bounding_box()
        return vec_list(b.min), vec_list(b.max)
    except Exception:
        pass
    try:
        b = mesh.get_bounds()
        o, e = vec_list(b.origin), vec_list(b.box_extent)
        return [o[i] - e[i] for i in range(3)], [o[i] + e[i] for i in range(3)]
    except Exception:
        return None


def thing_key(actor):
    """A name for one thing in a map that stays the same when many things share one Outliner name."""
    try:
        return str(actor.get_name())
    except Exception:
        return ""


def model_state(part, kind, actor=None):
    """What a thing looked like before it got a new model: everything needed to put it back."""
    state = {"kind": kind, "mesh": as_text(part_mesh(part, kind)), "mats": []}
    try:
        state["mats"] = [as_text(m) for m in (part.get_editor_property("override_materials") or [])]
    except Exception:
        pass
    if kind == "skeletal":
        for key in ("relative_location", "relative_scale3d"):
            try:
                state[key] = vec_list(part.get_editor_property(key))
            except Exception:
                pass
        try:
            state["relative_rotation"] = rot_list(part.get_editor_property("relative_rotation"))
        except Exception:
            pass
        try:
            state["anim_class"] = as_text(part.get_editor_property("anim_class"))
        except Exception:
            pass
    elif actor is not None:
        state["at"] = vec_list(actor.get_actor_location())
        state["rot"] = rot_list(actor.get_actor_rotation())
        state["size"] = vec_list(actor.get_actor_scale3d())
    return state


def restore_model(part, state, actor=None):
    load = unreal.EditorAssetLibrary.load_asset
    mesh = load(state["mesh"]) if state.get("mesh") else None
    if state.get("kind") == "skeletal":
        part.set_skeletal_mesh_asset(mesh)
        for key in ("relative_location", "relative_scale3d"):
            if key in state:
                part.set_editor_property(key, vec(state[key]))
        if "relative_rotation" in state:
            part.set_editor_property("relative_rotation", make_rot(state["relative_rotation"]))
        if state.get("anim_class"):
            try:
                part.set_editor_property("anim_class", thing_class(load(state["anim_class"])))
            except Exception:
                pass
    else:
        part.set_static_mesh(mesh)
        if actor is not None and "at" in state:
            actor.set_actor_scale3d(vec(state["size"]))
            actor.set_actor_rotation(make_rot(state["rot"]), False)
            actor.set_actor_location(vec(state["at"]), False, False)
    try:
        part.set_editor_property("override_materials", [load(m) if m else None for m in state.get("mats", [])])
    except Exception:
        pass


def put_character_model(owner, part, mesh, block):
    """Puts a character model on a person (in a map, or on a kind). Returns True if anything changed."""
    changed = False
    old = part.get_skeletal_mesh_asset()
    if old != mesh:
        try:
            part.set_editor_property("override_materials", [])       # the colours painted on the old model
        except Exception:
            pass
        part.set_skeletal_mesh_asset(mesh)
        try:
            # An Anim Blueprint made for other bones cannot move this model. Its Idle Animation line moves it instead.
            if old is not None and part.get_editor_property("anim_class") is not None \
                    and old.get_editor_property("skeleton") != mesh.get_editor_property("skeleton"):
                part.set_editor_property("anim_class", None)
        except Exception:
            pass
        try:
            half = float(owner.get_editor_property("capsule_component").get_unscaled_capsule_half_height())
            part.set_editor_property("relative_location", unreal.Vector(0.0, 0.0, -half))      # feet on the floor
        except Exception:
            pass
        changed = True
    size = numbers(block.get("model size", "model scale") or "")
    if size and len(size) == 1:
        try:
            want = [round(size[0], 2)] * 3
            if vec_list(part.get_editor_property("relative_scale3d")) != want:
                part.set_editor_property("relative_scale3d", vec(want))
                changed = True
        except Exception:
            pass
    turn = numbers(block.get("model turn") or "")
    if turn and len(turn) == 1:
        try:
            if rot_list(part.get_editor_property("relative_rotation")) != [0.0, round(turn[0], 2), 0.0]:
                part.set_editor_property("relative_rotation", make_rot([0.0, turn[0], 0.0]))
                changed = True
        except Exception:
            pass
    return changed


def turned(x, y, degrees):
    r = math.radians(degrees)
    c, s = math.cos(r), math.sin(r)
    return x * c - y * s, x * s + y * c


def tidy_yaw(yaw):
    y = yaw % 360.0
    return round(y - 360.0 if y > 180.0 else y, 2)


def model_front(low, high):
    """A model built with its back on its own zero line and its middle on the other zero line (the way the models in
    Tools/SchoolModels are built) tells us where its front is. Returns a flat arrow like (1, 0), or None."""
    size = [high[i] - low[i] for i in range(3)]
    for axis in (0, 1):
        other = 1 - axis
        if size[axis] <= 0 or abs(low[other] + high[other]) > 0.04 * size[other] + 0.1:
            continue
        if abs(low[axis]) <= 0.01 * size[axis] + 0.05:
            return (1.0, 0.0) if axis == 0 else (0.0, 1.0)
        if abs(high[axis]) <= 0.01 * size[axis] + 0.05:
            return (-1.0, 0.0) if axis == 0 else (0.0, -1.0)
    return None


def plan_swap(was, old_box, new_box, block, level, actor, turn_key):
    """Where a model has to stand to take the place of what was there before.
    Returns ([x, y, z], yaw, [size x, y, z]) or a sentence saying why it can't be done."""
    if abs(was["rot"][0]) > 0.5 or abs(was["rot"][2]) > 0.5:
        return "it is tilted, and only upright things can be given a model this way"
    s0 = [abs(v) for v in was["size"]]
    lo = [old_box[0][i] * s0[i] for i in range(3)]
    hi = [old_box[1][i] * s0[i] for i in range(3)]
    d = [hi[i] - lo[i] for i in range(3)]                    # the old thing's box, in its own frame
    c = [(lo[i] + hi[i]) / 2.0 for i in range(3)]
    n0, n1 = new_box
    n = [n1[i] - n0[i] for i in range(3)]
    nc = [(n0[i] + n1[i]) / 2.0 for i in range(3)]
    if min(n) < 0.05 or min(d) < 0.05:
        return "its size could not be measured"
    fit = yes_no(block.get("fit") or "") is True
    size = numbers(block.get("model size", "model scale") or "")
    m = size[0] if size and len(size) == 1 and size[0] > 0 else 1.0
    front = model_front(n0, n1)
    rule = (block.get("front") or "").strip()
    yaw0 = was["rot"][1]

    def error(t):
        fx, fy = (n[0], n[1]) if t % 180 == 0 else (n[1], n[0])
        return abs(math.log(fx / d[0])) + abs(math.log(fy / d[1]))
    best = min(error(t) for t in (0, 90, 180, 270))
    options = [t for t in (0, 90, 180, 270) if error(t) <= best + 0.05]
    t = options[0]
    arrow = front or ((1.0, 0.0) if rule else None)           # with a front line, a plain model's front is its +X
    centre = None
    if arrow and len(options) > 1:
        ox, oy = turned(c[0], c[1], yaw0)
        centre = [was["at"][0] + ox, was["at"][1] + oy, was["at"][2] + c[2]]
        key = rule.lower()
        score = None
        want = COMPASS.get(key)
        if want is None and numbers(key) and len(numbers(key)) == 1:
            want = numbers(key)[0]
        if want is not None:
            score = lambda yaw: math.cos(math.radians(yaw - want))
        else:
            for word, sign in (("towards ", 1.0), ("toward ", 1.0), ("facing ", 1.0), ("to ", 1.0), ("away from ", -1.0)):
                if key.startswith(word):
                    name = key[len(word):].strip()
                    near, gap = None, None
                    for other in level.actors:
                        if other is actor or name not in actor_label(other).lower():
                            continue
                        loc = other.get_actor_location()
                        g = math.hypot(loc.x - centre[0], loc.y - centre[1])
                        if g > 1.0 and (gap is None or g < gap):
                            near, gap = (loc.x - centre[0], loc.y - centre[1]), g
                    if near is None:
                        return "front = %s: nothing in this map has \"%s\" in its name" % (rule, rule[len(word):].strip())
                    aim = math.degrees(math.atan2(near[1], near[0]))
                    score = lambda yaw: sign * math.cos(math.radians(yaw - aim))
                    break
        if score is None:
            if key and squash(key) not in ("openside", "open", "awayfromthewall", "room"):
                return "front = %s is not something I know. Use: open side, north, south, east, west, a number, toward Something, away from Something" % rule

            def score(yaw):
                # the side with the most room in front of it: a wall is close behind, the room is in front
                ax, ay = turned(1.0, 0.0, yaw)
                own_x = abs(turned(1.0, 0.0, yaw - yaw0)[0]) > 0.5          # the arrow runs along the old box's own x
                along, across = (d[0], d[1]) if own_x else (d[1], d[0])
                total = 0.0
                for up in (0.3, 0.7):
                    for side in (-0.3, 0.0, 0.3):
                        start = [centre[0] - ay * across * side, centre[1] + ax * across * side, centre[2] + d[2] * (up - 0.5)]
                        total += level.free_space(start, (ax, ay), along / 2.0 + 1500.0, [actor])
                return total
        base = math.degrees(math.atan2(arrow[1], arrow[0]))
        scored = [(score(yaw0 + o + base), -i, o) for i, o in enumerate(options)]
        t = max(scored)[2]
    extra = numbers(block.get(*turn_key) or "")
    if extra and len(extra) == 1:
        t = t + extra[0]
    quarter = int(round(t / 90.0)) % 2 == 1
    if fit:
        scale = [(d[1] if quarter else d[0]) / n[0], (d[0] if quarter else d[1]) / n[1], d[2] / n[2]]
    else:
        scale = [m, m, m]
        ratio = max(n) * m / max(d)
        if ratio > 3.0 or ratio < 1 / 3.0:
            return ("the model is %.1f times the size of the thing it replaces. Add  fit = yes  to stretch it to fit, "
                    "or  model size = %.2f" % (ratio, 1.0 / (max(n) / max(d))))
    anchor = [nc[0] * scale[0], nc[1] * scale[1]]            # the point of the model that lands on the old thing
    target = [c[0], c[1]]
    if front and not fit:
        depth = 0 if front[0] else 1
        anchor[depth] = 0.0                                   # its back goes against the old thing's back
        fx, fy = turned(front[0], front[1], t)
        reach = abs(fx) * d[0] / 2.0 + abs(fy) * d[1] / 2.0
        target = [c[0] - fx * reach, c[1] - fy * reach]
    ax, ay = turned(anchor[0], anchor[1], t)
    ox, oy = turned(target[0] - ax, target[1] - ay, yaw0)
    oz = (c[2] - d[2] / 2.0) - n0[2] * scale[2]               # standing on what the old thing stood on
    return [was["at"][0] + ox, was["at"][1] + oy, was["at"][2] + oz], tidy_yaw(yaw0 + t), scale


def put_static_model(actor, part, mesh, block, was, level, turn_key=("turn", "model turn")):
    """Gives a thing in a map a new model, standing where the old one stood. Returns (changed, problem)."""
    old_mesh = unreal.EditorAssetLibrary.load_asset(was["mesh"]) if was.get("mesh") else None
    old_box = mesh_box(old_mesh) if old_mesh is not None else None
    new_box = mesh_box(mesh)
    if "at" not in was or not old_box or not new_box:
        return False, "its size could not be measured"
    plan = plan_swap(was, old_box, new_box, block, level, actor, turn_key)
    if not isinstance(plan, tuple):
        return False, plan
    at, yaw, scale = plan
    changed = False
    if part_mesh(part, "static") != mesh:
        part.set_static_mesh(mesh)
        changed = True
    try:
        if list(part.get_editor_property("override_materials") or []):
            part.set_editor_property("override_materials", [])       # the paint of the old block would cover the new colours
            changed = True
    except Exception:
        pass
    if vec_list(actor.get_actor_scale3d()) != [round(v, 2) for v in scale]:
        actor.set_actor_scale3d(vec(scale))
        changed = True
    now = rot_list(actor.get_actor_rotation())
    if abs(tidy_yaw(now[1] - yaw)) > 0.02:
        actor.set_actor_rotation(make_rot([was["rot"][0], yaw, was["rot"][2]]), False)
        changed = True
    if vec_list(actor.get_actor_location()) != [round(v, 2) for v in at]:
        actor.set_actor_location(vec(at), False, False)
        changed = True
    return changed, None


# ------------------------------------------------------------------------------------------------ applying a map

PLACE_KEYS = ("at", "where", "place", "location", "facing", "face", "turn", "rotation", "size", "scale", "height",
              "above ground", "height above ground", "move by", "by", "tags", "tag")


class MapApplier(object):
    def __init__(self, name, memory, report, assets):
        self.name = name
        self.report = report
        self.assets = assets
        self.level = Level()
        self.mem = memory["maps"].setdefault(name, {})
        for key in ("changed", "added", "tags", "swapped"):
            self.mem.setdefault(key, {})
        self.wanted_ids = set()
        self.wanted_swaps = set()       # the things (by their own name) a Swap block still wants a model on
        self.wanted_changes = {}        # label lower -> {key: text}

    # ---- shared pieces

    def who(self, block):
        return "%s, [%s]" % (block.source, block.name)

    def ident(self, block, extra=""):
        return slug("%s/%s/%s/%s" % (self.name, os.path.splitext(block.source.split("/")[-1])[0], block.verb, block.name)) + extra

    def claim(self, block, ident):
        if ident in self.wanted_ids:
            self.report.problem("%s: two blocks in this file have the same name. Give one of them a different name." % self.who(block))
            return False
        self.wanted_ids.add(ident)
        return True

    def stamp(self, actor, ident, label, block, extra_tags=()):
        user = [t.strip() for t in (block.get("tags", "tag") or "").split(",") if t.strip()]
        before = self.mem["tags"].get(ident, [])
        keep = [t for t in tags_of(actor) if t != TAG and not t.startswith(TAG_ID) and t not in before and t not in user]
        new = keep + [TAG, TAG_ID + ident] + list(extra_tags) + user          # the tags its kind came with stay
        if user:
            self.mem["tags"][ident] = user
        else:
            self.mem["tags"].pop(ident, None)
        self.mem["added"][ident] = label
        changed = False
        if tags_of(actor) != new:
            actor.tags = new
            changed = True
        if actor_label(actor) != label:
            actor.set_actor_label(label)
            changed = True
        try:
            actor.set_folder_path("GameEdits/" + os.path.splitext(block.source.split("/")[-1])[0])
        except Exception:
            pass
        return changed

    def transform(self, actor, block, point, default_yaw=None):
        """Moves, turns and sizes an actor. Returns True if anything moved."""
        moved = False
        if point is not None and vec_list(actor.get_actor_location()) != [round(p, 2) for p in point]:
            actor.set_actor_location(vec(point), False, False)
            moved = True
        facing = block.get("facing", "face", "turn", "rotation")
        if facing is not None:
            n = numbers(facing)
            if n and len(n) in (1, 3):
                r = [0.0, n[0], 0.0] if len(n) == 1 else n
                if rot_list(actor.get_actor_rotation()) != [round(v, 2) for v in r]:
                    actor.set_actor_rotation(make_rot(r), False)
                    moved = True
            else:
                self.report.problem("%s: facing needs one number (0 to 360) or three (tilt, facing, roll)." % self.who(block))
        size = block.get("size", "scale")
        if size is not None:
            n = numbers(size)
            if n and len(n) in (1, 3):
                s = n * 3 if len(n) == 1 else n
                if vec_list(actor.get_actor_scale3d()) != [round(v, 2) for v in s]:
                    actor.set_actor_scale3d(vec(s))
                    moved = True
            else:
                self.report.problem("%s: size needs one number (1 = normal) or three." % self.who(block))
        return moved

    def extras(self, actor, block, known):
        """Any other 'name = value' lines are set on the thing itself. Returns True if anything changed."""
        changed = False
        for key, value, line in block.rest(*known):
            name, old, new, problem = set_prop(actor, key, value, self.assets)
            if problem:
                self.report.problem("%s, line %d: %s." % (self.who(block), line, problem))
            elif old != new:
                changed = True
        return changed

    def always_loaded(self, actor):
        try:
            if actor.get_editor_property("is_spatially_loaded"):
                actor.set_editor_property("is_spatially_loaded", False)
        except Exception:
            pass

    def spawn(self, cls, point):
        return _eas().spawn_actor_from_class(cls, vec(point), unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))

    def where(self, block, need=True):
        text = block.get("at", "where", "place", "location")
        if text is None:
            if need:
                self.report.problem("%s: it needs a place, like: at = -39500, -43750" % self.who(block))
            return None
        point, problem = place(text, self.level)
        if problem:
            self.report.problem("%s: %s." % (self.who(block), problem))
            return None
        by = block.get("move by", "by")
        if by:
            n = numbers(by)
            if n and len(n) == 3:
                point = [point[0] + n[0], point[1] + n[1], (point[2] + n[2]) if point[2] is not None else None]
        return point

    def get_or_spawn(self, block, ident, cls, point):
        actor = self.level.by_id.get(ident)
        if actor is not None:
            try:
                same = actor.get_class() == cls or isinstance(actor, cls)
            except TypeError:
                same = actor.get_class() == cls
            if not same:
                _eas().destroy_actor(actor)
                actor = None
        made = actor is None
        if made:
            actor = self.spawn(cls, point)
            if actor is None:
                self.report.problem("%s: the editor would not create it." % self.who(block))
                return None, False
            self.level.by_id[ident] = actor
        return actor, made

    # ---- one method per kind of block

    def do_add(self, block):
        ident = self.ident(block)
        if not self.claim(block, ident):
            return
        thing = block.get("thing", "what", "kind")
        model = block.get("model") if thing else None      # with a thing line, model = dresses it; alone, it is the thing
        thing = thing or block.get("model")
        if not thing:
            self.report.problem("%s: say what to add, like: thing = Bench" % self.who(block))
            return
        point = self.where(block)
        if point is None:
            return
        cls, mesh, skeletal = native_class(thing), None, None
        if cls is None:
            asset, problem = self.assets.find(thing, ("StaticMesh", "Blueprint", "SkeletalMesh"))
            if problem:
                self.report.problem("%s: %s." % (self.who(block), problem))
                return
            if isinstance(asset, unreal.StaticMesh):
                cls, mesh = unreal.StaticMeshActor, asset
            elif isinstance(asset, unreal.SkeletalMesh):
                cls, skeletal = unreal.SkeletalMeshActor, asset
            else:
                cls = thing_class(asset)
            if cls is None:
                self.report.problem("%s: \"%s\" is not something that can stand in a map." % (self.who(block), thing))
                return
        point = settle(point, block, self.level, 0.0, [a for a in [self.level.by_id.get(ident)] if a])
        actor, made = self.get_or_spawn(block, ident, cls, point)
        if actor is None:
            return
        changed = made
        if mesh is not None:
            comp = actor.static_mesh_component
            if comp.get_editor_property("static_mesh") != mesh:
                comp.set_static_mesh(mesh)
                changed = True
        if skeletal is not None:
            comp = actor.skeletal_mesh_component
            if comp.get_skeletal_mesh_asset() != skeletal:
                comp.set_skeletal_mesh_asset(skeletal)
                changed = True
        if model:
            changed = self.dress(actor, block, model) or changed
        changed = self.stamp(actor, ident, block.name, block) or changed
        changed = self.transform(actor, block, point) or changed
        changed = self.extras(actor, block, PLACE_KEYS + MODEL_KEYS + ("thing", "what", "kind")) or changed
        if changed:
            self.report.ok("%s \"%s\" (%s) at %s." % ("Added" if made else "Updated", block.name, thing, ", ".join(str(int(p)) for p in point)))

    def find_model(self, block, name, part_kind):
        kinds = ("SkeletalMesh",) if part_kind == "skeletal" else ("StaticMesh",)
        mesh, problem = self.assets.find(name, kinds)
        if problem:
            other, _ = self.assets.find(name, ("StaticMesh", "SkeletalMesh"))
            if other is not None:
                problem = ("\"%s\" is a %s, and this needs a %s" % (
                    name, "character model" if isinstance(other, unreal.SkeletalMesh) else "model of a thing",
                    "character model (Lists/Things I can add.txt, under CHARACTER MODELS)" if part_kind == "skeletal" else "model of a thing (under MODELS)"))
            self.report.problem("%s: %s." % (self.who(block), problem))
            return None
        return mesh

    def dress(self, actor, block, name):
        """model = on something this block added: a character gets the character model, a thing gets the model."""
        part, kind = mesh_part(actor)
        if part is None:
            self.report.problem("%s: this kind of thing has no model to change." % self.who(block))
            return False
        mesh = self.find_model(block, name, kind)
        if mesh is None:
            return False
        if kind == "skeletal":
            return put_character_model(actor, part, mesh, block)
        if part_mesh(part, kind) != mesh:
            part.set_static_mesh(mesh)
            return True
        return False

    def do_swap(self, block):
        """[Swap Name] model = X: everything in the map with that name gets the model, standing where it stood."""
        name = block.get("model", "thing", "with")
        if not name:
            self.report.problem("%s: say which model to use, like: model = School_Locker" % self.who(block))
            return
        mesh = self.find_model(block, name, "static")
        if mesh is None:
            return
        pattern = block.name.strip().lower()
        found = [a for a in self.level.actors if fnmatch.fnmatchcase(actor_label(a).lower(), pattern) and TAG not in tags_of(a)]
        if not found:
            close = self.level.close_to(block.name.replace("*", "").strip())
            self.report.problem("%s: nothing in this map is called \"%s\"%s." % (
                self.who(block), block.name, ". Closest names: " + "; ".join(close) if close else
                ". The names are in Lists/Map %s.txt" % self.name))
            return
        sig = "; ".join(sorted("%s=%s" % (squash(k), v.strip().lower()) for k, v, _ in block.items))
        swapped = self.mem["swapped"]
        done, kept, problems = 0, 0, {}
        for actor in found:
            key = thing_key(actor)
            if not key or key in self.wanted_swaps:
                continue                    # an earlier block already gave this one its model
            part, kind = mesh_part(actor)
            if kind != "static":
                problems["it is not a plain model (use [Change ...] with model = for characters)"] = problems.get(
                    "it is not a plain model (use [Change ...] with model = for characters)", 0) + 1
                continue
            entry = swapped.get(key)
            if entry and entry.get("sig") == sig and part_mesh(part, kind) == mesh:
                self.wanted_swaps.add(key)   # already done, and left alone so a nudge by hand in the editor stays
                kept += 1
                continue
            was = entry["was"] if entry else model_state(part, kind, actor)
            changed, problem = put_static_model(actor, part, mesh, block, was, self.level)
            if problem:
                problems[problem] = problems.get(problem, 0) + 1
                if entry:
                    self.wanted_swaps.add(key)
                continue
            swapped[key] = {"label": actor_label(actor), "was": was, "sig": sig, "model": name}
            self.wanted_swaps.add(key)
            done += 1
        if done:
            self.report.ok("%d thing%s called \"%s\" now look%s like %s." % (done, "" if done == 1 else "s", block.name, "s" if done == 1 else "", name))
        for problem, count in sorted(problems.items()):
            self.report.problem("%s: %d of the things called \"%s\" kept their old look: %s." % (self.who(block), count, block.name, problem))

    def put_swaps_back(self):
        """Things whose Swap block is gone get their old look, place and size back."""
        swapped = self.mem["swapped"]
        gone = [k for k in swapped if k not in self.wanted_swaps]
        if not gone:
            return
        by_key = {}
        for a in _eas().get_all_level_actors():
            by_key[thing_key(a)] = a
        labels, lost = {}, 0
        for key in gone:
            entry = swapped.pop(key)
            actor = by_key.get(key)
            part, kind = mesh_part(actor) if actor is not None else (None, None)
            if part is None:
                lost += 1
                continue
            try:
                restore_model(part, entry["was"], actor)
                labels[entry.get("label", "")] = labels.get(entry.get("label", ""), 0) + 1
            except Exception as e:
                self.report.note("\"%s\": its old look could not be put back (%s)." % (entry.get("label", key), str(e)[:100]))
        for label, count in sorted(labels.items()):
            self.report.ok("Put %d thing%s called \"%s\" back to the old look." % (count, "" if count == 1 else "s", label))
        if lost:
            self.report.note("%d thing%s with a swapped model %s no longer in the map, so there was nothing to put back." % (
                lost, "" if lost == 1 else "s", "is" if lost == 1 else "are"))

    def do_spot(self, block):
        ident = self.ident(block)
        if not self.claim(block, ident):
            return
        point = self.where(block)
        if point is None:
            return
        point = settle(point, block, self.level, 100.0)
        actor, made = self.get_or_spawn(block, ident, unreal.TargetPoint, point)
        if actor is None:
            return
        self.always_loaded(actor)
        changed = self.stamp(actor, ident, block.name, block) or made
        changed = self.transform(actor, block, point) or changed
        if changed:
            self.report.ok("%s spot \"%s\" at %s." % ("Added" if made else "Moved", block.name, ", ".join(str(int(p)) for p in point)))

    def do_route(self, block):
        base = self.ident(block)
        if not self.claim(block, base):
            return
        tag = (block.get("tag", "tags") or "").split(",")[0].strip()
        if not tag:
            self.report.problem("%s: a route needs a tag so the game knows whose route it is, like: tag = SkulkerChase" % self.who(block))
            return
        step_word = (block.get("step tag", "steps") or "Chase").strip()
        points = []
        for key, value, line in block.items:
            if re.match(r"^\s*(point\s*)?\d+\s*$", key.lower()):
                order = int(re.sub(r"\D", "", key))
                point, problem = place(value, self.level)
                if problem:
                    self.report.problem("%s, line %d: %s." % (self.who(block), line, problem))
                    return
                points.append((order, point))
        points.sort(key=lambda p: p[0])
        if len(points) < 2:
            self.report.problem("%s: a route needs at least two numbered points, like: 1 = -19000, -51000" % self.who(block))
            return
        changed = False
        for index, (_, point) in enumerate(points, 1):
            ident = "%s-%02d" % (base, index)
            self.wanted_ids.add(ident)
            point = settle(point, block, self.level, 600.0)
            actor, made = self.get_or_spawn(block, ident, unreal.TargetPoint, point)
            if actor is None:
                return
            self.always_loaded(actor)
            wanted = [TAG, TAG_ID + ident, tag, "%s%02d" % (step_word, index)]
            if tags_of(actor) != wanted:
                actor.tags = wanted
                changed = True
            label = "%s %02d" % (block.name, index)
            self.mem["added"][ident] = label
            if actor_label(actor) != label:
                actor.set_actor_label(label)
                changed = True
            try:
                actor.set_folder_path("GameEdits/" + os.path.splitext(block.source.split("/")[-1])[0])
            except Exception:
                pass
            if vec_list(actor.get_actor_location()) != [round(p, 2) for p in point]:
                actor.set_actor_location(vec(point), False, False)
                changed = True
            changed = changed or made
        if changed:
            self.report.ok("Route \"%s\": %d points tagged %s." % (block.name, len(points), tag))

    def do_light(self, block):
        ident = self.ident(block)
        if not self.claim(block, ident):
            return
        point = self.where(block)
        if point is None:
            return
        point = settle(point, block, self.level, 300.0)
        actor, made = self.get_or_spawn(block, ident, unreal.PointLight, point)
        if actor is None:
            return
        changed = self.stamp(actor, ident, block.name, block) or made
        changed = self.transform(actor, block, point) or changed
        try:
            comp = actor.get_component_by_class(unreal.PointLightComponent)
            if made:
                actor.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
            bright = numbers(block.get("brightness", "bright") or "")
            reach = numbers(block.get("reach", "radius", "distance") or "")
            col = colour(block.get("colour", "color") or "") if block.get("colour", "color") else None
            if bright and comp.get_editor_property("intensity") != bright[0]:
                comp.set_intensity(bright[0]); changed = True
            if reach and comp.get_editor_property("attenuation_radius") != reach[0]:
                comp.set_attenuation_radius(reach[0]); changed = True
            if col:
                comp.set_light_color(unreal.LinearColor(col[0], col[1], col[2], 1.0), True); changed = changed or made
        except Exception as e:
            self.report.problem("%s: the light was placed but could not be set up (%s)." % (self.who(block), str(e)[:120]))
        if changed:
            self.report.ok("%s light \"%s\"." % ("Added" if made else "Updated", block.name))

    def do_sound(self, block):
        ident = self.ident(block)
        if not self.claim(block, ident):
            return
        name = block.get("sound", "play")
        if not name:
            self.report.problem("%s: say which sound, like: sound = Amb_Park" % self.who(block))
            return
        sound, problem = self.assets.find(name, ("SoundWave", "SoundCue", "MetaSoundSource"))
        if problem:
            self.report.problem("%s: %s." % (self.who(block), problem))
            return
        point = self.where(block)
        if point is None:
            return
        point = settle(point, block, self.level, 150.0)
        actor, made = self.get_or_spawn(block, ident, unreal.AmbientSound, point)
        if actor is None:
            return
        changed = self.stamp(actor, ident, block.name, block) or made
        changed = self.transform(actor, block, point) or changed
        try:
            comp = actor.get_component_by_class(unreal.AudioComponent)
            if comp.get_editor_property("sound") != sound:
                comp.set_sound(sound); changed = True
            reach = numbers(block.get("distance", "reach", "heard from") or "")
            reach = reach[0] if reach else 1500.0
            settings = comp.get_editor_property("attenuation_overrides")
            if not comp.get_editor_property("override_attenuation") or abs(settings.get_editor_property("falloff_distance") - reach) > 0.5:
                comp.set_editor_property("override_attenuation", True)
                settings.set_editor_property("falloff_distance", reach)
                settings.set_editor_property("attenuation_shape_extents", unreal.Vector(250.0, 0.0, 0.0))
                comp.set_editor_property("attenuation_overrides", settings)
                changed = True
            loud = numbers(block.get("volume", "loudness") or "")
            if loud and abs(comp.get_editor_property("volume_multiplier") - loud[0]) > 0.001:
                comp.set_editor_property("volume_multiplier", loud[0]); changed = True
            loop = yes_no(block.get("loop", "loops") or "yes")
            if loop and isinstance(sound, unreal.SoundWave) and not sound.get_editor_property("looping"):
                sound.set_editor_property("looping", True)
                unreal.EditorAssetLibrary.save_loaded_asset(sound)
                self.report.note("The sound %s was set to loop so it keeps playing." % sound.get_name())
        except Exception as e:
            self.report.problem("%s: the sound was placed but could not be set up (%s)." % (self.who(block), str(e)[:120]))
        if changed:
            self.report.ok("%s sound \"%s\" playing %s." % ("Added" if made else "Updated", block.name, name))

    def box(self, actor, prop, block, default):
        """Sizes an area's box from 'area = wide, deep, tall'. Returns True if it changed."""
        n = numbers(block.get("area", "box", "size") or "")
        if n and len(n) == 1:
            n = [n[0], n[0], 800.0]
        if n and len(n) == 2:
            n = [n[0], n[1], 800.0]
        half = [v / 2.0 for v in (n if n and len(n) == 3 else default)]
        comp = actor.get_editor_property(prop)
        if vec_list(comp.get_unscaled_box_extent()) != [round(v, 2) for v in half]:
            comp.set_box_extent(vec(half))
            return True
        return False

    def do_area(self, block):
        ident = self.ident(block)
        if not self.claim(block, ident):
            return
        point = self.where(block)
        if point is None:
            return
        point = settle(point, block, self.level, 300.0)
        actor, made = self.get_or_spawn(block, ident, unreal.DPAmbienceArea, point)
        if actor is None:
            return
        changed = self.stamp(actor, ident, block.name, block) or made
        if vec_list(actor.get_actor_location()) != [round(p, 2) for p in point]:
            actor.set_actor_location(vec(point), False, False); changed = True
        changed = self.box(actor, "box", block, (3000.0, 3000.0, 1200.0)) or changed
        sound = block.get("sound", "play")
        pairs = [("sound_name", sound), ("only_during_missions", block.get("only during missions", "missions", "only during")),
                 ("mute_music", block.get("music off", "mute music")), ("priority", block.get("priority"))]
        for prop, text in pairs:
            if text is None:
                continue
            name, old, new, problem = set_prop(actor, prop, text, self.assets)
            if problem:
                self.report.problem("%s: %s." % (self.who(block), problem))
            elif old != new:
                changed = True
        if changed:
            self.report.ok("%s sound area \"%s\"%s." % ("Added" if made else "Updated", block.name, " playing " + sound if sound else ""))

    def do_ghosts(self, block):
        ident = self.ident(block)
        if not self.claim(block, ident):
            return
        point = self.where(block)
        if point is None:
            return
        point = settle(point, block, self.level, 200.0)
        actor, made = self.get_or_spawn(block, ident, unreal.DPGhostSpawnArea, point)
        if actor is None:
            return
        changed = self.stamp(actor, ident, block.name, block) or made
        if vec_list(actor.get_actor_location()) != [round(p, 2) for p in point]:
            actor.set_actor_location(vec(point), False, False); changed = True
        changed = self.box(actor, "area", block, (3000.0, 3000.0, 800.0)) or changed
        ghost = block.get("ghost", "ghosts", "kind") or ("GenericGhost" if made else None)
        pairs = [("ghost_class", ghost), ("max_ghosts", block.get("count", "how many", "max ghosts")),
                 ("respawn_delay", block.get("respawn", "come back after", "respawn delay")),
                 ("zone", block.get("zone")), ("spawn_height_above_ground", block.get("float height", "spawn height"))]
        for prop, text in pairs:
            if text is None:
                continue
            if prop == "ghost_class":
                asset, problem = self.assets.find(text, ("Blueprint",))
                cls = thing_class(asset) if asset else None
                if problem or cls is None:
                    self.report.problem("%s: %s." % (self.who(block), problem or "\"%s\" is not a ghost" % text))
                    continue
                if actor.get_editor_property("ghost_class") != cls:
                    actor.set_editor_property("ghost_class", cls); changed = True
                continue
            name, old, new, problem = set_prop(actor, prop, text, self.assets)
            if problem:
                self.report.problem("%s: %s." % (self.who(block), problem))
            elif old != new:
                changed = True
        if changed:
            self.report.ok("%s ghost area \"%s\"." % ("Added" if made else "Updated", block.name))

    # ---- changing things that were already in the map

    def remember(self, actor, key, old_text):
        """Notes what a thing was like before its first change. Returns True (always) so it reads well in an if."""
        entry = self.mem["changed"].setdefault(actor_label(actor), {})
        if key not in entry:
            entry[key] = old_text
        return True

    def do_change(self, block, hide=False):
        actor = self.level.find(block.name)
        if actor is None:
            close = self.level.close_to(block.name)
            self.report.problem("%s: nothing in this map is called \"%s\"%s." % (
                self.who(block), block.name, ". Closest names: " + "; ".join(close) if close else
                ". The names are in Lists/Map %s.txt" % self.name))
            return
        if TAG in tags_of(actor):
            self.report.problem("%s: \"%s\" was added by a block in these files. Change that block instead." % (self.who(block), block.name))
            return
        label = actor_label(actor)
        wanted = self.wanted_changes.setdefault(label.lower(), {})
        changed = False
        if hide or yes_no(block.get("hidden", "hide") or "") is True:
            wanted["hidden"] = True
            try:
                was = bool(actor.get_editor_property("hidden"))
            except Exception:
                was = False
            self.remember(actor, "hidden", "yes" if was else "no")
            if not was:
                actor.set_actor_hidden_in_game(True)
                changed = True
            try:
                if actor.get_actor_enable_collision():
                    self.remember(actor, "solid", "yes")
                    actor.set_actor_enable_collision(False)
                    changed = True
                if "solid" in self.mem["changed"].get(label, {}):
                    wanted["solid"] = True
            except Exception:
                pass
        point = self.where(block, need=False)
        if point is not None:
            wanted["at"] = True
            self.remember(actor, "at", "%s, %s, %s" % tuple(vec_list(actor.get_actor_location())))
            point = settle(point, block, self.level, 0.0, [actor])
        if block.get("facing", "face", "turn", "rotation") is not None:
            wanted["facing"] = True
            self.remember(actor, "facing", "%s, %s, %s" % tuple(rot_list(actor.get_actor_rotation())))
        if block.get("size", "scale") is not None:
            wanted["size"] = True
            self.remember(actor, "size", "%s, %s, %s" % tuple(vec_list(actor.get_actor_scale3d())))
        changed = self.transform(actor, block, point) or changed
        model = block.get("model")
        if model:
            part, kind = mesh_part(actor)
            mesh = self.find_model(block, model, kind) if part is not None else None
            if part is None:
                self.report.problem("%s: \"%s\" has no model to change." % (self.who(block), label))
            elif mesh is not None:
                entry = self.mem["changed"].setdefault(label, {})
                if "model" not in entry:
                    state = model_state(part, kind, actor)
                    for memo, field in (("at", "at"), ("facing", "rot"), ("size", "size")):
                        if memo in entry and field in state:        # this block moved it too: keep where it first stood
                            state[field] = numbers(entry[memo])
                    entry["model"] = json.dumps(state)
                wanted["model"] = True
                if kind == "skeletal":
                    changed = put_character_model(actor, part, mesh, block) or changed
                elif point is not None or block.get("facing", "face", "turn", "rotation", "size", "scale") is not None:
                    if part_mesh(part, kind) != mesh:               # the block says where it goes: only the look changes
                        part.set_static_mesh(mesh)
                        try:
                            part.set_editor_property("override_materials", [])
                        except Exception:
                            pass
                        changed = True
                else:
                    did, problem = put_static_model(actor, part, mesh, block, json.loads(entry["model"]), self.level, ("model turn",))
                    if problem:
                        self.report.problem("%s: %s." % (self.who(block), problem))
                    changed = did or changed
        tag_text = block.get("tags", "tag")
        if tag_text is not None:
            # Tags are added to the ones the thing already has. Only the ones added here are remembered, so
            # taking the line away removes those and leaves the rest alone.
            entry = self.mem["changed"].setdefault(label, {})
            mine = [t.strip() for t in (entry.get("tags_added") or "").split(",") if t.strip()]
            asked = []
            for t in tag_text.split(","):
                t = t.strip()
                if t and t not in asked and t != TAG and not t.startswith(TAG_ID):
                    asked.append(t)
            current = tags_of(actor)
            base = [t for t in current if t not in mine]
            added = [t for t in asked if t not in base]
            new_tags = base + added
            entry["tags_added"] = ", ".join(added)
            wanted["tags_added"] = True
            if current != new_tags:
                actor.tags = new_tags
                changed = True
        for key, value, line in block.rest(*(PLACE_KEYS + MODEL_KEYS + ("hidden", "hide"))):
            target, last = walk(actor, key)
            name, current = get_prop(target, last) if target is not None else (None, None)
            memo = "prop:" + key
            if name is not None:
                self.remember(actor, memo, as_text(current))
            real, old, new, problem = set_prop(actor, key, value, self.assets)
            if problem:
                self.report.problem("%s, line %d: %s." % (self.who(block), line, problem))
                if memo in self.mem["changed"].get(label, {}) and name is None:
                    del self.mem["changed"][label][memo]
                continue
            wanted[memo] = True
            if old != new:
                changed = True
        if changed:
            self.report.ok("%s \"%s\"." % ("Hid" if hide else "Changed", label))

    def put_back(self):
        """Things that were changed by a block that is gone now go back to how they were."""
        for label in list(self.mem["changed"]):
            entry = self.mem["changed"][label]
            wanted = self.wanted_changes.get(label.lower(), {})
            gone = [k for k in entry if k not in wanted]
            if not gone:
                continue
            actor = self.level.find(label)
            if actor is None:
                self.report.note("\"%s\" is no longer in the map, so it could not be put back the way it was." % label)
                del self.mem["changed"][label]
                continue
            gone.sort(key=lambda k: k != "model")        # the look first: it also puts a thing back where it stood
            for key in gone:
                old = entry[key]
                try:
                    if key == "model":
                        part, kind = mesh_part(actor)
                        if part is not None:
                            restore_model(part, json.loads(old), actor)
                    elif key == "at":
                        actor.set_actor_location(vec(numbers(old)), False, False)
                    elif key == "facing":
                        actor.set_actor_rotation(make_rot(numbers(old)), False)
                    elif key == "size":
                        actor.set_actor_scale3d(vec(numbers(old)))
                    elif key == "hidden":
                        actor.set_actor_hidden_in_game(yes_no(old) is True)
                    elif key == "solid":
                        actor.set_actor_enable_collision(True)
                    elif key == "tags_added":
                        mine = [t.strip() for t in old.split(",") if t.strip()]
                        actor.tags = [t for t in tags_of(actor) if t not in mine]
                    elif key.startswith("prop:"):
                        _, _, _, problem = set_prop(actor, key[5:], old, self.assets)
                        if problem:
                            self.report.note("\"%s\": could not put %s back (%s)." % (label, key[5:], problem))
                except Exception as e:
                    self.report.note("\"%s\": could not put %s back (%s)." % (label, key, str(e)[:100]))
                del entry[key]
            if not entry:
                del self.mem["changed"][label]
            self.report.ok("Put \"%s\" back the way it was (%s)." % (label, ", ".join(k.replace("prop:", "") for k in gone)))

    def clear_out(self):
        """Things this module added whose block is gone are removed."""
        for a in list(_eas().get_all_level_actors()):
            tags = tags_of(a)
            if TAG not in tags:
                continue
            ident = next((t[len(TAG_ID):] for t in tags if t.startswith(TAG_ID)), None)
            if ident is None or ident in self.wanted_ids:
                continue
            if not ident.startswith(slug(self.name) + "-"):
                continue                # belongs to another map's files (a sub-level): leave it
            label = actor_label(a)
            _eas().destroy_actor(a)
            self.report.ok("Removed \"%s\" (its block is gone from the files)." % label)
        for ident in [i for i in self.mem["added"] if i not in self.wanted_ids]:
            del self.mem["added"][ident]
            self.mem["tags"].pop(ident, None)

    def run(self, blocks):
        handlers = {"add": self.do_add, "spot": self.do_spot, "route": self.do_route, "light": self.do_light,
                    "sound": self.do_sound, "area": self.do_area, "ghosts": self.do_ghosts,
                    "change": self.do_change, "hide": lambda b: self.do_change(b, hide=True), "swap": self.do_swap}
        mine = set(v.lower() for v in self.mem["added"].values())
        names = [b.name.lower() for b in blocks]
        routes = tuple(b.name.lower() + " " for b in blocks if b.verb == "route")
        swaps = [b.name.strip().lower() for b in blocks if b.verb == "swap"]
        self.level.load_labels(lambda label: label.lower() in mine or label.lower() in names
                               or (routes and label.lower().startswith(routes) and label[-2:].isdigit())
                               or any(fnmatch.fnmatchcase(label.lower(), pattern) for pattern in swaps))
        for block in blocks:
            try:
                handlers[block.verb](block)
            except Exception:
                self.report.problem("%s: something went wrong inside the editor. The details are in the Output Log." % self.who(block))
                unreal.log_error("[GameEdits] %s\n%s" % (self.who(block), traceback.format_exc()))
        self.put_back()
        self.put_swaps_back()
        self.clear_out()


# ------------------------------------------------------------------------------------------------ kinds (Blueprint defaults)

def apply_kinds(blocks, memory, report, assets):
    wanted = {}
    for block in blocks:
        asset, problem = assets.find(block.name, ("Blueprint",))
        cls = thing_class(asset) if asset else None
        if problem or cls is None:
            report.problem("%s, [Kind %s]: %s." % (block.source, block.name, problem or "that is not a kind of thing with settings"))
            continue
        path = str(asset.get_path_name()).split(".")[0]
        cdo = unreal.get_default_object(cls)
        entry = memory["kinds"].setdefault(path, {})
        keep = wanted.setdefault(path, set())
        changed = False
        model = block.get("model")
        if model:
            part, kind = mesh_part(cdo)
            mesh, problem = assets.find(model, ("SkeletalMesh",) if kind == "skeletal" else ("StaticMesh",)) if part is not None else (None, "this kind of thing has no model to change")
            if problem:
                report.problem("%s, [Kind %s]: %s." % (block.source, block.name, problem))
            else:
                if "model" not in entry:
                    entry["model"] = json.dumps(model_state(part, kind))
                keep.add("model")
                before = part_mesh(part, kind)
                if kind == "skeletal":
                    did = put_character_model(cdo, part, mesh, block)
                else:
                    did = before != mesh
                    if did:
                        part.set_static_mesh(mesh)
                if did:
                    changed = True
                    report.ok("Every %s: now looks like %s." % (asset.get_name(), mesh.get_name()))
        for key, value, line in block.rest(*MODEL_KEYS):
            target, last = walk(cdo, key)
            name, current = get_prop(target, last) if target is not None else (None, None)
            if name is not None and key not in entry:
                entry[key] = as_text(current)
            real, old, new, problem = set_prop(cdo, key, value, assets)
            if problem:
                report.problem("%s, [Kind %s], line %d: %s." % (block.source, block.name, line, problem))
                if name is None:
                    entry.pop(key, None)
                continue
            keep.add(key)
            if old != new:
                changed = True
                report.ok("Every %s: %s is now %s (was %s)." % (asset.get_name(), last, new, old))
        if changed:
            finish_kind(asset, path)
    for path in list(memory["kinds"]):
        entry = memory["kinds"][path]
        gone = [k for k in entry if k not in wanted.get(path, ())]
        if not gone:
            continue
        asset = unreal.EditorAssetLibrary.load_asset(path)
        cls = thing_class(asset) if asset else None
        if cls is not None:
            cdo = unreal.get_default_object(cls)
            for key in gone:
                if key == "model":
                    part, kind = mesh_part(cdo)
                    if part is not None:
                        restore_model(part, json.loads(entry[key]))
                        report.ok("Every %s: has its old look back." % asset.get_name())
                    continue
                _, _, _, problem = set_prop(cdo, key, entry[key], assets)
                if problem:
                    report.note("%s: could not put %s back (%s)." % (asset.get_name(), key, problem))
                else:
                    report.ok("Every %s: %s is back to %s." % (asset.get_name(), key, entry[key]))
            finish_kind(asset, path)
        for key in gone:
            del entry[key]
        if not entry:
            del memory["kinds"][path]


def finish_kind(asset, path):
    try:
        unreal.DPBlueprintGraphTools.compile_with_report(asset)
    except Exception:
        try:
            unreal.BlueprintEditorLibrary.compile_blueprint(asset)
        except Exception:
            pass
    unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)


# ------------------------------------------------------------------------------------------------ settings

SETTING_NAME = re.compile(r"^[A-Za-z][A-Za-z0-9_.]*$")
INI_START = "; >>> Game Edits settings: written from GameEdits/Settings.txt. Change them there, not here."
INI_END = "; <<< Game Edits settings"


def read_setting(name):
    for getter in ("get_console_variable_string_value", "get_console_variable_float_value"):
        try:
            value = getattr(unreal.SystemLibrary, getter)(name)
            if isinstance(value, float):
                return repr(int(value)) if value.is_integer() else repr(round(value, 4))
            return str(value)
        except Exception:
            continue
    return None


def apply_settings(settings, memory, report, force=False):
    """settings: [(name, value, source, line)]. Sets them in the open editor and keeps them in Config/DefaultEngine.ini."""
    wanted = {}
    for name, value, source, line in settings:
        value = re.sub(r"[|;\r\n\"]", "", value).strip()
        if not SETTING_NAME.match(name) or "." not in name:
            report.problem("%s, line %d: \"%s\" is not a setting name. Settings look like DP.WheelHoldSeconds." % (source, line, name))
            continue
        if value == "":
            report.problem("%s, line %d: %s has no value after the = sign." % (source, line, name))
            continue
        b = yes_no(value)
        if b is not None and not numbers(value):
            value = "1" if b else "0"
        wanted[name] = value
    mem = memory["settings"]
    world = None
    try:
        world = _world()
    except Exception:
        pass
    for name, value in wanted.items():
        entry = mem.get(name)
        if entry is None:
            entry = mem[name] = {"before": read_setting(name), "value": None}
        if entry.get("value") != value or force:
            unreal.SystemLibrary.execute_console_command(world, "%s %s" % (name, value))
            if entry.get("value") != value:
                report.ok("Setting %s is now %s%s." % (name, value, " (was %s)" % entry["before"] if entry.get("before") not in (None, "") else ""))
            entry["value"] = value
    for name in [n for n in mem if n not in wanted]:
        before = mem[name].get("before")
        if before not in (None, ""):
            unreal.SystemLibrary.execute_console_command(world, "%s %s" % (name, before))
            report.ok("Setting %s is back to %s." % (name, before))
        else:
            report.ok("Setting %s is no longer set here. It goes back to normal the next time the editor starts." % name)
        del mem[name]
    write_ini(wanted, report)


def write_ini(wanted, report):
    """Keeps the settings in Config/DefaultEngine.ini too, so they also apply when the game is started outside the editor."""
    try:
        raw = ""
        if os.path.isfile(ENGINE_INI):
            with open(ENGINE_INI, "r", encoding="utf-8", errors="replace", newline="") as f:
                raw = f.read()
        eol = "\r\n" if "\r\n" in raw else "\n"
        text = raw.replace("\r\n", "\n")
        pattern = re.compile(r"\r?\n?" + re.escape(INI_START) + r".*?" + re.escape(INI_END) + r"[ \t]*\r?\n?", re.S)
        base = pattern.sub("\n", text).rstrip("\r\n")
        block = ""
        if wanted:
            block = "\n\n" + INI_START + "\n[ConsoleVariables]\n" + "\n".join("%s=%s" % (k, wanted[k]) for k in sorted(wanted)) + "\n" + INI_END
        new = base + block + "\n"
        if new != text and (wanted or INI_START in text):
            tmp = ENGINE_INI + ".tmp"
            with open(tmp, "w", encoding="utf-8", newline="") as f:
                f.write(new.replace("\n", eol))
            os.replace(tmp, ENGINE_INI)
    except Exception as e:
        report.note("The settings work in the editor, but could not be written to Config/DefaultEngine.ini (%s)." % str(e)[:100])


# ------------------------------------------------------------------------------------------------ dropped-in files

def import_file(path, dest, name, options=None):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", path)
    task.set_editor_property("destination_path", dest)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    if options is not None:
        task.set_editor_property("options", options)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    return [str(p) for p in task.get_editor_property("imported_object_paths")]


def stamp_of(path):
    s = os.stat(path)
    return "%d-%d" % (int(s.st_mtime), s.st_size)


def import_sounds(memory, report):
    seen = memory["files"]
    if not os.path.isdir(SOUNDS):
        return
    for folder in sorted(os.listdir(SOUNDS)):
        kind = SOUND_KINDS.get(folder.lower())
        full = os.path.join(SOUNDS, folder)
        if not os.path.isdir(full):
            continue
        if not kind:
            report.note("Sounds/%s is not a folder I use. Sounds go in Effects, Ambience or Music." % folder)
            continue
        dest, prefix, loops = kind
        for f in sorted(os.listdir(full)):
            base, ext = os.path.splitext(f)
            path = os.path.join(full, f)
            if ext.lower() not in SOUND_FILES or not os.path.isfile(path):
                continue
            key, stamp = shown(path), stamp_of(path)
            if seen.get(key) == stamp:
                continue
            clean = re.sub(r"[^A-Za-z0-9_]", "_", base)
            name = clean if clean.lower().startswith((prefix.lower(), "sting_")) else prefix + clean
            try:
                existed = unreal.EditorAssetLibrary.does_asset_exist(dest + "/" + name)
                got = import_file(path, dest, name)
                if not got:
                    report.problem("%s: Unreal would not import this sound. WAV files work best." % key)
                    continue
                if loops and not name.lower().startswith("sting_"):
                    wave = unreal.EditorAssetLibrary.load_asset(dest + "/" + name)
                    if isinstance(wave, unreal.SoundWave) and not wave.get_editor_property("looping"):
                        wave.set_editor_property("looping", True)
                        unreal.EditorAssetLibrary.save_asset(dest + "/" + name, only_if_is_dirty=False)
                seen[key] = stamp
                report.ok("Sound %s %s from %s." % (name, "replaced" if existed else "added", key), changed=False)
            except Exception as e:
                report.problem("%s: could not be imported (%s)." % (key, str(e)[:120]))


def model_files():
    """Every model file in GameEdits/Models and one level of folders inside it: [(path, sub folder or "")]."""
    out = []
    for f in sorted(os.listdir(MODELS)):
        path = os.path.join(MODELS, f)
        if os.path.isdir(path):
            out += [(os.path.join(path, g), f) for g in sorted(os.listdir(path)) if os.path.isfile(os.path.join(path, g))]
        elif os.path.isfile(path):
            out.append((path, ""))
    return [(p, sub) for p, sub in out if os.path.splitext(p)[1].lower() in MODEL_FILES]


def make_solid(mesh, path):
    """A model that comes in with no shape to bump into gets one: its own surface."""
    try:
        setup = mesh.get_editor_property("body_setup")
        if setup is not None and setup.get_editor_property("collision_trace_flag") != unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE:
            setup.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
            unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
    except Exception:
        unreal.log_warning("[GameEdits] could not make %s solid:\n%s" % (path, traceback.format_exc()))


def import_models(memory, report, assets):
    seen = memory["files"]
    if not os.path.isdir(MODELS):
        return
    ready = {}
    for path, sub in model_files():
        base, ext = os.path.splitext(os.path.basename(path))
        key, stamp = shown(path), stamp_of(path)
        if seen.get(key) == stamp:
            continue
        name = re.sub(r"[^A-Za-z0-9_]", "_", base)
        mesh_name = name if name.lower().startswith("sm_") else "SM_" + name
        dest = MODEL_DEST + "/" + (re.sub(r"[^A-Za-z0-9_]", "_", sub) + "/" if sub else "") + name
        try:
            options = None
            if ext.lower() == ".fbx":
                options = unreal.FbxImportUI()
                options.set_editor_property("import_mesh", True)
                options.set_editor_property("import_as_skeletal", False)
                options.set_editor_property("import_materials", True)
                options.set_editor_property("import_textures", True)
                options.set_editor_property("import_animations", False)
                options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
                options.get_editor_property("static_mesh_import_data").set_editor_property("combine_meshes", True)
            got = import_file(path, dest, mesh_name, options)
            meshes = [g.split(".")[0] for g in got if isinstance(unreal.EditorAssetLibrary.load_asset(g.split(".")[0]), unreal.StaticMesh)]
            if not meshes:
                # some importers do not say what they made: look in the folder the model was sent to
                try:
                    listed = [str(a).split(".")[0] for a in unreal.EditorAssetLibrary.list_assets(dest, recursive=True, include_folder=False)]
                    meshes = [a for a in listed if isinstance(unreal.EditorAssetLibrary.load_asset(a), unreal.StaticMesh)]
                except Exception:
                    meshes = []
            if not meshes:
                report.problem("%s: Unreal took the file but no model came out yet. Choose Tools > Game Edits > Apply my edits now "
                               "to try once more. FBX and GLB files work best." % key)
                continue
            wanted = dest + "/" + mesh_name
            if wanted not in meshes and len(meshes) == 1 and not unreal.EditorAssetLibrary.does_asset_exist(wanted):
                # some importers name the model after what is inside the file: give it the file's name
                if unreal.EditorAssetLibrary.rename_asset(meshes[0], wanted):
                    meshes = [wanted]
            for m in meshes:
                make_solid(unreal.EditorAssetLibrary.load_asset(m), m)
            seen[key] = stamp
            assets.index = None
            if sub:
                ready.setdefault(sub, []).append(name)
            else:
                report.ok("Model %s is ready. Use it with: thing = %s" % (mesh_name, name), changed=False)
        except Exception as e:
            report.problem("%s: could not be imported (%s)." % (key, str(e)[:120]))
    for sub in sorted(ready):
        names = ready[sub]
        report.ok("%d model%s from Models/%s %s ready (%s%s)." % (
            len(names), "" if len(names) == 1 else "s", sub, "is" if len(names) == 1 else "are",
            ", ".join(names[:4]), " and more" if len(names) > 4 else ""), changed=False)


# ------------------------------------------------------------------------------------------------ the lists

def write_lists(assets, level=None, name=""):
    """Writes the look-up lists the person copies names from."""
    try:
        things = assets.everything()
        groups = (("MODELS (thing = ..., model = ...)", ("StaticMesh",)), ("PEOPLE, GHOSTS AND WORKING THINGS (thing = ..., ghost = ..., [Kind ...])", ("Blueprint",)),
                  ("CHARACTER MODELS (model = ...)", ("SkeletalMesh",)), ("ANIMATIONS (Idle Animation = ...)", ("AnimSequence",)),
                  ("SOUNDS (sound = ...)", ("SoundWave", "SoundCue", "MetaSoundSource")))
        lines = ["Things you can use by name. Written by Game Edits on %s." % time.strftime("%d %B %Y, %H:%M"),
                 "Use the short name on the left. If two things share a name, use the full path on the right.", ""]
        for title, kinds in groups:
            rows = [t for t in things if t[2] in kinds]
            lines += [title, "-" * len(title)] + ["  %-44s %s" % (t[0], t[1]) for t in rows] + [""]
        write_file(os.path.join(LISTS, "Things I can add.txt"), "\n".join(lines))
    except Exception:
        unreal.log_warning("[GameEdits] could not write the list of things:\n" + traceback.format_exc())
    try:
        found = []
        for folder, _, files in os.walk(os.path.join(PROJECT_DIR, "Source")):
            for f in files:
                if f.endswith(".cpp"):
                    text = read_file(os.path.join(folder, f))
                    for m in re.finditer(r'TAutoConsoleVariable<\s*(\w+)\s*>\s*\w+\s*\(\s*TEXT\("([^"]+)"\)\s*,\s*([^,]+?)\s*,\s*((?:\s*TEXT\("(?:[^"\\]|\\.)*"\)\s*)+)', text):
                        helps = " ".join(re.findall(r'TEXT\("((?:[^"\\]|\\.)*)"\)', m.group(4)))
                        default = m.group(3).replace("TEXT(", "").strip(' ")').rstrip("f").rstrip(".") or m.group(3)
                        found.append((m.group(2), default, helps.replace('\\"', '"').replace("\\n", " ")))
        if found:
            lines = ["Settings you can put in Settings.txt. Written by Game Edits on %s." % time.strftime("%d %B %Y, %H:%M"),
                     "Copy a name, then write it in Settings.txt like this:   DP.WheelHoldSeconds = 1.25", ""]
            for n, d, h in sorted(found):
                lines += ["%s    (normally %s)" % (n, d), "    " + h, ""]
            write_file(os.path.join(LISTS, "Settings I can change.txt"), "\n".join(lines))
    except Exception:
        unreal.log_warning("[GameEdits] could not write the list of settings:\n" + traceback.format_exc())
    if level is not None and name:
        try:
            rows = {}
            for a in level.actors:
                label = actor_label(a)
                if label:
                    loc = a.get_actor_location()
                    rows[label] = (str(a.get_class().get_name()), "%d, %d, %d" % (loc.x, loc.y, loc.z), TAG in tags_of(a))
            for key, d in level._load_descs().items():
                label = str(d.label)
                if label not in rows:
                    b = d.bounds
                    try:
                        kind = str(d.native_class.get_name())
                    except Exception:
                        kind = ""
                    rows[label] = (kind, "%d, %d, %d" % ((b.min.x + b.max.x) / 2, (b.min.y + b.max.y) / 2, (b.min.z + b.max.z) / 2), False)
            lines = ["Everything in the map %s, by the name to use in [Change ...] and [Hide ...] blocks." % name,
                     "Written by Game Edits on %s. The numbers are where it is: left-right, forward-back, height." % time.strftime("%d %B %Y, %H:%M"),
                     "A star (*) marks things added by your Game Edits files: change those in their own block.", ""]
            for label in sorted(rows, key=lambda s: s.lower()):
                kind, at, mine = rows[label]
                lines.append("%s %-48s at %-26s %s" % ("*" if mine else " ", label, at, kind))
            write_file(os.path.join(LISTS, "Map %s.txt" % name), "\n".join(lines) + "\n")
        except Exception:
            unreal.log_warning("[GameEdits] could not write the map list:\n" + traceback.format_exc())


# ------------------------------------------------------------------------------------------------ the whole pass

_assets = Assets()
_state = {"signature": None, "pending": None, "map": None, "since": 0.0, "auto": True, "busy": False, "last_report": None, "started": False}


def signature():
    """Changes whenever any file the person owns in GameEdits changes."""
    out = []
    for folder, dirs, files in os.walk(ROOT):
        dirs[:] = [d for d in dirs if d not in ("Lists", "_memory")]
        for f in files:
            if f in ("Results.txt",) or f.endswith(".tmp"):
                continue
            path = os.path.join(folder, f)
            try:
                s = os.stat(path)
                out.append((shown(path), int(s.st_mtime), s.st_size))
            except OSError:
                pass
    return tuple(sorted(out))


def gather(name):
    """Reads every text file. Returns (settings, kind blocks, map blocks, problems, auto apply, other maps with edits)."""
    settings, kinds, blocks, problems, auto = [], [], [], [], True
    for path in text_files(ROOT):
        if os.path.basename(path).lower() in ("start here.txt", "results.txt"):
            continue
        s, b, p = parse_text(read_file(path), shown(path))
        problems += p
        for key, value, line in s:
            if squash(key) in ("autoapply", "applybyitself"):
                auto = yes_no(value) is not False
            else:
                settings.append((key, value, shown(path), line))
        for block in b:
            if block.verb == "kind":
                kinds.append(block)
            else:
                problems.append("%s, [%s]: blocks that put things in a map go in a file inside Maps/<map name>/, not here."
                                % (block.source, block.name))
    waiting = []
    if os.path.isdir(MAPS):
        for folder in sorted(os.listdir(MAPS)):
            full = os.path.join(MAPS, folder)
            if not os.path.isdir(full):
                continue
            mine = squash(folder) == squash(name)
            for path in text_files(full):
                s, b, p = parse_text(read_file(path), shown(path))
                if not mine:
                    if any(x.verb in MAP_VERBS for x in b):
                        waiting.append(folder)
                    kinds += [x for x in b if x.verb == "kind"]
                    continue
                problems += p
                for key, value, line in s:
                    problems.append("%s, line %d: \"%s = ...\" is not inside a block. Put a line like [Add Something] above it." % (shown(path), line, key))
                kinds += [x for x in b if x.verb == "kind"]
                blocks += [x for x in b if x.verb in MAP_VERBS]
    return settings, kinds, blocks, problems, auto, sorted(set(waiting))


def dirty_packages():
    try:
        u = unreal.EditorLoadingAndSavingUtils
        return set(str(p.get_name()) for p in list(u.get_dirty_content_packages()) + list(u.get_dirty_map_packages()))
    except Exception:
        return set()


def apply_all(reason="a file changed", lists=False):
    """Applies everything for the map that is open. Returns the Report, or None if the game is playing."""
    if playing() or _state["busy"]:
        return None
    _state["busy"] = True
    report = Report()
    name = map_name()
    try:
        os.makedirs(ROOT, exist_ok=True)
        memory = load_memory()
        dirty_before = dirty_packages()
        settings, kinds, blocks, problems, auto, waiting = gather(name)
        _state["auto"] = auto
        for p in problems:
            report.problem(p)
        import_sounds(memory, report)
        import_models(memory, report, _assets)
        apply_settings(settings, memory, report, force=not _state["started"])
        apply_kinds(kinds, memory, report, _assets)
        applier = None
        has_folder = name and any(squash(f) == squash(name) for f in (os.listdir(MAPS) if os.path.isdir(MAPS) else []))
        if name and (blocks or has_folder or name in memory["maps"]):
            applier = MapApplier(name, memory, report, _assets)
            applier.run(blocks)
        for other in waiting:
            report.note("The edits in Maps/%s wait until that map is open in the editor." % other)
        if name and not has_folder:
            report.note("The open map is called %s. To edit it, make the folder GameEdits/Maps/%s and put a text file in it." % (name, name))
        if report.changed:
            if dirty_before:
                report.note("Not saved yet, because the editor already had unsaved changes. Press Ctrl+Shift+S in the editor to save everything.")
            else:
                try:
                    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
                    report.note("The changes were saved.")
                except Exception:
                    report.note("The changes could not be saved automatically. Press Ctrl+Shift+S in the editor.")
        save_memory(memory)
        if lists or not os.path.isfile(os.path.join(LISTS, "Things I can add.txt")) or (
                name and not os.path.isfile(os.path.join(LISTS, "Map %s.txt" % name))) or (applier is not None and report.changed):
            write_lists(_assets, Level() if name else None, name)
    except Exception:
        report.problem("Game Edits stopped half way because of an error inside the editor. The details are in the Output Log.")
        unreal.log_error("[GameEdits] " + traceback.format_exc())
    finally:
        _state["busy"] = False
        _state["started"] = True
    try:
        write_file(RESULTS, report.text(name))
    except Exception:
        pass
    _state["last_report"] = report
    unreal.log("[GameEdits] applied (%s): %d done, %d problems" % (reason, len(report.done), len(report.problems)))
    for p in report.problems:
        unreal.log_warning("[GameEdits] " + p)
    return report


def still_loading():
    """True while the editor is still finding the project's files after opening (names would be missing)."""
    try:
        return bool(unreal.AssetRegistryHelpers.get_asset_registry().is_loading_assets())
    except Exception:
        return False


def tick(delta_seconds):
    """Called by init_unreal.py on every editor frame. Cheap: it only looks at the folder once a second."""
    _state["since"] += delta_seconds
    if _state["since"] < POLL_SECONDS:
        return
    _state["since"] = 0.0
    if not os.path.isdir(ROOT) or playing() or still_loading():
        return
    now, name = signature(), map_name()
    if _state["signature"] is None and _state["map"] is None:
        _state["signature"], _state["map"] = now, name
        _state["auto"] = gather(name)[4]
        if _state["auto"]:
            apply_all("the editor opened")
        return
    if name != _state["map"]:
        _state["map"] = name
        if _state["auto"]:
            apply_all("the map %s was opened" % name)
        return
    if now != _state["signature"]:
        if _state["pending"] != now:
            _state["pending"] = now           # wait one more look so a file that is still being saved is not read half-written
            return
        _state["signature"], _state["pending"] = now, None
        _state["auto"] = gather(name)[4]
        if _state["auto"]:
            apply_all("a file changed")


# ------------------------------------------------------------------------------------------------ the editor menu

def say(title, text):
    try:
        unreal.EditorDialog.show_message(title, text, unreal.AppMsgType.OK)
    except Exception:
        unreal.log("[GameEdits] %s: %s" % (title, text))


def menu_apply():
    if playing():
        say("Game Edits", "The game is playing. Stop it first, then try again.")
        return
    report = apply_all("you asked", lists=True)
    if report is None:
        return
    _state["signature"] = signature()
    summary = "%d done, %d problems." % (len(report.done), len(report.problems))
    if report.problems:
        summary += "\n\n" + "\n".join("! " + p for p in report.problems[:6])
    say("Game Edits", summary + "\n\nThe full list is in GameEdits/Results.txt.")


def menu_open_folder():
    os.makedirs(ROOT, exist_ok=True)
    try:
        os.startfile(ROOT)
    except Exception:
        say("Game Edits", "The folder is here:\n" + ROOT)


def menu_open_results():
    try:
        os.startfile(RESULTS)
    except Exception:
        say("Game Edits", "The results are here:\n" + RESULTS)


def changeable(obj):
    """The simple settings a thing has, with their values now: [(name, value as text)]. Used for the look-up file."""
    out = []
    skip = ("tags", "hidden", "root_component", "instigator", "owner", "pivot_offset", "relative_location", "relative_rotation", "relative_scale3d")
    try:
        for name in sorted(dir(type(obj))):
            if name.startswith("_") or name in skip or callable(getattr(type(obj), name, None)):
                continue
            try:
                value = obj.get_editor_property(name)
            except Exception:
                continue
            simple = isinstance(value, (bool, int, float, str, unreal.Name, unreal.Vector, unreal.Rotator, unreal.LinearColor, unreal.EnumBase))
            if simple or (value is not None and isinstance(value, unreal.Object) and str(value.get_path_name()).startswith("/Game")):
                out.append((name, as_text(value)))
    except Exception:
        pass
    return out[:120]


def menu_where():
    """Writes where the camera is, and what is selected, as ready-to-copy lines."""
    lines = ["Written by Game Edits on %s. Map: %s" % (time.strftime("%d %B %Y, %H:%M:%S"), map_name()), ""]
    try:
        info = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_level_viewport_camera_info()
        if info:
            loc, rot = info[0], info[1]
            lines += ["WHERE THE CAMERA IS", "  at = %d, %d, %d" % (loc.x, loc.y, loc.z), "  facing = %d" % rot.yaw, ""]
            ground = Level().ground(loc.x, loc.y)
            if ground is not None:
                lines += ["  The ground under the camera is at height %d, so on the ground here is:" % ground, "  at = %d, %d, %d" % (loc.x, loc.y, ground), ""]
    except Exception:
        pass
    try:
        picked = list(_eas().get_selected_level_actors())
        if picked:
            lines += ["WHAT IS SELECTED (ready to copy into a file in Maps/%s)" % map_name(), ""]
        for a in picked:
            loc, rot, size = a.get_actor_location(), a.get_actor_rotation(), a.get_actor_scale3d()
            lines += ["[Change %s]" % actor_label(a), "at = %d, %d, %d" % (loc.x, loc.y, loc.z), "facing = %d" % rot.yaw,
                      "size = %s" % (round(size.x, 2) if size.x == size.y == size.z else "%s, %s, %s" % (round(size.x, 2), round(size.y, 2), round(size.z, 2)))]
            more = changeable(a)
            if more:
                lines += ["# Other things you can change on it (delete the lines you don't need):"] + ["# %s = %s" % m for m in more]
            lines.append("")
    except Exception:
        pass
    path = os.path.join(LISTS, "Where I am.txt")
    write_file(path, "\n".join(lines) + "\n")
    try:
        os.startfile(path)
    except Exception:
        say("Game Edits", "Written to:\n" + path)


def menu_lists():
    name = map_name()
    _assets.index = None
    write_lists(_assets, Level() if name else None, name)
    say("Game Edits", "The lists in GameEdits/Lists are up to date.")


def add_menu():
    menus = unreal.ToolMenus.get()
    main = menus.find_menu("LevelEditor.MainMenu")
    if not main:
        return
    menu = main.add_sub_menu(main.get_name(), "GameEdits", "GameEdits", "Game Edits")
    entries = (
        ("Apply", "Apply my edits now", "Reads the GameEdits folder and applies it to the map that is open.", "menu_apply"),
        ("Folder", "Open the GameEdits folder", "Opens the folder with your text files.", "menu_open_folder"),
        ("Results", "Show what happened last time", "Opens Results.txt.", "menu_open_results"),
        ("Where", "Where am I? What did I select?", "Writes the camera's position and the selected things as lines you can copy.", "menu_where"),
        ("Lists", "Refresh the lists of names", "Rewrites the lists of things, sounds, settings and what is in this map.", "menu_lists"),
    )
    for key, label, tip, function in entries:
        entry = unreal.ToolMenuEntry(name="GameEdits" + key, type=unreal.MultiBlockType.MENU_ENTRY)
        entry.set_label(label)
        entry.set_tool_tip(tip)
        entry.set_string_command(unreal.ToolMenuStringCommandType.PYTHON, "", "import game_edits; game_edits.%s()" % function)
        menu.add_menu_entry("GameEdits", entry)
    menus.refresh_all_menu_widgets()


def start():
    """Called once by init_unreal.py when the editor opens."""
    os.makedirs(ROOT, exist_ok=True)
    try:
        add_menu()
    except Exception:
        unreal.log_warning("[GameEdits] the Game Edits menu could not be added:\n" + traceback.format_exc())
    unreal.log("[GameEdits] Watching " + ROOT)
