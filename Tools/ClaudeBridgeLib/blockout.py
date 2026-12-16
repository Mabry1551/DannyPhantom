"""Small helpers for stand-in room building: boxes by their corners, walls with door gaps, solid stairs, standing people.
Every piece goes into one folder so a re-run can clear and rebuild only its own work."""
import unreal
eal = unreal.EditorAssetLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
WALK = unreal.load_object(None, "/Engine/Tutorial/SubEditors/TutorialAssets/Character/Tutorial_Walk_Fwd.Tutorial_Walk_Fwd")
IDLE = unreal.load_object(None, "/Engine/Tutorial/SubEditors/TutorialAssets/Character/Tutorial_Idle.Tutorial_Idle")
CITIZENS = [c for c in (eal.load_blueprint_class("/Game/Characters/NPCs/Citizens/BP_Citizen_%d" % i) for i in range(1, 6)) if c]
class Build:
    def __init__(self, root, fz):
        self.root, self.fz, self.n, self.names = root, fz, 0, {}
        for a in list(eas.get_all_level_actors()):
            if str(a.get_folder_path()) == root or str(a.get_folder_path()).startswith(root + "/"): eas.destroy_actor(a)
    def _label(self, name):
        k = self.names.get(name, 0) + 1; self.names[name] = k
        return name if k == 1 else "%s %d" % (name, k)
    def box(self, name, x0, x1, y0, y1, z0, z1, mat, folder="", shadow=True, shape="Cube", hidden=False, yaw=0.0, pitch=0.0, roll=0.0, collide=True):
        a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector((x0 + x1) / 2.0, (y0 + y1) / 2.0, self.fz + (z0 + z1) / 2.0), unreal.Rotator(roll, pitch, yaw))
        c = a.static_mesh_component; c.set_static_mesh(eal.load_asset("/Engine/BasicShapes/" + shape)); c.set_material(0, eal.load_asset("/Game/Materials/Placeholder/MI_PH_" + mat)); c.set_editor_property("cast_shadow", shadow)
        if not collide: c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        a.set_actor_scale3d(unreal.Vector(abs(x1 - x0) / 100.0, abs(y1 - y0) / 100.0, abs(z1 - z0) / 100.0)); a.set_actor_label(self._label(name)); a.set_folder_path(self.root + ("/" + folder if folder else ""))
        if hidden: a.set_actor_hidden_in_game(True)
        self.n += 1; return a
    def at(self, name, x, y, z0, sx, sy, sz, mat, folder="", **kw):
        """A box by its middle on the floor plan, its bottom height and its size."""
        return self.box(name, x - sx / 2.0, x + sx / 2.0, y - sy / 2.0, y + sy / 2.0, z0, z0 + sz, mat, folder, **kw)
    def cyl(self, name, x, y, z0, z1, d, mat, folder="", **kw): return self.box(name, x - d / 2.0, x + d / 2.0, y - d / 2.0, y + d / 2.0, z0, z1, mat, folder, shape="Cylinder", **kw)
    def ball(self, name, x, y, z, d, mat, folder="", **kw): return self.box(name, x - d / 2.0, x + d / 2.0, y - d / 2.0, y + d / 2.0, z - d / 2.0, z + d / 2.0, mat, folder, shape="Sphere", **kw)
    def _wall(self, name, along_x, fixed, a0, a1, h, doors, z0, mat, t, door_h, folder):
        cuts = sorted((c - wd / 2.0, c + wd / 2.0) for c, wd in doors); p = a0
        def seg(s0, s1, zz0, zz1):
            if s1 - s0 < 1 or zz1 - zz0 < 1: return
            if along_x: self.box(name, s0, s1, fixed - t / 2.0, fixed + t / 2.0, zz0, zz1, mat, folder, shadow=False)
            else: self.box(name, fixed - t / 2.0, fixed + t / 2.0, s0, s1, zz0, zz1, mat, folder, shadow=False)
        for c0, c1 in cuts:
            seg(p, c0, z0, z0 + h); seg(c0, c1, z0 + door_h, z0 + h); p = c1
        seg(p, a1, z0, z0 + h)
    def wall_y(self, name, y, x0, x1, h, doors=(), z0=0.0, mat="WallInterior", t=30.0, door_h=240.0, folder="Walls"):
        """A wall running along X at this Y; doors = [(middle, width)]."""
        self._wall(name, True, y, x0, x1, h, doors, z0, mat, t, door_h, folder)
    def wall_x(self, name, x, y0, y1, h, doors=(), z0=0.0, mat="WallInterior", t=30.0, door_h=240.0, folder="Walls"):
        self._wall(name, False, x, y0, y1, h, doors, z0, mat, t, door_h, folder)
    def stairs(self, name, x0, y0, axis, sign, width, steps, rise=20.0, run=60.0, z0=0.0, mat="GymWood", folder="Stairs"):
        """Solid steps going up along +/-X or +/-Y from (x0, y0); width is across."""
        for i in range(steps):
            a, b = i * run * sign, (i + 1) * run * sign
            if axis == "x": self.box(name, x0 + a, x0 + b, y0, y0 + width, z0, z0 + (i + 1) * rise, mat, folder)
            else: self.box(name, x0, x0 + width, y0 + a, y0 + b, z0, z0 + (i + 1) * rise, mat, folder)
    def chair(self, name, x, y, yaw_side, mat="Desk", folder="Furniture", z0=0.0):
        """A seat with a back; yaw_side: which way the back sits ('+x','-x','+y','-y')."""
        self.at(name, x, y, z0 + 40, 45, 45, 6, mat, folder); self.at(name + " Legs", x, y, z0, 36, 36, 40, "Metal", folder)
        dx, dy = {"+x": (22, 0), "-x": (-22, 0), "+y": (0, 22), "-y": (0, -22)}[yaw_side]
        self.at(name + " Back", x + dx, y + dy, z0 + 46, 6 if dx else 45, 6 if dy else 45, 50, mat, folder)
    def table(self, name, x, y, sx, sy, h=74.0, mat="Desk", folder="Furniture", z0=0.0):
        self.at(name, x, y, z0 + h - 6, sx, sy, 6, mat, folder)
        for dx in (-sx / 2.0 + 8, sx / 2.0 - 8):
            for dy in (-sy / 2.0 + 8, sy / 2.0 - 8): self.at(name + " Leg", x + dx, y + dy, z0, 7, 7, h - 6, "Metal", folder)
    def sofa(self, name, x, y, sx, sy, back, mat="Curtain", folder="Furniture", z0=0.0):
        self.at(name, x, y, z0, sx, sy, 42, mat, folder)
        dx, dy = {"+x": (sx / 2.0 - 10, 0), "-x": (-sx / 2.0 + 10, 0), "+y": (0, sy / 2.0 - 10), "-y": (0, -sy / 2.0 + 10)}[back]
        self.at(name + " Back", x + dx, y + dy, z0 + 42, 20 if dx else sx, 20 if dy else sy, 45, mat, folder)
    def plant(self, name, x, y, z0=0.0, folder="Decor", s=1.0):
        self.cyl(name + " Pot", x, y, z0, z0 + 45 * s, 50 * s, "Brick", folder); self.ball(name, x, y, z0 + 100 * s, 110 * s, "Leaves", folder)
    def shelf(self, name, x0, x1, y0, y1, h=350.0, z0=0.0, folder="Furniture"):
        self.box(name, x0, x1, y0, y1, z0, z0 + h, "Bark", folder)
        dx = (x1 - x0) > (y1 - y0)
        for k, zz in enumerate(range(40, int(h) - 30, 80)):            # coloured bands that read as rows of books
            m = ("Curtain", "Green", "Yellow", "Chalkboard")[k % 4]
            if dx: self.box(name + " Books", x0 + 10, x1 - 10, y0 - 3, y1 + 3, z0 + zz, z0 + zz + 45, m, folder, collide=False)
            else: self.box(name + " Books", x0 - 3, x1 + 3, y0 + 10, y1 - 10, z0 + zz, z0 + zz + 45, m, folder, collide=False)
    def prop(self, name, kind, x, y, z0=0.0, yaw=0.0, folder="Props"):
        """One of the reusable prop Blueprints (/Game/Props/<kind>/BP_<kind>), standing on the floor (or at z0)."""
        a = eas.spawn_actor_from_class(eal.load_blueprint_class("/Game/Props/%s/BP_%s" % (kind, kind)), unreal.Vector(x, y, self.fz + z0), unreal.Rotator(0, 0, yaw))
        a.set_actor_label(self._label(name)); a.set_folder_path(self.root + "/" + folder); self.n += 1; return a
    def tree(self, name, x, y, s=1.0, kind="Round", folder="Garden"):
        m = eal.load_asset("/Game/Environment/Trees/SM_Tree_" + kind); tb = m.get_bounds()
        t = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, self.fz + (tb.box_extent.z - tb.origin.z) * s), unreal.Rotator(0, 0, 0))
        t.static_mesh_component.set_static_mesh(m); t.set_actor_scale3d(unreal.Vector(s, s, s)); t.set_actor_label(self._label(name)); t.set_folder_path(self.root + "/" + folder); self.n += 1; return t
    def point(self, name, tag, x, y, z=100.0):
        t = eas.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(x, y, self.fz + z), unreal.Rotator(0, 0, 0)); t.set_actor_label(self._label(name)); t.tags = [tag]; t.set_folder_path(self.root + "/People"); return t
    def people(self, name, a, b, count, face_tag, walking=False, classes=None):
        p = eas.spawn_actor_from_class(unreal.DPCitizenPath, unreal.Vector(a[0], a[1], self.fz + 20.0), unreal.Rotator(0, 0, 0)); p.set_actor_label(self._label(name)); p.set_folder_path(self.root + "/People")
        sp = p.get_editor_property("spline"); sp.clear_spline_points(False)
        for q in (a, b): sp.add_spline_point(unreal.Vector(q[0], q[1], self.fz + 20.0), unreal.SplineCoordinateSpace.WORLD, False)
        sp.update_spline()
        for k, v in (("citizen_count", count), ("citizen_classes", classes or CITIZENS), ("walk_animation", WALK), ("idle_animation", IDLE), ("keep_right", 60.0 if walking else 0.0), ("stand_still", not walking), ("face_tag", face_tag), ("active_distance", 9000.0)):
            p.set_editor_property(k, v)
        return p
