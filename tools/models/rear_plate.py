"""The plate behind a Pro Stock's seat, built in Blender (bpy), after the
owner's photo: a painted sheet across between the rear tires, behind the
cage (covering it), its top under the molded fenders, which reach back
over it. Written as .blend and a preview to art/models/, and .glb to
app/godot/assets/models/.

Run from the repository root: python tools/models/rear_plate.py

Sizes in metres for a nominal plate (the game fits it to the gap between
the tires and to the fenders' height); x forward, y left, z up from its
bottom, its back face at x = 0. Material slots: shield (the game paints it
black or in the tractor's paint), chrome (the bolts, the badge's frame)
and grille (the badge's face).
"""
import math
import os

import bpy  # first: bmesh comes with it
import bmesh
from mathutils import Vector

from bonnets import material

WIDTH_M = 1.2
HEIGHT_M = 1.0
SHEET_M = 0.012
# Its top corners' rounding, and the flanges bent forward down its sides,
# where it bolts to the fenders' inner walls [m].
CORNER_M = 0.09
FLANGE_M = 0.07
# The arched opening at its foot, over the drawbar and the hitch [m].
ARCH_WIDTH_M = 0.34
ARCH_HEIGHT_M = 0.2
# A stiffening fold across it, pressed forward, at this share of its height.
FOLD_AT = 0.38
FOLD_M = 0.03
# A small badge on its back: its height as a share of the plate's, its size [m].
BADGE_AT = 0.62
BADGE_M = (0.16, 0.08)
# Bolts along its sides and its top [m].
BOLT_RADIUS_M = 0.013
SIDE_BOLTS = 6
TOP_BOLTS = 5


def shield() -> bpy.types.Material:
    return material("shield", (0.05, 0.05, 0.05), 0.45)


def outline() -> list:
    """The plate's outline seen from behind, (y, z), clockwise: rounded
    top corners, the arch at its foot."""
    half = WIDTH_M / 2.0
    points = [(-half, 0.0), (-ARCH_WIDTH_M / 2.0, 0.0)]
    steps = 12
    for k in range(steps + 1):
        a = math.pi * k / steps
        points.append((-ARCH_WIDTH_M / 2.0 * math.cos(a), ARCH_HEIGHT_M * math.sin(a) ** 0.8))
    points.append((half, 0.0))
    for corner_y, from_deg in ((half - CORNER_M, 0.0), (-half + CORNER_M, 90.0)):
        for k in range(steps + 1):
            a = math.radians(from_deg + 90.0 * k / steps)
            points.append((corner_y + CORNER_M * math.cos(a), HEIGHT_M - CORNER_M + CORNER_M * math.sin(a)))
    return points


def sheet() -> bpy.types.Object:
    bm = bmesh.new()
    verts = [bm.verts.new((0.0, y, z)) for (y, z) in outline()]
    bm.faces.new(verts)
    mesh = bpy.data.meshes.new("plate")
    bm.to_mesh(mesh)
    bm.free()
    mesh.materials.append(shield())
    obj = bpy.data.objects.new("plate", mesh)
    bpy.context.collection.objects.link(obj)
    solid = obj.modifiers.new("sheet", "SOLIDIFY")
    solid.thickness = SHEET_M
    solid.offset = 1.0
    bevel = obj.modifiers.new("edges", "BEVEL")
    bevel.width = 0.004
    bevel.segments = 2
    return obj


def box(name: str, at: tuple, size: tuple, slot) -> bpy.types.Object:
    bpy.ops.mesh.primitive_cube_add(location=(0.0, 0.0, 0.0))
    obj = bpy.context.object
    obj.name = name
    obj.scale = (size[0] / 2, size[1] / 2, size[2] / 2)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.location = at
    bevel = obj.modifiers.new("round", "BEVEL")
    bevel.width = 0.004
    bevel.segments = 2
    obj.data.materials.append(slot)
    return obj


def bolt(at: tuple, chrome) -> None:
    bpy.ops.mesh.primitive_cylinder_add(radius=BOLT_RADIUS_M, depth=0.012, vertices=8,
                                        location=at, rotation=(0.0, math.pi / 2.0, 0.0))
    bpy.context.object.data.materials.append(chrome)


def build() -> None:
    sheet()
    half = WIDTH_M / 2.0
    straight_m = HEIGHT_M - CORNER_M
    for side in (-1.0, 1.0):
        box(f"flange_{'l' if side > 0 else 'r'}", (FLANGE_M / 2.0, side * (half - SHEET_M / 2.0),
                                                   straight_m / 2.0),
            (FLANGE_M, SHEET_M, straight_m), shield())
    box("fold", (SHEET_M + FOLD_M / 2.0, 0.0, HEIGHT_M * FOLD_AT),
        (FOLD_M, WIDTH_M - 2.0 * FLANGE_M, 0.05), shield())
    chrome = material("chrome", (0.9, 0.9, 0.92), 0.15, metallic=1.0)
    # A small plate on its back, as the photo's sticker: its frame and face.
    box("badge", (-0.004, 0.0, HEIGHT_M * BADGE_AT), (0.006, BADGE_M[0], BADGE_M[1]), chrome)
    box("badge_face", (-0.008, 0.0, HEIGHT_M * BADGE_AT),
        (0.004, BADGE_M[0] - 0.02, BADGE_M[1] - 0.02), material("grille", (0.03, 0.03, 0.03), 0.6))
    inset = 0.035
    for side in (-1.0, 1.0):
        for k in range(SIDE_BOLTS):
            z = 0.08 + (straight_m - 0.12) * k / (SIDE_BOLTS - 1)
            bolt((-0.004, side * (half - inset), z), chrome)
    for k in range(TOP_BOLTS):
        y = (-half + CORNER_M + 0.04) + (WIDTH_M - 2.0 * CORNER_M - 0.08) * k / (TOP_BOLTS - 1)
        bolt((-0.004, y, HEIGHT_M - inset), chrome)


def preview(path: str) -> None:
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    bpy.context.collection.objects.link(cam)
    cam.location = (-2.2, 1.4, 1.2)
    cam.rotation_euler = (Vector((0.0, 0.0, 0.45)) - cam.location).to_track_quat("-Z", "Y").to_euler()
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
    bpy.ops.wm.read_factory_settings(use_empty=True)
    build()
    bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(f"{art}/rear_plate.blend"))
    bpy.ops.export_scene.gltf(filepath=os.path.abspath(f"{game}/rear_plate.glb"), export_apply=True)
    preview(os.path.abspath(f"{art}/rear_plate.png"))


if __name__ == "__main__":
    main()
