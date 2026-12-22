"""A Super Stock's own parts beside its bonnet (super_stock_bonnets.py),
built in Blender (bpy) after the owner's photos: its short, wide exhaust
stacks, open pipes cut at a slant or flat, and its wide weight box, a
smooth middle and a rounded end (the game puts the ballast's plates
between the two, and mirrors the end). Written as .blend and previews to
art/models/, and .glb to app/godot/assets/models/.

Run from the repository root: python tools/models/super_stock_parts.py

Sizes in metres; x forward, y left, z up from the part's bottom.
"""
import math

import bpy  # first: bmesh comes with it
import bmesh

from parts import box, box_finish, export, grille, mesh_object, reset, socket, stack

STACK_RADIUS_M = 0.1
STACK_WALL_M = 0.006
STACK_HEIGHT_M = 0.6
# The slant's drop from front to back; how deep the open pipe is drawn.
STACK_SLANT_M = 0.13
STACK_OPEN_M = 0.35
STACK_SIDES = 40

BOX_LENGTH_M = 0.485
BOX_WIDTH_M = 1.14
BOX_HEIGHT_M = 0.44
BOX_END_WIDTH_M = 0.17
# The end's front corner, rounded; its back one, barely.
END_FRONT_ROUND_M = 0.15
END_BACK_ROUND_M = 0.03
CORNER_POINTS = 10


def pipe(slant_m: float) -> None:
    def ring(bm, radius: float, z: float, slanted: bool) -> list:
        out = []
        for i in range(STACK_SIDES):
            a = 2.0 * math.pi * i / STACK_SIDES
            x, y = radius * math.cos(a), radius * math.sin(a)
            drop = slant_m * (0.5 - x / (2.0 * STACK_RADIUS_M)) if slanted else 0.0
            out.append(bm.verts.new((x, y, z - drop)))
        return out
    bm = bmesh.new()
    inner_m = STACK_RADIUS_M - STACK_WALL_M
    rings = [ring(bm, STACK_RADIUS_M, 0.0, False),
             ring(bm, STACK_RADIUS_M, STACK_HEIGHT_M, True),
             ring(bm, inner_m, STACK_HEIGHT_M, True),
             ring(bm, inner_m, STACK_HEIGHT_M - STACK_OPEN_M, False)]
    for k, (low, high) in enumerate(zip(rings, rings[1:])):
        for i in range(STACK_SIDES):
            j = (i + 1) % STACK_SIDES
            face = bm.faces.new((low[i], low[j], high[j], high[i]))
            face.material_index = 1 if k == 2 else 0
    bm.faces.new(rings[-1]).material_index = 1
    obj = mesh_object("stack", bm, [stack(), grille()])
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(40))


def weight_box() -> None:
    box("box", (BOX_LENGTH_M / 2.0, 0.0, BOX_HEIGHT_M / 2.0),
        (BOX_LENGTH_M, BOX_WIDTH_M, BOX_HEIGHT_M), box_finish(), 0.012)
    # A dark band low across the front, where the tow hook hides.
    box("slot", (BOX_LENGTH_M, 0.0, BOX_HEIGHT_M * 0.2),
        (0.012, BOX_WIDTH_M * 0.5, 0.05), grille(), 0.004)


def weight_box_end() -> None:
    """The left end: flat inside (y = 0), rounded to the front."""
    outline = [(0.0, 0.0)]
    for centre, radius, start in (
            ((END_BACK_ROUND_M, BOX_END_WIDTH_M - END_BACK_ROUND_M), END_BACK_ROUND_M, math.pi),
            ((BOX_LENGTH_M - END_FRONT_ROUND_M, BOX_END_WIDTH_M - END_FRONT_ROUND_M),
             END_FRONT_ROUND_M, math.pi / 2.0)):
        for i in range(CORNER_POINTS + 1):
            a = start - math.pi / 2.0 * i / CORNER_POINTS
            outline.append((centre[0] + radius * math.cos(a), centre[1] + radius * math.sin(a)))
    outline.append((BOX_LENGTH_M, 0.0))
    bm = bmesh.new()
    low = [bm.verts.new((x, y, 0.0)) for x, y in outline]
    high = [bm.verts.new((x, y, BOX_HEIGHT_M)) for x, y in outline]
    bm.faces.new(low)
    bm.faces.new(high)
    for i in range(len(outline)):
        j = (i + 1) % len(outline)
        bm.faces.new((low[i], low[j], high[j], high[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    obj = mesh_object("end", bm, [box_finish()])
    b = obj.modifiers.new("round", "BEVEL")
    b.width = 0.012
    b.segments = 3
    b.limit_method = "ANGLE"
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(40))


def main() -> None:
    builds = {
        "stack_slant": (lambda: pipe(STACK_SLANT_M), (1.0, -1.2, 1.3), (0.0, 0.0, 0.35)),
        "stack_flat": (lambda: pipe(0.0), (1.0, -1.2, 1.3), (0.0, 0.0, 0.35)),
        "weight_box": (weight_box, (2.0, -1.6, 1.0), (0.24, 0.0, 0.2)),
        "weight_box_end": (weight_box_end, (1.3, 1.1, 0.8), (0.24, 0.08, 0.2)),
    }
    for name, (build, camera_at, aim) in builds.items():
        reset()
        build()
        socket("socket_back", (0.0, 0.0, 0.0))
        export(name, camera_at, aim)


if __name__ == "__main__":
    main()
