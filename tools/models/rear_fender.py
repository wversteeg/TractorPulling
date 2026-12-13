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

# The tire it is built for [m]; the game scales the fender to its own.
TIRE_RADIUS_M = 0.80
TIRE_WIDTH_M = 0.75
# The arc it covers, measured from behind the axle (0 = level behind, 90
# = straight up, 180 = level ahead) [deg]: from behind the top, back over
# the plate behind the seat (the game's RearShield), whose top it overlaps,
# down to low ahead of the tire.
ARC_FROM_DEG = 52.0  # the game copies it, GAP_BACK_M and the kick (TractorView)
ARC_TO_DEG = 168.0
# Its gap over the tire, at the back and at the front end, where a pulling
# fender stands off further from the tread that throws the clay [m].
GAP_BACK_M = 0.06
GAP_FRONT_M = 0.14
# The share of the tire's width it covers, from its inner side: at its
# back end and at its front end, narrowing between, so that the outer
# tread shows more the further forward.
COVER_BACK = 0.7
COVER_FRONT = 0.3
# Its back end kicks up this much over its last ARC_KICK_DEG [m, deg].
KICK_M = 0.05
KICK_DEG = 10.0
# Across: the crown of its top (how much higher its middle stands than its
# edges); the outer edge's roll down; the inner edge's wall down to the
# body; how far the inner wall stands inside the tire's inner side [m].
INNER_PAST_M = 0.03
CROWN_M = 0.025
OUTER_ROLL_M = 0.09
INNER_WALL_M = 0.24
# A flat deck inward from the crown's inner edge, over the gap between the
# tire and the cage, as a Pro Stock's fenders have (the owner's photo), and
# the round tail lamp on its back end: its radius, and how far along the
# arc from the back end and across the top it sits [m, deg, share].
INNER_DECK_M = 0.12
TAIL_LAMP_RADIUS_M = 0.055
TAIL_LAMP_DEG = 4.0
TAIL_LAMP_ACROSS = 0.55
# The sheet's thickness and the rounding of its cut edges [m].
SHEET_M = 0.012
EDGE_BEVEL_M = 0.02
ARC_SEGMENTS = 40
CROSS_SEGMENTS = 20


def smoothstep(t: float) -> float:
    t = min(1.0, max(0.0, t))
    return t * t * (3.0 - 2.0 * t)


def fender_section(outer: float, inner: float) -> list:
    """The cross-section as (across, down from the arc) points [m], from
    the outer edge to the inner: rolled down at the outer edge, a crowned
    top, then the wall straight down to the body."""
    section = []
    roll = CROSS_SEGMENTS // 4
    for j in range(roll + 1):
        a = (1.0 - j / roll) * math.pi / 2.0
        section.append((outer + OUTER_ROLL_M * (1.0 - math.cos(a)) * 0.6,
                        OUTER_ROLL_M * math.sin(a)))
    top = CROSS_SEGMENTS - roll
    start = section[-1][0]
    for j in range(1, top + 1):
        u = j / top
        section.append((start + (inner - start) * u, -CROWN_M * math.sin(math.pi * u)))
    for k in range(1, 5):
        section.append((inner + INNER_DECK_M * k / 4.0, 0.0))
    deck = inner + INNER_DECK_M
    for k in range(1, 4):
        section.append((deck, INNER_WALL_M * k / 3.0))
    return section


def tail_lamp() -> None:
    """A round lamp in a black housing, set into the fender's back end and
    looking back, over the deck's join with the crown."""
    a = math.radians(ARC_FROM_DEG + TAIL_LAMP_DEG)
    radius = TIRE_RADIUS_M + GAP_BACK_M + KICK_M * (1.0 - smoothstep(TAIL_LAMP_DEG / KICK_DEG))
    out = Vector((-math.cos(a), 0.0, math.sin(a)))
    back = Vector((-math.sin(a), 0.0, -math.cos(a)))  # along the arc, towards its back end
    inner = TIRE_WIDTH_M / 2.0 + INNER_PAST_M
    outer = inner - TIRE_WIDTH_M * COVER_BACK - INNER_PAST_M
    y = outer + (inner + INNER_DECK_M - outer) * TAIL_LAMP_ACROSS
    at = out * (radius + TAIL_LAMP_RADIUS_M * 0.9) + Vector((0.0, y, 0.0))
    rotation = back.to_track_quat("Z", "Y").to_euler()
    bpy.ops.mesh.primitive_cylinder_add(radius=TAIL_LAMP_RADIUS_M * 1.2, depth=0.05, vertices=20,
                                        location=at, rotation=rotation)
    housing = bpy.context.object
    housing.name = "tail_lamp_housing"
    housing.data.materials.append(paint("grille", (0.03, 0.03, 0.03), 0.6))
    bpy.ops.mesh.primitive_uv_sphere_add(radius=TAIL_LAMP_RADIUS_M, segments=16, ring_count=8,
                                         location=at + back * 0.02)
    lens = bpy.context.object
    lens.name = "tail_lamp"
    lens.scale = (1.0, 1.0, 0.45)
    lens.rotation_euler = rotation
    lens.data.materials.append(paint("tail_lamp", (0.9, 0.05, 0.03), 0.2))
    for poly in lens.data.polygons:
        poly.use_smooth = True


def fender_mesh() -> bpy.types.Object:
    """A sheet swept along the arc. Its cross-section, from the outer edge
    (-y) to the inner (+y, the tractor's middle for the right-hand fender;
    the game mirrors it for the left): rolled down over the tire's
    shoulder, a crowned top, then a wall straight down to the body."""
    mesh = bpy.data.meshes.new("rear_fender")
    bm = bmesh.new()
    rows = []
    inner = TIRE_WIDTH_M / 2.0 + INNER_PAST_M
    for i in range(ARC_SEGMENTS + 1):
        f = i / ARC_SEGMENTS
        width = TIRE_WIDTH_M * (COVER_BACK + (COVER_FRONT - COVER_BACK) * f) + INNER_PAST_M
        section = fender_section(inner - width, inner)
        deg = ARC_FROM_DEG + (ARC_TO_DEG - ARC_FROM_DEG) * f
        a = math.radians(deg)
        radius = TIRE_RADIUS_M + GAP_BACK_M + (GAP_FRONT_M - GAP_BACK_M) * smoothstep(f)
        radius += KICK_M * (1.0 - smoothstep((deg - ARC_FROM_DEG) / KICK_DEG))
        out = Vector((-math.cos(a), 0.0, math.sin(a)))
        rows.append([bm.verts.new(out * (radius - down) + Vector((0.0, y, 0.0)))
                     for y, down in section])
    for i in range(ARC_SEGMENTS):
        for j in range(len(section) - 1):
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
    bpy.ops.mesh.primitive_cylinder_add(radius=TIRE_RADIUS_M, depth=TIRE_WIDTH_M,
                                        rotation=(math.pi / 2, 0, 0), vertices=48)
    tire = bpy.context.object
    tire.name = "preview_tire"
    tire.data.materials.append(paint("preview_rubber", (0.03, 0.03, 0.03), 0.9))
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    bpy.context.collection.objects.link(cam)
    cam.location = (3.4, -3.2, 1.7)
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
    tail_lamp()
    socket("socket_axle", Vector((0.0, 0.0, 0.0)))
    bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(f"{art}/rear_fender.blend"))
    bpy.ops.export_scene.gltf(filepath=os.path.abspath(f"{game}/rear_fender.glb"),
                              export_apply=True, export_extras=True)
    preview(os.path.abspath(f"{art}/rear_fender.png"), fender)


if __name__ == "__main__":
    main()
