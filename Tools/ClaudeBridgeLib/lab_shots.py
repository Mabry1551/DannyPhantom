"""Pictures of the Fenton Works lab with temporary lights (nothing saved): before/after checks for the lab textures."""
import unreal
exec(open(unreal.Paths.project_saved_dir() + "ClaudeBridge/lib/snap.py").read())
C = (10119, -1700, -190)
V = [("portal", (10150, -1500, -170), (10712, -1847, -160)), ("a", C, (9300, -1500, -190)), ("b", C, (10119, -900, -190)), ("c", C, (10119, -2900, -190)), ("d", (9600, -1800, -170), (8900, -2600, -190)), ("e", (9400, -1500, -170), (9000, -600, -170))]
def lit(views, lights, inten=60.0, **kw):
    ls = []
    for p in lights:
        l = eas.spawn_actor_from_class(unreal.PointLight, unreal.Vector(*p), unreal.Rotator(0, 0, 0), True); c = l.point_light_component; c.set_cast_shadows(False); c.set_mobility(unreal.ComponentMobility.MOVABLE)
        c.set_editor_property("intensity_units", unreal.LightUnits.UNITLESS); c.set_editor_property("intensity", inten); c.set_editor_property("attenuation_radius", 2500.0); c.set_editor_property("use_inverse_squared_falloff", False); c.set_editor_property("light_falloff_exponent", 2.0); ls.append(l)
    try: return shots(views, **kw)
    finally:
        for l in ls: eas.destroy_actor(l)
