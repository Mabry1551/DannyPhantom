"""Shared helpers for the Casper High floor-plan build (plan metres -> Unreal cm).
Plan: x east 0..56, y north 0..96 from the building's SW corner. UE X = -1000 + 100x, UE Y = -4000 + 100y."""
import unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
FZ = -174.45
MAP = "/Game/ThirdPerson/Maps/CasperHigh/Casper_High"
T = 0.3          # wall thickness (m)
H_INT, H_GYM, H_EXT = 400, 900, 900
DOOR_H = 260

def world():
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    assert w.get_name() == "Casper_High", w.get_name()
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if les.is_in_play_in_editor():
        raise RuntimeError("Play mode is running")
    return w

_mesh, _mat = {}, {}
def mesh(n):
    if n not in _mesh: _mesh[n] = eal.load_asset("/Engine/BasicShapes/" + n)
    return _mesh[n]
def mat(n):
    if n not in _mat: _mat[n] = eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + n)
    return _mat[n]

def UX(x): return -1000.0 + 100.0 * x
def UY(y): return -4000.0 + 100.0 * y

count = [0]
def box_cm(folder, X0, X1, Y0, Y1, z0, z1, m, label="Box", shape="Cube"):
    cx, cy, cz = (X0 + X1) / 2.0, (Y0 + Y1) / 2.0, FZ + (z0 + z1) / 2.0
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(cx, cy, cz), unreal.Rotator(0, 0, 0))
    c = a.static_mesh_component
    c.set_static_mesh(mesh(shape)); c.set_material(0, mat(m))
    a.set_actor_scale3d(unreal.Vector(max(abs(X1 - X0), 1) / 100.0, max(abs(Y1 - Y0), 1) / 100.0, max(abs(z1 - z0), 1) / 100.0))
    a.set_actor_label(label); a.set_folder_path("School/" + folder)
    count[0] += 1
    return a

def box(folder, x0, x1, y0, y1, z0, z1, m, label="Box", shape="Cube"):
    """x/y in plan metres, z in cm above the floor top."""
    return box_cm(folder, UX(min(x0, x1)), UX(max(x0, x1)), UY(min(y0, y1)), UY(max(y0, y1)), z0, z1, m, label, shape)

def cyl(folder, x, y, z0, z1, dia, m, label="Column", shape="Cylinder"):
    return box(folder, x - dia / 2, x + dia / 2, y - dia / 2, y + dia / 2, z0, z1, m, label, shape)

def wall_y(folder, x, y0, y1, h, m, gaps=(), label="Wall"):
    """Wall running north-south at plan x, with door gaps [(centre, width)] in metres."""
    start = y0
    for c, w in sorted(gaps):
        a, b = c - w / 2.0, c + w / 2.0
        if a > start: box(folder, x - T / 2, x + T / 2, start, a, 0, h, m, label)
        if h > DOOR_H: box(folder, x - T / 2, x + T / 2, a, b, DOOR_H, h, m, label + " (over door)")
        start = b
    if y1 > start: box(folder, x - T / 2, x + T / 2, start, y1, 0, h, m, label)

def wall_x(folder, y, x0, x1, h, m, gaps=(), label="Wall"):
    start = x0
    for c, w in sorted(gaps):
        a, b = c - w / 2.0, c + w / 2.0
        if a > start: box(folder, start, a, y - T / 2, y + T / 2, 0, h, m, label)
        if h > DOOR_H: box(folder, a, b, y - T / 2, y + T / 2, DOOR_H, h, m, label + " (over door)")
        start = b
    if x1 > start: box(folder, start, x1, y - T / 2, y + T / 2, 0, h, m, label)

def locked_door_y(folder, x, yc, side, label, z0=0, w=1.2):
    """Closed door panel on the face of a north-south wall. side=+1 east face, -1 west face."""
    f = x + side * T / 2
    box(folder, f, f + side * 0.06, yc - w / 2, yc + w / 2, z0, z0 + 240, "Door", label)

def locked_door_x(folder, y, xc, side, label, z0=0, w=1.2):
    f = y + side * T / 2
    box(folder, xc - w / 2, xc + w / 2, f, f + side * 0.06, z0, z0 + 240, "Door", label)

def text(folder, label, x_cm, y_cm, z, yaw, words, size, color):
    t = eas.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(x_cm, y_cm, FZ + z), unreal.Rotator(0, 0, yaw))
    t.set_actor_label(label); t.set_folder_path("School/" + folder)
    r = t.text_render
    r.set_text(unreal.Text(words)); r.set_editor_property("world_size", size)
    r.set_editor_property("horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER)
    r.set_editor_property("text_render_color", color)
    count[0] += 1
    return t
