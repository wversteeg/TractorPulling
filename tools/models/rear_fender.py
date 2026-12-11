"""A pulling tractor's rear fender, built in Blender (bpy) and written as
.blend (for an artist), .glb (for the game) and a side/three-quarter preview.

Run from the repository root: python tools/models/rear_fender.py
The .blend and the preview go to art/models/, the .glb to the game's
app/godot/assets/models/ (Godot would try to import a .blend there).
Sizes in metres; the axle is the origin, x forward, z up (glTF turns it
into Godot's y up on export). The numbers below are the part's shape:
change them and run again.
"""
import math
import os

import bpy  # first: bmesh and mathutils come with it
import bmesh
from mathutils import Vector

# The fender over the tire [m]: its inner radius (the tire's plus a gap),
# its width across, and the arc it covers, from behind the axle (0 = level
# behind) round over the top to the front [deg].
TIRE_RADIUS_M = 0.80
GAP_M = 0.08
WIDTH_M = 0.78
ARC_FROM_DEG = 10.0
ARC_TO_DEG = 150.0
# The sheet's thickness, and how far its outer edge curls down over the
# tire's shoulder [m]; how round its edges are.
SHEET_M = 0.012
SIDE_CURL_M = 0.10
EDGE_BEVEL_M = 0.02
ARC_SEGMENTS = 32
CROSS_SEGMENTS = 12


def fender_mesh() -> bpy.types.Object:
    """A sheet swept along the arc; its cross-section is flat across the
    tread and curls down at both edges, as a pulling fender's does."""
    radius = TIRE_RADIUS_M + GAP_M
    mesh = bpy.data.meshes.new("rear_fender")
    bm = bmesh.new()
    rows = []
    for i in range(ARC_SEGMENTS + 1):
        a = math.radians(ARC_FROM_DEG + (ARC_TO_DEG - ARC_FROM_DEG) * i / ARC_SEGMENTS)
        # The arc angle measured from behind: x = -cos, z = sin.
        out = Vector((-math.cos(a), 0.0, math.sin(a)))
        row = []
        for j in range(CROSS_SEGMENTS + 1):
            u = j / CROSS_SEGMENTS * 2.0 - 1.0          # -1 .. 1 across
            y = u * WIDTH_M / 2.0
            # The curl: flat in the middle, falling as a quarter circle
            # over the outer fifth of each side.
            edge = max(0.0, (abs(u) - 0.8) / 0.2)
            drop = SIDE_CURL_M * (1.0 - math.cos(edge * math.pi / 2.0))
            p = out * (radius - drop) + Vector((0.0, y, 0.0))
            row.append(bm.verts.new(p))
        rows.append(row)
    for i in range(ARC_SEGMENTS):
        for j in range(CROSS_SEGMENTS):
            bm.faces.new((rows[i][j], rows[i][j + 1], rows[i + 1][j + 1], rows[i + 1][j]))
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new("rear_fender", mesh)
    bpy.context.collection.objects.link(obj)
    solid = obj.modifiers.new("sheet", "SOLIDIFY")
    solid.thickness = SHEET_M
    bevel = obj.modifiers.new("edges", "BEVEL")
    bevel.width = EDGE_BEVEL_M / 4.0
    bevel.segments = 2
    for poly in mesh.polygons:
        poly.use_smooth = True
    mesh.materials.append(paint("paint_main", (0.7, 0.05, 0.03), 0.3))
    return obj


def paint(name: str, rgb: tuple, roughness: float, metallic: float = 0.0) -> bpy.types.Material:
    """A material by its slot name (the game swaps in its own by that name);
    the colour also goes in the node tree, which the render and glTF read."""
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    bsdf = material.node_tree.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = (*rgb, 1.0)
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Metallic"].default_value = metallic
    material.diffuse_color = (*rgb, 1.0)
    return material


def socket(name: str, at: Vector) -> None:
    empty = bpy.data.objects.new(name, None)
    empty.location = at
    bpy.context.collection.objects.link(empty)


def preview(path: str, target: bpy.types.Object) -> None:
    """A three-quarter view with a stand-in tire, rendered on the CPU."""
    bpy.ops.mesh.primitive_cylinder_add(radius=TIRE_RADIUS_M, depth=WIDTH_M * 0.85,
                                        rotation=(math.pi / 2, 0, 0), vertices=48)
    tire = bpy.context.object
    tire.name = "preview_tire"
    tire.data.materials.append(paint("preview_rubber", (0.03, 0.03, 0.03), 0.9))
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    bpy.context.collection.objects.link(cam)
    cam.location = (3.2, -3.4, 1.9)
    direction = Vector((0.0, 0.0, 0.35)) - cam.location
    cam.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy = 3.0
    sun.rotation_euler = (math.radians(40), 0, math.radians(30))
    bpy.context.collection.objects.link(sun)
    scene = bpy.context.scene
    scene.camera = cam
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 16
    scene.render.resolution_x = 640
    scene.render.resolution_y = 480
    scene.render.filepath = path
    world = bpy.data.worlds.new("w")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.6, 0.65, 0.7, 1.0)
    scene.world = world
    bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(tire)


def main() -> None:
    art, game = "art/models", "app/godot/assets/models"
    bpy.ops.wm.read_factory_settings(use_empty=True)
    fender = fender_mesh()
    socket("socket_axle", Vector((0.0, 0.0, 0.0)))
    bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(f"{art}/rear_fender.blend"))
    bpy.ops.export_scene.gltf(filepath=os.path.abspath(f"{game}/rear_fender.glb"),
                              export_apply=True, export_extras=True)
    preview(os.path.abspath(f"{art}/rear_fender.png"), fender)


if __name__ == "__main__":
    main()
