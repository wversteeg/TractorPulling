"""The sled operator's cab and the sled's wheels, built in Blender (bpy),
after the owner's photos: a tractor's cab, its glass leaning in between
painted pillars, a rounded roof with work lamps; a truck's tire on a
dished steel rim for the tandem, and a ribbed front tractor tire for the
transport wheels. Written as .blend and a preview to art/models/, and .glb
to app/godot/assets/models/.

Run from the repository root: python tools/models/sled_cab.py

Sizes in metres: the cab about its middle, x forward, y left, z up from
its floor; a wheel about its hub, its axle along y, its outer face towards
+y. Material slots by name, for the game to paint.
"""
import math

import bpy  # noqa: F401  first: bmesh comes with it
import bmesh
from mathutils import Vector

from parts import (amber, box, chrome, cylinder, export, frame, glass, join, lamp, lathe,
                   mesh_object, nominal, paint, paint_dark, reset, rim_paint, rubber, sled_paint,
                   socket_box, steel, tube)

# The cab [m]: half its length and width at the floor and under the roof,
# its sill (steel below it) and its height.
FLOOR = (0.7, 1.0)
UNDER_ROOF = (0.6, 0.88)
SILL_M = 0.3
CAB_M = 1.5
ROOF_M = 0.15
PILLAR_M = 0.035
# The wheels [m]: radius, width; the rim's radius.
TIRE = (0.75, 0.585, 0.46)
SMALL_TIRE = (0.4, 0.24, 0.24)


def at_height(z: float) -> tuple:
    t = z / CAB_M
    return tuple(a + (b - a) * t for a, b in zip(FLOOR, UNDER_ROOF))


def ring(z: float, inset: float = 0.0) -> list:
    x, y = at_height(z)
    x, y = x - inset, y - inset
    return [(x, y, z), (-x, y, z), (-x, -y, z), (x, -y, z)]


def shell(name: str, z0: float, z1: float, slot, inset: float = 0.0) -> None:
    bm = bmesh.new()
    low = [bm.verts.new(p) for p in ring(z0, inset)]
    high = [bm.verts.new(p) for p in ring(z1, inset)]
    for i in range(4):
        k = (i + 1) % 4
        bm.faces.new((low[i], low[k], high[k], high[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.normal_update()
    # Its faces out, whichever way they came: an open shell has no inside.
    for f in bm.faces:
        c = f.calc_center_median()
        if f.normal.x * c.x + f.normal.y * c.y < 0.0:
            f.normal_flip()
    mesh_object(name, bm, [slot], smooth=False)


def cab() -> None:
    box("floor", (0.0, 0.0, 0.03), (2.0 * FLOOR[0] + 0.04, 2.0 * FLOOR[1] + 0.04, 0.06), steel(),
        0.01, 1)
    shell("skirt", 0.04, SILL_M, paint(), -0.004)
    shell("glass", SILL_M, CAB_M, glass(), 0.012)
    # The pillars: the corners, the door's behind the middle, the sills.
    for sx in (-1.0, 1.0):
        for sy in (-1.0, 1.0):
            low, high = at_height(0.05), at_height(CAB_M)
            tube("pillar", [(sx * low[0], sy * low[1], 0.05), (sx * high[0], sy * high[1], CAB_M)],
                 PILLAR_M, paint(), 8)
    for sy in (-1.0, 1.0):
        low, high = at_height(SILL_M), at_height(CAB_M)
        tube("post", [(-0.22, sy * low[1], SILL_M), (-0.18, sy * high[1], CAB_M)], 0.024, frame(), 8)
        box("handle", (-0.12, sy * (at_height(0.62)[1] + 0.02), 0.62), (0.16, 0.025, 0.03), chrome(),
            0.0)
        # A mirror out on its arm ahead, and a grab rail by the door.
        x, y = at_height(1.25)
        tube("arm", [(x, sy * y, 1.3), (x + 0.12, sy * (y + 0.14), 1.3)], 0.012, frame(), 6)
        box("mirror", (x + 0.13, sy * (y + 0.12), 1.15), (0.04, 0.16, 0.28), frame(), 0.012, 1)
    for z in (SILL_M, CAB_M):
        points = ring(z)
        tube("sill", points + points[:1], 0.022, frame(), 8)
    # The roof: a rounded slab over the pillars, a lip of dark under it,
    # lamps along its front and back, a beacon on it.
    x, y = UNDER_ROOF[0] + 0.12, UNDER_ROOF[1] + 0.09
    box("gutter", (0.0, 0.0, CAB_M + 0.02), (2.0 * x - 0.06, 2.0 * y - 0.06, 0.05), frame(), 0.0)
    box("roof", (0.0, 0.0, CAB_M + 0.03 + ROOF_M / 2.0), (2.0 * x, 2.0 * y, ROOF_M), paint(), 0.06,
        3)
    for sy in (-0.72, -0.4, 0.4, 0.72):
        cylinder("ring", (x, sy, CAB_M + 0.1), 0.06, 0.05, frame(), "x", 14)
        cylinder("lamp", (x + 0.02, sy, CAB_M + 0.1), 0.047, 0.03, lamp(), "x", 14)
    for sy in (-0.7, 0.7):
        cylinder("lamp", (-x - 0.004, sy, CAB_M + 0.1), 0.047, 0.03, lamp(), "x", 14)
    cylinder("beacon", (-0.3, 0.6, CAB_M + ROOF_M + 0.08), 0.055, 0.12, amber(), "z", 14)
    # Inside: the seat, the console with its levers, the column's screen.
    box("stand", (-0.15, 0.0, 0.23), (0.3, 0.35, 0.36), frame(), 0.0)
    box("seat", (-0.15, 0.0, 0.45), (0.45, 0.45, 0.1), rubber(), 0.03, 2)
    box("seat_back", (-0.42, 0.0, 0.8), (0.1, 0.44, 0.62), rubber(), 0.04, 2)
    box("console", (0.1, -0.45, 0.4), (0.6, 0.22, 0.7), frame(), 0.02, 1)
    for x in (0.0, 0.12, 0.24):
        tube("lever", [(x, -0.45, 0.74), (x + 0.03, -0.45, 0.92)], 0.01, chrome(), 6)
    box("screen", (0.48, -0.45, 0.95), (0.03, 0.26, 0.2), frame(), 0.0)
    nominal(-FLOOR[0], FLOOR[0], FLOOR[1], 0.0, CAB_M)


def wheel(size: tuple, tread, bolts: int, holes: int, sides: int) -> None:
    """A tire and its dished rim: the carcass a lathe closed at the beads,
    `tread` the grooves round it as (y share, half width) pairs."""
    radius, width, rim = size
    half = width / 2.0
    crown = [(radius, half * 0.8)]
    for y, groove in tread:
        at = y * half
        crown += [(radius, at + groove), (radius - 0.014, at + groove * 0.6),
                  (radius - 0.014, at - groove * 0.6), (radius, at - groove)]
    crown += [(radius, -half * 0.8)]
    shoulder = 0.045 * radius / 0.75
    side = [(rim, half * 0.78), (rim + 0.02, half * 0.94), ((rim + radius) / 2.0, half),
            (radius - 2.2 * shoulder, half * 0.98), (radius - 0.7 * shoulder, half * 0.92)]
    lathe("tire", side + crown + [(r, -y) for r, y in reversed(side)], rubber(), sides)
    face = half * 0.66
    # The rim: its lip proud of the bead, the barrel in, the disc coned
    # out to the bolts and the hub, and a plain back.
    lathe("rim", [(0.0, face), (rim * 0.34, face), (rim * 0.62, face - 0.01),
                  (rim * 0.86, face - 0.12), (rim - 0.03, face - 0.1), (rim - 0.018, half * 0.86),
                  (rim + 0.004, half * 0.86), (rim + 0.004, half * 0.72)], rim_paint(), sides)
    lathe("back", [(rim + 0.004, -half * 0.8), (rim + 0.004, -half * 0.3), (0.0, -half * 0.3)],
          frame(), max(16, sides // 2))
    for i in range(bolts):
        a = 2.0 * math.pi * i / bolts
        cylinder("bolt", (rim * 0.5 * math.cos(a), face + 0.002, rim * 0.5 * math.sin(a)),
                 rim * 0.04, 0.03, chrome(), "y", 6)
    # The hand holes, dark ovals in the cone.
    for i in range(holes):
        a = 2.0 * math.pi * (i + 0.5) / holes
        r = rim * 0.735
        hole = cylinder("hole", (r * math.cos(a), face - 0.06, r * math.sin(a)), rim * 0.075,
                        0.012, frame(), "y", 10)
        # Turned to lie on the cone's slope.
        slope = math.atan2(0.11, rim * 0.24)
        hole.rotation_mode = "QUATERNION"
        normal = Vector((math.cos(a) * math.sin(slope), math.cos(slope), math.sin(a) * math.sin(slope)))
        hole.rotation_quaternion = normal.to_track_quat("Z", "Y")
    cylinder("hub", (0.0, face + 0.02, 0.0), rim * 0.22, 0.06, frame(), "y", 16)
    cylinder("cap", (0.0, face + 0.045, 0.0), rim * 0.13, 0.06, chrome(), "y", 14)
    socket_box((-radius, -half, -radius), (radius, half, radius))


def big_wheel() -> None:
    wheel(TIRE, ((0.5, 0.012), (0.0, 0.012), (-0.5, 0.012)), 10, 8, 48)
    # The shoulders' blocks, a cut across each edge of the tread.
    radius, width, _ = TIRE
    count = 40
    for i in range(count):
        a = 2.0 * math.pi * i / count
        for side in (-1.0, 1.0):
            block = box("block", (0.0, 0.0, 0.0), (0.075, width * 0.15, 0.03), rubber(), 0.0)
            block.rotation_euler = (0.0, a, 0.0)
            r = radius - 0.006
            block.location = (r * math.sin(a), side * width * 0.4, r * math.cos(a))


def small_wheel() -> None:
    wheel(SMALL_TIRE, ((0.6, 0.016), (0.2, 0.016), (-0.2, 0.016), (-0.6, 0.016)), 6, 0, 36)


def main() -> None:
    for name, build, camera, aim in (
            ("sled_cab", cab, (3.6, 3.2, 2.4), (0.0, 0.0, 0.8)),
            ("sled_wheel", big_wheel, (1.6, 2.6, 0.9), (0.0, 0.0, 0.0)),
            ("sled_small_wheel", small_wheel, (0.9, 1.4, 0.5), (0.0, 0.0, 0.0))):
        reset()
        sled_paint()
        build()
        join(name)
        export(name, camera, aim)


if __name__ == "__main__":
    main()
