"""Pulling tractors' bonnets, built in Blender (bpy): three shapes after
today's Pro Stock tractors, no make's details. Each is written as .blend
and a preview to art/models/, and .glb to app/godot/assets/models/.

Run from the repository root: python tools/models/bonnets.py

A bonnet is lofted: cross-sections (superellipses, square to round) along
its length, from the back (x = 0, where it meets the cab) to the nose,
each section's width, top and roundness given by the shape's functions.
Sizes in metres; x forward, y left, z up from the bonnet's bottom.
Material slots by name, for the game to paint: paint_main, grille,
chrome, lamp. Sockets: socket_back (the bonnet's back, bottom middle),
socket_stack (where the stack comes through) and socket_nose.
"""
import math
import os

import bpy  # first: bmesh and mathutils come with it
import bmesh
from mathutils import Vector

RING_POINTS = 48
STATIONS = 60


def material(name: str, rgb: tuple, roughness: float, metallic: float = 0.0,
             emission: float = 0.0) -> bpy.types.Material:
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = (*rgb, 1.0)
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Metallic"].default_value = metallic
    if emission:
        bsdf.inputs["Emission Color"].default_value = (*rgb, 1.0)
        bsdf.inputs["Emission Strength"].default_value = emission
    m.diffuse_color = (*rgb, 1.0)
    return m


def paint() -> bpy.types.Material:
    return material("paint_main", (0.6, 0.04, 0.03), 0.25)


def loft(name: str, length_m: float, width, top, bottom, square, nose_round_m: float,
         slot: bpy.types.Material) -> bpy.types.Object:
    """A closed loft: at each station x (0..length) a section width(t)
    across, from bottom(t) to top(t), t = x / length. Its upper half is a
    superellipse of squareness square(t) (2 an ellipse, higher squarer);
    its lower half has straight sides and a flat bottom, as a bonnet's
    does. Over the last nose_round_m the top rounds down (a quarter
    circle) to the nose's upright face, where the grille sits."""
    bm = bmesh.new()
    rings = []
    for i in range(STATIONS + 1):
        # Stations closer together at the nose, where the shape turns.
        t = 1.0 - (1.0 - i / STATIONS) ** 1.6
        x = t * length_m
        drop = 0.0
        into_nose = x - (length_m - nose_round_m)
        if nose_round_m > 0.0 and into_nose > 0.0:
            drop = nose_round_m * (1.0 - math.sqrt(max(0.0, 1.0 - (into_nose / nose_round_m) ** 2)))
        half_w = width(t) / 2.0 * (1.0 - 0.25 * drop / max(nose_round_m, 1e-9))
        top_z = top(t) - drop
        mid = (top_z + bottom(t)) / 2.0
        half_h = (top_z - bottom(t)) / 2.0
        n = square(t)
        ring = []
        for j in range(RING_POINTS):
            a = 2.0 * math.pi * j / RING_POINTS
            c, si = math.cos(a), math.sin(a)
            m = n if si >= 0.0 else 24.0
            y = half_w * math.copysign(abs(c) ** (2.0 / m), c)
            z = mid + half_h * math.copysign(abs(si) ** (2.0 / m), si)
            ring.append(bm.verts.new((x, y, z)))
        rings.append(ring)
    for i in range(STATIONS):
        for j in range(RING_POINTS):
            k = (j + 1) % RING_POINTS
            bm.faces.new((rings[i][j], rings[i][k], rings[i + 1][k], rings[i + 1][j]))
    bm.faces.new(list(reversed(rings[0])))
    bm.faces.new(rings[-1])
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    for poly in mesh.polygons:
        poly.use_smooth = True
    mesh.materials.append(slot)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def box(name: str, at: tuple, size: tuple, slot: bpy.types.Material, bevel_m: float = 0.01):
    # Built at the origin, its size applied, then placed: it turns about
    # its own middle.
    bpy.ops.mesh.primitive_cube_add(location=(0.0, 0.0, 0.0))
    obj = bpy.context.object
    obj.name = name
    obj.scale = (size[0] / 2, size[1] / 2, size[2] / 2)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.location = at
    b = obj.modifiers.new("round", "BEVEL")
    b.width = bevel_m
    b.segments = 3
    obj.data.materials.append(slot)
    return obj


def lamps(x_m: float, z_m: float, apart_m: float, radius_m: float) -> None:
    for side in (-1.0, 1.0):
        bpy.ops.mesh.primitive_uv_sphere_add(radius=radius_m, location=(x_m, side * apart_m / 2, z_m))
        lamp = bpy.context.object
        lamp.name = "lamp"
        lamp.scale = (0.35, 1.0, 0.7)
        bpy.ops.object.shade_smooth()
        lamp.data.materials.append(material("lamp", (1.0, 0.95, 0.8), 0.1, emission=2.0))


def vents(x_m: float, z_m: float, width_m: float, count: int) -> None:
    """Dark slots in both sides of the bonnet, sloping back, as the
    engine's air comes out; width_m is the bonnet's width there."""
    dark = material("grille", (0.03, 0.03, 0.03), 0.6)
    for side in (-1.0, 1.0):
        for i in range(count):
            v = box("vent", (x_m + i * 0.12, side * width_m / 2, z_m), (0.05, 0.03, 0.26), dark, 0.008)
            v.rotation_euler = (0.0, math.radians(-15), 0.0)


def socket(name: str, at: tuple) -> None:
    empty = bpy.data.objects.new(name, None)
    empty.location = at
    bpy.context.collection.objects.link(empty)


def ease_in(a: float, b: float, t: float) -> float:
    """0 up to a, then rising ever faster to 1 at b: a line that leaves
    the level without a kink and steepens toward its end."""
    u = min(1.0, max(0.0, (t - a) / (b - a)))
    return u * u


# The curved bonnet: where its top leaves the level (a share of its length
# from the back: 0.42 is 58% from the front) and how far it falls by the
# nose, before the nose's own rounding [m].
CURVE_FROM = 0.42
CURVE_DROP_M = 0.2


# The shapes. Each builds its parts and returns its length [m].

def modern() -> float:
    """Today's: long and wide, its top falling a little to a rounded nose,
    the grille low in the nose between two lamps."""
    length = 2.2
    loft("bonnet", length, width=lambda t: 0.8 - 0.06 * t,
         top=lambda t: 0.86 - 0.14 * t * t, bottom=lambda t: 0.0,
         square=lambda t: 5.0, nose_round_m=0.22, slot=paint())
    box("grille", (length, 0.0, 0.3), (0.04, 0.5, 0.36), material("grille", (0.03, 0.03, 0.03), 0.6))
    lamps(length - 0.01, 0.58, 0.46, 0.07)
    vents(1.2, 0.5, 0.8, 3)
    return length


def curved() -> float:
    """Level from the cab to about 58% from the front, then curving down
    ever steeper, one fluent line, to an upright nose that still stands
    well above the weight block ahead of it; the sides bulging."""
    length = 2.1
    loft("bonnet", length,
         width=lambda t: 0.78 + 0.08 * math.sin(math.pi * min(1.0, t * 1.3)),
         top=lambda t: 0.9 - CURVE_DROP_M * ease_in(CURVE_FROM, 1.0, t), bottom=lambda t: 0.0,
         square=lambda t: 3.2 - 0.8 * t, nose_round_m=0.08, slot=paint())
    box("grille", (length, 0.0, 0.25), (0.04, 0.5, 0.36), material("grille", (0.03, 0.03, 0.03), 0.6))
    lamps(length - 0.01, 0.42, 0.56, 0.07)
    vents(1.15, 0.45, 0.86, 2)
    return length


def classic() -> float:
    """An older shape: a narrow, square body and a flat top that overhangs
    the grille, chrome bars across the grille."""
    body = 1.9
    loft("bonnet", body, width=lambda t: 0.62, top=lambda t: 0.64, bottom=lambda t: 0.0,
         square=lambda t: 12.0, nose_round_m=0.0, slot=paint())
    loft("bonnet_top", body + 0.16, width=lambda t: 0.68, top=lambda t: 0.82,
         bottom=lambda t: 0.62, square=lambda t: 7.0, nose_round_m=0.06, slot=paint())
    chrome = material("chrome", (0.9, 0.9, 0.92), 0.08, metallic=1.0)
    box("grille", (body + 0.01, 0.0, 0.32), (0.04, 0.56, 0.56), material("grille", (0.03, 0.03, 0.03), 0.6))
    for i in range(4):
        box(f"grille_bar_{i}", (body + 0.04, 0.0, 0.1 + i * 0.145), (0.05, 0.6, 0.07), chrome)
    return body + 0.16


SHAPES = {"modern": modern, "curved": curved, "classic": classic}


def preview(path: str, length_m: float) -> None:
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    bpy.context.collection.objects.link(cam)
    cam.location = (length_m + 2.0, -2.6, 1.7)
    aim = Vector((length_m * 0.5, 0.0, 0.35))
    cam.rotation_euler = (aim - cam.location).to_track_quat("-Z", "Y").to_euler()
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
    scene.render.resolution_y = 400
    scene.render.filepath = path
    world = bpy.data.worlds.new("w")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.6, 0.65, 0.7, 1.0)
    scene.world = world
    bpy.ops.render.render(write_still=True)


def main() -> None:
    art, game = "art/models", "app/godot/assets/models"
    for name, build in SHAPES.items():
        bpy.ops.wm.read_factory_settings(use_empty=True)
        length = build()
        socket("socket_back", (0.0, 0.0, 0.0))
        socket("socket_stack", (length * 0.45, 0.0, 0.8))
        socket("socket_nose", (length, 0.0, 0.0))
        bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(f"{art}/bonnet_{name}.blend"))
        bpy.ops.export_scene.gltf(filepath=os.path.abspath(f"{game}/bonnet_{name}.glb"),
                                  export_apply=True)
        preview(os.path.abspath(f"{art}/bonnet_{name}.png"), length)


if __name__ == "__main__":
    main()
