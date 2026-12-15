"""A small stand-in for Unreal's `unreal` Python module, so the logic of Content/Python/game_edits.py can be run
outside the editor (see run_tests.py). It only imitates the calls game_edits makes. It proves the reading, matching,
undo and bookkeeping logic; it cannot prove that the real editor accepts each call."""
import math
import os

PROJECT = {"dir": "", "map": "TestMap", "playing": False, "console": [], "cvars": {}, "dirty": [], "saved": 0,
           "assets": {}, "imports": [], "dialogs": []}


class Paths(object):
    @staticmethod
    def project_dir(): return PROJECT["dir"]
    @staticmethod
    def convert_relative_path_to_full(p): return p


class Vector(object):
    def __init__(self, x=0.0, y=0.0, z=0.0): self.x, self.y, self.z = float(x), float(y), float(z)
    def __eq__(self, o): return isinstance(o, Vector) and (self.x, self.y, self.z) == (o.x, o.y, o.z)


class Rotator(object):
    def __init__(self, roll=0.0, pitch=0.0, yaw=0.0): self.roll, self.pitch, self.yaw = float(roll), float(pitch), float(yaw)


class LinearColor(object):
    def __init__(self, r=0.0, g=0.0, b=0.0, a=1.0): self.r, self.g, self.b, self.a = r, g, b, a


class Color(object):
    def __init__(self, b=0, g=0, r=0, a=255): self.b, self.g, self.r, self.a = b, g, r, a


class Name(str): pass
class Text(str): pass
class Array(list): pass


class EnumBase(object):
    def __init__(self, name): self.name = name


class DPZone(EnumBase): pass
for _n in ("SCHOOL_AREA", "NASTY_BURGER_AREA", "PARK", "EAST_SIDE"):
    setattr(DPZone, _n, DPZone(_n))


class Object(object):
    _props = {}
    def __init__(self):
        self.props = dict((k, (list(v) if isinstance(v, list) else v)) for k, v in self._all_props().items())
        self._path = ""
    @classmethod
    def _all_props(cls):
        out = {}
        for c in reversed(cls.__mro__):
            out.update(getattr(c, "_props", {}))
        return out
    def get_editor_property(self, n):
        if n not in self.props: raise Exception("no property " + n)
        return self.props[n]
    def set_editor_property(self, n, v):
        if n not in self.props: raise Exception("no property " + n)
        cur = self.props[n]
        if isinstance(cur, bool) and not isinstance(v, bool): raise TypeError("bool wanted")
        if isinstance(cur, (int, float)) and not isinstance(cur, bool) and not isinstance(v, (int, float)): raise TypeError("number wanted")
        if n == "ghost_class" and not isinstance(v, Class): raise TypeError("class wanted")
        self.props[n] = v
    def get_name(self): return self._path.split("/")[-1]
    def get_path_name(self): return self._path + "." + self.get_name() if self._path else "obj"
    def get_class(self): return type(self)


class Class(Object):
    def __init__(self, bp): Object.__init__(self); self.bp = bp
    def get_name(self): return self.bp.get_name() + "_C"
    def get_path_name(self): return self.bp._path + "." + self.get_name()


class Box(object):
    def __init__(self, low, high): self.min, self.max = Vector(*low), Vector(*high)


class BodySetup(Object): _props = {"collision_trace_flag": "default"}
class CollisionTraceFlag(object): CTF_USE_COMPLEX_AS_SIMPLE = "complex as simple"


class StaticMesh(Object):
    """A model. box is the smallest box around it: (low corner, high corner). The engine's cube is 100 across."""
    def __init__(self, box=((-50, -50, -50), (50, 50, 50))):
        Object.__init__(self); self.box = box; self.props["body_setup"] = BodySetup()
    def get_bounding_box(self): return Box(*self.box)
class Skeleton(Object): pass
class SkeletalMesh(Object):
    def __init__(self, skeleton=None): Object.__init__(self); self.props["skeleton"] = skeleton
class AnimSequence(Object): pass
class SoundWave(Object): _props = {"looping": False}
class SoundCue(Object): pass


class Blueprint(Object):
    def __init__(self, defaults=None):
        Object.__init__(self)
        self.cls = Class(self)
        self.cdo = Object(); self.cdo.props = dict(defaults or {})
    def generated_class(self): return self.cls


class Component(Object): pass


class BoxComponent(Component):
    def __init__(self): Component.__init__(self); self.extent = Vector(32, 32, 32)
    def set_box_extent(self, v): self.extent = v
    def get_unscaled_box_extent(self): return self.extent


class StaticMeshComponent(Component):
    _props = {"static_mesh": None, "cast_shadow": True, "override_materials": []}
    def set_static_mesh(self, m): self.props["static_mesh"] = m


class SkeletalMeshComponent(Component):
    _props = {"override_materials": [], "anim_class": None}
    def __init__(self):
        Component.__init__(self); self.mesh = None
        self.props.update({"relative_location": Vector(), "relative_scale3d": Vector(1, 1, 1), "relative_rotation": Rotator()})
    def get_skeletal_mesh_asset(self): return self.mesh
    def set_skeletal_mesh_asset(self, m): self.mesh = m


class CapsuleComponent(Component):
    def __init__(self, half=88.0): Component.__init__(self); self.half = half
    def get_unscaled_capsule_half_height(self): return self.half


class SoundAttenuationSettings(Object):
    _props = {"falloff_distance": 3600.0, "attenuation_shape_extents": None}


class AudioComponent(Component):
    _props = {"sound": None, "override_attenuation": False, "volume_multiplier": 1.0, "attenuation_overrides": None}
    def __init__(self): Component.__init__(self); self.props["attenuation_overrides"] = SoundAttenuationSettings()
    def set_sound(self, s): self.props["sound"] = s


class PointLightComponent(Component):
    _props = {"intensity": 5000.0, "attenuation_radius": 1000.0}
    def set_intensity(self, v): self.props["intensity"] = v
    def set_attenuation_radius(self, v): self.props["attenuation_radius"] = v
    def set_light_color(self, c, srgb): self.color = c


class ComponentMobility(object): MOVABLE = "movable"
class _Root(object):
    def set_mobility(self, m): self.mobility = m


class _NativeClass(object):
    """What get_class() gives for a built-in actor: an object with a name, not the Python type itself."""
    def __init__(self, t): self.t = t
    def get_name(self): return self.t.__name__
    def __eq__(self, o): return isinstance(o, _NativeClass) and o.t is self.t


class Actor(Object):
    _props = {"hidden": False, "is_spatially_loaded": True}
    _count = [0]
    def __init__(self):
        Object.__init__(self)
        Actor._count[0] += 1
        self._uname = "%s_%d" % (type(self).__name__, Actor._count[0])
        self.label, self.tags, self.loc, self.rot, self.scale = "", [], Vector(), Rotator(), Vector(1, 1, 1)
        self.collision, self.folder, self.root_component, self.cls_override = True, "", _Root(), None
    def get_name(self): return self._uname
    def get_actor_label(self): return self.label
    def set_actor_label(self, l): self.label = l
    def set_folder_path(self, p): self.folder = p
    def get_actor_location(self): return self.loc
    def set_actor_location(self, v, sweep, teleport): self.loc = v
    def get_actor_rotation(self): return self.rot
    def set_actor_rotation(self, r, teleport): self.rot = r
    def get_actor_scale3d(self): return self.scale
    def set_actor_scale3d(self, v): self.scale = v
    def set_actor_hidden_in_game(self, b): self.props["hidden"] = b
    def get_actor_enable_collision(self): return self.collision
    def set_actor_enable_collision(self, b): self.collision = b
    def get_class(self): return self.cls_override or _NativeClass(type(self))
    def get_component_by_class(self, c):
        for v in vars(self).values():
            if isinstance(v, c): return v
        return None


class StaticMeshActor(Actor):
    def __init__(self): Actor.__init__(self); self.static_mesh_component = StaticMeshComponent()
class SkeletalMeshActor(Actor):
    def __init__(self): Actor.__init__(self); self.skeletal_mesh_component = SkeletalMeshComponent()
class Character(Actor):
    """A person: a body model on a capsule, the way the game's DPStoryNPC and DPCitizen are built."""
    def __init__(self):
        Actor.__init__(self); self.props["mesh"] = SkeletalMeshComponent(); self.props["capsule_component"] = CapsuleComponent()
        self.props["idle_animation"] = None
class TargetPoint(Actor): pass
class PointLight(Actor):
    def __init__(self): Actor.__init__(self); self.light = PointLightComponent()
class AmbientSound(Actor):
    def __init__(self): Actor.__init__(self); self.audio = AudioComponent()
class DPAmbienceArea(Actor):
    _props = {"sound_name": "", "only_during_missions": [], "mute_music": False, "priority": 0}
    def __init__(self): Actor.__init__(self); self.props["box"] = BoxComponent()
class DPGhostSpawnArea(Actor):
    _props = {"zone": DPZone.SCHOOL_AREA, "ghost_class": None, "max_ghosts": 4, "respawn_delay": 20.0, "spawn_height_above_ground": 150.0}
    def __init__(self): Actor.__init__(self); self.props["area"] = BoxComponent()
class DPSkulkerBoss(Actor):
    _props = {"leash_radius": 2600.0, "fight_tag": Name("M10_Skulker"), "max_health": 100.0}


LEVEL = []


class EditorActorSubsystem(object):
    def get_all_level_actors(self): return list(LEVEL)
    def get_selected_level_actors(self): return []
    def spawn_actor_from_class(self, cls, loc, rot):
        if isinstance(cls, Class):
            a = Actor(); a.cls_override = cls; a.props.update(cls.bp.cdo.props); a.tags = ["Enemy"]
        else:
            a = cls()
        a.loc, a.rot = loc, rot
        LEVEL.append(a)
        return a
    def destroy_actor(self, a): LEVEL.remove(a)


class LevelEditorSubsystem(object):
    def is_in_play_in_editor(self): return PROJECT["playing"]


class _World(object):
    def get_name(self): return PROJECT["map"]


class UnrealEditorSubsystem(object):
    def get_editor_world(self): return _World()
    def get_level_viewport_camera_info(self): return (Vector(1, 2, 3), Rotator(yaw=90))


_subsystems = {}
def get_editor_subsystem(cls): return _subsystems.setdefault(cls, cls())
def get_default_object(cls): return cls.bp.cdo


class _AssetClassPath(object):
    def __init__(self, n): self.asset_name = n
class _AssetData(object):
    def __init__(self, path, obj):
        self.asset_name, self.package_name = path.split("/")[-1], path
        self.asset_class_path = _AssetClassPath(type(obj).__name__)
class _Registry(object):
    def get_assets_by_path(self, path, recursive=True): return [_AssetData(p, o) for p, o in sorted(PROJECT["assets"].items())]
class AssetRegistryHelpers(object):
    @staticmethod
    def get_asset_registry(): return _Registry()


def add_asset(path, obj):
    obj._path = path
    PROJECT["assets"][path] = obj
    return obj


class EditorAssetLibrary(object):
    @staticmethod
    def load_asset(p): return PROJECT["assets"].get(p.split(".")[0])
    @staticmethod
    def does_asset_exist(p): return p in PROJECT["assets"]
    @staticmethod
    def save_asset(p, only_if_is_dirty=True): return True
    @staticmethod
    def save_loaded_asset(a): return True
    @staticmethod
    def list_assets(folder, recursive=True, include_folder=False):
        return [p + "." + p.split("/")[-1] for p in sorted(PROJECT["assets"]) if p.startswith(folder.rstrip("/") + "/")]
    @staticmethod
    def rename_asset(old, new):
        obj = PROJECT["assets"].pop(old, None)
        if obj is None: return False
        add_asset(new, obj); return True


class _Dirty(object):
    def __init__(self, n): self.n = n
    def get_name(self): return self.n
class EditorLoadingAndSavingUtils(object):
    @staticmethod
    def get_dirty_content_packages(): return [_Dirty(n) for n in PROJECT["dirty"]]
    @staticmethod
    def get_dirty_map_packages(): return []
    @staticmethod
    def save_dirty_packages(a, b): PROJECT["saved"] += 1; return True


class WorldPartitionBlueprintLibrary(object):
    @staticmethod
    def get_actor_descs(): return []
    @staticmethod
    def load_actors(g): return True


class TraceTypeQuery(object): TRACE_TYPE_QUERY1 = 1
class DrawDebugTrace(object): NONE = 0
class _Hit(object):
    def __init__(self, z, x, y, blocking=True): self.t = (blocking, False, 0.0, 0.0, Vector(x, y, z))
    def to_tuple(self): return self.t


def _flat_hit(a, b, ignore):
    """A level trace: the nearest model in the level that the line from a to b runs into (each model as an upright box)."""
    best = None
    dx, dy = b.x - a.x, b.y - a.y
    for actor in LEVEL:
        comp = getattr(actor, "static_mesh_component", None)
        mesh = comp.props["static_mesh"] if comp is not None else None
        if mesh is None or not actor.collision or any(actor is i for i in ignore):
            continue
        low, high = mesh.box
        lo = [low[i] * (actor.scale.x, actor.scale.y, actor.scale.z)[i] for i in range(3)]
        hi = [high[i] * (actor.scale.x, actor.scale.y, actor.scale.z)[i] for i in range(3)]
        if not (actor.loc.z + lo[2] <= a.z <= actor.loc.z + hi[2]):
            continue
        r = math.radians(-actor.rot.yaw)                      # into the model's own frame
        c, s_ = math.cos(r), math.sin(r)
        ox, oy = (a.x - actor.loc.x) * c - (a.y - actor.loc.y) * s_, (a.x - actor.loc.x) * s_ + (a.y - actor.loc.y) * c
        vx, vy = dx * c - dy * s_, dx * s_ + dy * c
        t0, t1 = 0.0, 1.0
        for o, v, l, h in ((ox, vx, lo[0], hi[0]), (oy, vy, lo[1], hi[1])):
            if abs(v) < 1e-9:
                if o < l or o > h: t0, t1 = 1.0, 0.0
                continue
            ta, tb = (l - o) / v, (h - o) / v
            t0, t1 = max(t0, min(ta, tb)), min(t1, max(ta, tb))
        if t0 <= t1 and (best is None or t0 < best):
            best = t0
    return None if best is None else Vector(a.x + dx * best, a.y + dy * best, a.z)


class SystemLibrary(object):
    GROUND = 100.0
    @staticmethod
    def line_trace_single(w, a, b, q, cx, ignore, dbg, ignore_self):
        if (a.x, a.y) == (b.x, b.y):
            return _Hit(SystemLibrary.GROUND, a.x, a.y)       # straight down: the ground
        at = _flat_hit(a, b, ignore)
        return _Hit(at.z, at.x, at.y) if at is not None else _Hit(0, 0, 0, blocking=False)
    @staticmethod
    def execute_console_command(w, c):
        PROJECT["console"].append(c); k, v = c.split(" ", 1); PROJECT["cvars"][k] = v
    @staticmethod
    def get_console_variable_string_value(n): return PROJECT["cvars"].get(n, "0")
    @staticmethod
    def get_engine_version(): return "fake"


class AssetImportTask(Object):
    _props = {"filename": "", "destination_path": "", "destination_name": "", "automated": False, "replace_existing": False,
              "save": False, "options": None, "imported_object_paths": []}
class _AssetTools(object):
    def import_asset_tasks(self, tasks):
        for t in tasks:
            ext = os.path.splitext(t.props["filename"])[1].lower()
            name = t.props["destination_name"]
            if ext == ".glb" and PROJECT.get("glb_keeps_its_own_name"):
                name = os.path.splitext(os.path.basename(t.props["filename"]))[0]      # as some importers do
            path = t.props["destination_path"] + "/" + name
            box = PROJECT.get("boxes", {}).get(os.path.splitext(os.path.basename(t.props["filename"]))[0])
            add_asset(path, SoundWave() if ext in (".wav", ".ogg") else (StaticMesh(box) if box else StaticMesh()))
            t.props["imported_object_paths"] = [] if PROJECT.get("importer_says_nothing") else [path + "." + name]
            PROJECT["imports"].append(path)
class AssetToolsHelpers(object):
    @staticmethod
    def get_asset_tools(): return _AssetTools()


class _ImportData(Object): _props = {"combine_meshes": False}
class FbxImportUI(Object):
    _props = {"import_mesh": False, "import_as_skeletal": False, "import_materials": False, "import_textures": False,
              "import_animations": False, "mesh_type_to_import": None}
    def __init__(self): Object.__init__(self); self.props["static_mesh_import_data"] = _ImportData()
class FBXImportType(object): FBXIT_STATIC_MESH = 0


class AppMsgType(object): OK = 0
class EditorDialog(object):
    @staticmethod
    def show_message(t, m, k): PROJECT["dialogs"].append(m)


def log(m): pass
def log_warning(m): pass
def log_error(m): print("LOG ERROR:", m)
