"""A Pro Stock's rear end under the plate, built in Blender (bpy), after the
owner's photo: the wheelie bar and the hitch. Each is written as .blend
and a preview to art/models/, and .glb to app/godot/assets/models/
(wheelie_bar.glb, hitch.glb).

Run from the repository root: python tools/models/rear_end.py

Sizes in metres at a Pro Stock's (data/tractors/pro_stock.toml; the game
fits each to the tractor's own): x forward, y left, z up, the rear axle at
the origin. Material slots: paint_main (the tractor's paint), frame
(black), chrome, rubber.

The wheelie bar: two uprights in the paint dropping from the axle housing
either side of the hitch, black legs angled back from their feet to small
wheels at the tip, a cross tube between the uprights and one between the
wheels, and a brace from each upright's top back down to its leg.
The hitch: a tower hanging from the axle housing, a row of holes down it
(the hitch's heights), the drawbar back from its foot and the hook at its
end.
"""
import math
import os

import bpy  # first: bmesh comes with it
from mathutils import Vector

from bonnets import material

# The wheelie bar's points: the uprights' tops at the axle housing, their
# feet, the tip (the wheels' axle), and how far apart its two sides stand.
BAR_TOP = (-0.32, -0.20)
BAR_FOOT = (-0.40, -0.52)
BAR_TIP = (-0.95, -0.56)
BAR_HALF_WIDTH_M = 0.28
UPRIGHT_M = (0.09, 0.06)
LEG_M = 0.05
WHEEL_RADIUS_M = 0.08
WHEEL_WIDTH_M = 0.06
# The hitch: the tower's top (under the axle housing) and foot, its width
# and depth; the drawbar's end (the hook) [m, x and z].
HITCH_TOP = (-0.22, -0.18)
HITCH_FOOT = (-0.26, -0.40)
HITCH_TOWER_M = (0.16, 0.06)
HITCH_HOOK = (-0.45, -0.345)
HITCH_HOLES = 5


def paint() -> bpy.types.Material:
    return material("paint_main", (0.7, 0.05, 0.03), 0.3)


def black() -> bpy.types.Material:
    return material("frame", (0.04, 0.04, 0.04), 0.5)


def tube(name: str, a: Vector, b: Vector, size: tuple, slot, round_m: float = 0.008):
    """A box-section tube from a to b, size (across, deep)."""
    bpy.ops.mesh.primitive_cube_add(location=(0.0, 0.0, 0.0))
    obj = bpy.context.object
    obj.name = name
    length = (b - a).length
    obj.scale = (size[0] / 2, size[1] / 2, length / 2)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.location = (a + b) / 2
    obj.rotation_euler = (b - a).to_track_quat("Z", "Y").to_euler()
    bevel = obj.modifiers.new("round", "BEVEL")
    bevel.width = round_m
    bevel.segments = 2
    obj.data.materials.append(slot)
    return obj


def round_tube(name: str, a: Vector, b: Vector, radius_m: float, slot):
    bpy.ops.mesh.primitive_cylinder_add(radius=radius_m, depth=(b - a).length, vertices=12,
                                        location=(a + b) / 2)
    obj = bpy.context.object
    obj.name = name
    obj.rotation_euler = (b - a).to_track_quat("Z", "Y").to_euler()
    obj.data.materials.append(slot)
    for poly in obj.data.polygons:
        poly.use_smooth = True
    return obj


def wheel(at: Vector) -> None:
    rubber = material("rubber", (0.025, 0.025, 0.025), 0.9)
    chrome = material("chrome", (0.9, 0.9, 0.92), 0.15, metallic=1.0)
    bpy.ops.mesh.primitive_cylinder_add(radius=WHEEL_RADIUS_M, depth=WHEEL_WIDTH_M, vertices=20,
                                        location=at, rotation=(math.pi / 2, 0.0, 0.0))
    tire = bpy.context.object
    tire.data.materials.append(rubber)
    bevel = tire.modifiers.new("round", "BEVEL")
    bevel.width = 0.015
    bevel.segments = 3
    for poly in tire.data.polygons:
        poly.use_smooth = True
    bpy.ops.mesh.primitive_cylinder_add(radius=WHEEL_RADIUS_M * 0.5, depth=WHEEL_WIDTH_M + 0.01,
                                        vertices=12, location=at, rotation=(math.pi / 2, 0.0, 0.0))
    bpy.context.object.data.materials.append(chrome)


def wheelie_bar() -> None:
    top_x, top_z = BAR_TOP
    foot_x, foot_z = BAR_FOOT
    tip_x, tip_z = BAR_TIP
    for side in (-1.0, 1.0):
        y = side * BAR_HALF_WIDTH_M
        top, foot, tip = Vector((top_x, y, top_z)), Vector((foot_x, y, foot_z)), Vector((tip_x, y, tip_z))
        tube(f"upright_{side:+.0f}", top, foot, UPRIGHT_M, paint())
        tube(f"leg_{side:+.0f}", foot, tip, (LEG_M, LEG_M), black())
        # A brace from the upright's top back to the leg's middle.
        round_tube(f"brace_{side:+.0f}", top + Vector((-0.02, 0.0, -0.02)), (foot + tip) / 2,
                   0.016, black())
        # The wheel's fork: two plates either side of the wheel.
        for fork in (-1.0, 1.0):
            at = tip + Vector((0.0, fork * (WHEEL_WIDTH_M / 2 + 0.012), 0.0))
            tube(f"fork_{side:+.0f}{fork:+.0f}", at + Vector((0.06, 0.0, 0.03)), at,
                 (0.012, 0.05), black())
        wheel(tip)
    round_tube("cross_feet", Vector((foot_x, -BAR_HALF_WIDTH_M, foot_z + 0.05)),
               Vector((foot_x, BAR_HALF_WIDTH_M, foot_z + 0.05)), 0.02, paint())
    round_tube("cross_tip", Vector((tip_x + 0.08, -BAR_HALF_WIDTH_M, tip_z + 0.04)),
               Vector((tip_x + 0.08, BAR_HALF_WIDTH_M, tip_z + 0.04)), 0.018, black())


def hitch() -> None:
    iron = black()
    chrome = material("chrome", (0.9, 0.9, 0.92), 0.15, metallic=1.0)
    top_x, top_z = HITCH_TOP
    foot_x, foot_z = HITCH_FOOT
    width, deep = HITCH_TOWER_M
    # The tower: two side plates with the holes between them.
    for side in (-1.0, 1.0):
        y = side * (width / 2 - 0.01)
        tube(f"tower_{side:+.0f}", Vector((top_x, y, top_z)), Vector((foot_x, y, foot_z)),
             (0.02, deep), iron, 0.003)
    tube("tower_back", Vector((top_x - deep / 2, 0.0, top_z)), Vector((foot_x - deep / 2, 0.0, foot_z)),
         (width, 0.012), iron, 0.003)
    for k in range(HITCH_HOLES):
        f = (k + 0.5) / HITCH_HOLES
        at = Vector((top_x + (foot_x - top_x) * f - deep / 2 - 0.008, 0.0, top_z + (foot_z - top_z) * f))
        bpy.ops.mesh.primitive_cylinder_add(radius=0.016, depth=0.01, vertices=10, location=at,
                                            rotation=(0.0, math.pi / 2, 0.0))
        bpy.context.object.data.materials.append(material("grille", (0.01, 0.01, 0.01), 0.8))
    # The drawbar from the tower's foot back to the hook, and the hook.
    hook_x, hook_z = HITCH_HOOK
    tube("drawbar", Vector((foot_x + 0.02, 0.0, hook_z)), Vector((hook_x + 0.03, 0.0, hook_z)),
         (0.1, 0.05), iron, 0.006)
    bpy.ops.mesh.primitive_torus_add(major_radius=0.045, minor_radius=0.014, major_segments=16,
                                     minor_segments=8, location=(hook_x, 0.0, hook_z - 0.02),
                                     rotation=(math.pi / 2, 0.0, 0.0))
    bpy.context.object.data.materials.append(chrome)
    tube("pin", Vector((hook_x + 0.03, 0.0, hook_z + 0.05)), Vector((hook_x + 0.03, 0.0, hook_z - 0.05)),
         (0.025, 0.025), chrome, 0.005)


def preview(path: str, aim: Vector, distance_m: float) -> None:
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    bpy.context.collection.objects.link(cam)
    cam.location = aim + Vector((-0.9, -0.75, 0.45)) * distance_m
    cam.rotation_euler = (aim - cam.location).to_track_quat("-Z", "Y").to_euler()
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy = 4.0
    sun.rotation_euler = (math.radians(50), 0, math.radians(-120))
    bpy.context.collection.objects.link(sun)
    scene = bpy.context.scene
    scene.camera = cam
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 16
    scene.render.resolution_x = 480
    scene.render.resolution_y = 400
    scene.render.filepath = path
    world = bpy.data.worlds.new("w")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.6, 0.65, 0.7, 1.0)
    scene.world = world
    bpy.ops.render.render(write_still=True)


def main() -> None:
    art, game = "art/models", "app/godot/assets/models"
    for name, build, aim, distance in (("wheelie_bar", wheelie_bar, Vector((-0.6, 0.0, -0.4)), 2.0),
                                       ("hitch", hitch, Vector((-0.3, 0.0, -0.3)), 1.0)):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        build()
        bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(f"{art}/{name}.blend"))
        bpy.ops.export_scene.gltf(filepath=os.path.abspath(f"{game}/{name}.glb"), export_apply=True)
        preview(os.path.abspath(f"{art}/{name}.png"), aim, distance)


if __name__ == "__main__":
    main()
