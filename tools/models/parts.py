"""Shared helpers for the model scripts (Blender as a Python module, bpy):
materials by slot name, boxes, lofted bodies, tubes, sockets, a preview
render and the export to .blend, .png and .glb.

Sizes in metres; x forward, y left, z up. The game replaces every
material by its slot's name (TractorView._model_material), so a slot's
colour here only shows in Blender and in the preview.
"""
import math
import os

import bpy  # first: bmesh and mathutils come with it
import bmesh
from mathutils import Vector

ART_DIR = "art/models"
GAME_DIR = "app/godot/assets/models"


def reset() -> None:
    bpy.ops.wm.read_factory_settings(use_empty=True)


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


# The slots the game knows, with a preview colour each.
def paint() -> bpy.types.Material:
    return material("paint_main", (0.06, 0.12, 0.5), 0.3, 0.5)


def grille() -> bpy.types.Material:
    return material("grille", (0.03, 0.03, 0.03), 0.6)


def chrome() -> bpy.types.Material:
    return material("chrome", (0.95, 0.95, 0.96), 0.05, 1.0)


def aluminium() -> bpy.types.Material:
    return material("aluminium", (0.91, 0.92, 0.93), 0.14, 1.0)


def stainless() -> bpy.types.Material:
    return material("stainless", (0.72, 0.72, 0.73), 0.3, 1.0)


def frame() -> bpy.types.Material:
    return material("frame", (0.05, 0.05, 0.05), 0.5, 0.3)


def engine() -> bpy.types.Material:
    return material("engine", (0.12, 0.12, 0.13), 0.45, 0.6)


def lamp() -> bpy.types.Material:
    return material("lamp", (1.0, 0.95, 0.8), 0.1, emission=2.0)


def cage() -> bpy.types.Material:
    return material("cage", (0.05, 0.05, 0.05), 0.4, 0.4)


def gloss() -> bpy.types.Material:
    return material("gloss", (0.02, 0.02, 0.022), 0.2, 0.2)


def stack() -> bpy.types.Material:
    return material("stack", (0.58, 0.58, 0.61), 0.24, 1.0)


def box_finish() -> bpy.types.Material:
    return material("box", (0.05, 0.05, 0.05), 0.4, 0.3)


def link(obj: bpy.types.Object) -> bpy.types.Object:
    bpy.context.collection.objects.link(obj)
    return obj


def mesh_object(name: str, bm: bmesh.types.BMesh, slots: list,
                smooth: bool = True) -> bpy.types.Object:
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    for poly in mesh.polygons:
        poly.use_smooth = smooth
    for slot in slots:
        mesh.materials.append(slot)
    return link(bpy.data.objects.new(name, mesh))


def box(name: str, at: tuple, size: tuple, slot: bpy.types.Material,
        bevel_m: float = 0.01) -> bpy.types.Object:
    # Built at the origin, its size applied, then placed: it turns about
    # its own middle.
    bpy.ops.mesh.primitive_cube_add(location=(0.0, 0.0, 0.0))
    obj = bpy.context.object
    obj.name = name
    obj.scale = (size[0] / 2, size[1] / 2, size[2] / 2)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.location = at
    if bevel_m > 0.0:
        b = obj.modifiers.new("round", "BEVEL")
        b.width = bevel_m
        b.segments = 3
    obj.data.materials.append(slot)
    return obj


def cylinder(name: str, at: tuple, radius_m: float, depth_m: float, slot: bpy.types.Material,
             axis: str = "z", vertices: int = 24) -> bpy.types.Object:
    turn = {"x": (0.0, math.pi / 2, 0.0), "y": (math.pi / 2, 0.0, 0.0), "z": (0.0, 0.0, 0.0)}
    bpy.ops.mesh.primitive_cylinder_add(vertices=vertices, radius=radius_m, depth=depth_m,
                                        location=at, rotation=turn[axis])
    obj = bpy.context.object
    obj.name = name
    bpy.ops.object.shade_smooth()
    obj.data.materials.append(slot)
    return obj


def sphere(name: str, at: tuple, radius_m: float, slot: bpy.types.Material) -> bpy.types.Object:
    bpy.ops.mesh.primitive_uv_sphere_add(radius=radius_m, location=at, segments=24, ring_count=12)
    obj = bpy.context.object
    obj.name = name
    bpy.ops.object.shade_smooth()
    obj.data.materials.append(slot)
    return obj


def tube(name: str, points: list, radius_m: float, slot: bpy.types.Material,
         sides: int = 10) -> bpy.types.Object:
    """A round tube along the polyline `points`, as bent tube is: a curve
    with a round bevel, turned into a mesh."""
    curve = bpy.data.curves.new(name, "CURVE")
    curve.dimensions = "3D"
    curve.bevel_depth = radius_m
    curve.bevel_resolution = max(1, sides // 4)
    curve.use_fill_caps = True
    spline = curve.splines.new("POLY")
    spline.points.add(len(points) - 1)
    for p, at in zip(spline.points, points):
        p.co = (*at, 1.0)
    obj = link(bpy.data.objects.new(name, curve))
    obj.data.materials.append(slot)
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    bpy.ops.object.convert(target="MESH")
    obj.select_set(False)
    return obj


def arc(centre: tuple, radius_m: float, start_rad: float, end_rad: float, steps: int,
        plane: str = "yz") -> list:
    """Points on a circular arc round `centre` in a plane through it."""
    out = []
    for i in range(steps + 1):
        a = start_rad + (end_rad - start_rad) * i / steps
        c, s = math.cos(a) * radius_m, math.sin(a) * radius_m
        x, y, z = centre
        out.append({"yz": (x, y + c, z + s), "xz": (x + c, y, z + s),
                    "xy": (x + c, y + s, z)}[plane])
    return out


def superellipse(a: float, n: float) -> tuple:
    c, s = math.cos(a), math.sin(a)
    return (math.copysign(abs(c) ** (2.0 / n), c), math.copysign(abs(s) ** (2.0 / n), s))


def loft(name: str, stations: list, slots: list, region=None, ring_points: int = 64,
         cap_back: bool = True) -> bpy.types.Object:
    """A closed body lofted through cross-sections. Each station is
    (x, half_width, bottom_z, top_z, top_squareness): the upper half a
    superellipse of that squareness (2 an ellipse, higher squarer), the
    lower half square-sided with a flat bottom, as a bonnet's is.
    `region(x, y, z, normal)` gives a face's slot index (0 the first
    slot): paint where it says, grilles, vents and lamps where they are
    drawn on the body."""
    bm = bmesh.new()
    rings = []
    for x, half_w, bottom, top, square in stations:
        mid, half_h = (top + bottom) / 2.0, max(1e-4, (top - bottom) / 2.0)
        ring = []
        for j in range(ring_points):
            a = 2.0 * math.pi * j / ring_points
            u, v = superellipse(a, square if math.sin(a) >= 0.0 else 24.0)
            ring.append(bm.verts.new((x, half_w * u, mid + half_h * v)))
        rings.append(ring)
    for i in range(len(rings) - 1):
        for j in range(ring_points):
            k = (j + 1) % ring_points
            bm.faces.new((rings[i][j], rings[i][k], rings[i + 1][k], rings[i + 1][j]))
    if cap_back:
        bm.faces.new(list(reversed(rings[0])))
    bm.faces.new(rings[-1])
    bm.normal_update()
    if region is not None:
        for f in bm.faces:
            c = f.calc_center_median()
            f.material_index = region(c.x, c.y, c.z, f.normal)
    return mesh_object(name, bm, slots)


def socket(name: str, at: tuple) -> None:
    empty = bpy.data.objects.new(name, None)
    empty.location = at
    link(empty)


def ease(t: float) -> float:
    t = min(1.0, max(0.0, t))
    return t * t * (3.0 - 2.0 * t)


def preview(path: str, camera_at: tuple, aim: tuple, lens_mm: float = 50.0) -> None:
    cam = link(bpy.data.objects.new("cam", bpy.data.cameras.new("cam")))
    cam.data.lens = lens_mm
    cam.location = camera_at
    cam.rotation_euler = (Vector(aim) - cam.location).to_track_quat("-Z", "Y").to_euler()
    sun = link(bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN")))
    sun.data.energy = 3.0
    sun.rotation_euler = (math.radians(40), 0, math.radians(30))
    scene = bpy.context.scene
    scene.camera = cam
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 24
    scene.render.resolution_x = 640
    scene.render.resolution_y = 400
    scene.render.filepath = path
    # A sky over a dark ground, for the metal to reflect: the view
    # direction's height picks the colour, a sharp horizon between.
    world = bpy.data.worlds.new("w")
    world.use_nodes = True
    nodes, links = world.node_tree.nodes, world.node_tree.links
    coord = nodes.new("ShaderNodeTexCoord")
    sep = nodes.new("ShaderNodeSeparateXYZ")
    half = nodes.new("ShaderNodeMath")
    half.operation = "MULTIPLY_ADD"
    half.inputs[1].default_value = 0.5
    half.inputs[2].default_value = 0.5
    ramp = nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].color = (0.18, 0.14, 0.1, 1.0)
    ramp.color_ramp.elements[1].color = (0.5, 0.65, 0.9, 1.0)
    ramp.color_ramp.elements[0].position = 0.49
    ramp.color_ramp.elements[1].position = 0.52
    links.new(coord.outputs["Generated"], sep.inputs[0])
    links.new(sep.outputs["Z"], half.inputs[0])
    links.new(half.outputs[0], ramp.inputs[0])
    links.new(ramp.outputs["Color"], nodes["Background"].inputs["Color"])
    scene.world = world
    bpy.ops.render.render(write_still=True)


def export(name: str, camera_at: tuple, aim: tuple, lens_mm: float = 50.0) -> None:
    """Writes art/models/<name>.blend and .png and the game's .glb."""
    bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(f"{ART_DIR}/{name}.blend"))
    bpy.ops.export_scene.gltf(filepath=os.path.abspath(f"{GAME_DIR}/{name}.glb"),
                              export_apply=True)
    preview(os.path.abspath(f"{ART_DIR}/{name}.png"), camera_at, aim, lens_mm)
