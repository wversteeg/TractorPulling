"""The farm tractors' other parts, built in Blender (bpy): the engine and
gearbox under the hood, the closed cab with a flat or a rounded roof, the
rear fenders (round, or a flat top), the steel rims and the exhaust with
its silencer. Each is written as .blend and a preview to art/models/, and
.glb to app/godot/assets/models/.

Run from the repository root: python tools/models/farm_parts.py

Sizes in metres; x forward, y left, z up. Material slots by name, for the
game to paint: paint_main, trim, rim, iron, engine, frame, grille, chrome,
stack, glass, lamp, tail_lamp, amber, aluminium.
"""
import math

from parts import (aluminium, amber, box, chrome, cylinder, engine, export, frame, glass, iron,
                   join, lathe, prism, reset, rim_paint, sheet, socket, socket_box, stack,
                   tail_lamp, trim, tube, paint)


def farm_engine() -> None:
    """From the gearbox under the cab to the front axle's support, z from
    the rear axle's height: a four-cylinder diesel, its manifold and turbo
    on the right, its injection pump and filters on the left."""
    # The gearbox, its bell housing flaring to the engine.
    box("gearbox", (0.75, 0.0, 0.0), (0.5, 0.36, 0.42), iron(), 0.03, 2)
    cylinder("bell", (1.04, 0.0, 0.02), 0.25, 0.12, iron(), "x", 20)
    for i in range(8):
        a = 2.0 * math.pi * i / 8
        cylinder("bolt", (1.11, 0.225 * math.cos(a), 0.02 + 0.225 * math.sin(a)), 0.014, 0.03,
                 chrome(), "x", 6)
    # The block, the ribbed sump below it and the head above.
    box("block", (1.48, 0.0, 0.06), (0.74, 0.32, 0.36), engine(), 0.02, 2)
    box("sump", (1.46, 0.0, -0.19), (0.66, 0.26, 0.16), iron(), 0.03, 2)
    box("sump_rail", (1.48, 0.0, -0.115), (0.76, 0.36, 0.025), iron(), 0.006, 1)
    for i in range(5):
        for side in (-1.0, 1.0):
            box("rib", (1.17 + i * 0.155, side * 0.165, 0.03), (0.022, 0.025, 0.26), engine(),
                0.006, 1)
    box("head", (1.48, 0.0, 0.28), (0.7, 0.26, 0.1), iron(), 0.015, 1)
    # The right: a cast manifold's four branches into a log, the turbo.
    for i in range(4):
        cylinder("branch", (1.24 + i * 0.16, -0.18, 0.2), 0.026, 0.1, iron(), "y", 10)
    cylinder("log", (1.48, -0.225, 0.2), 0.034, 0.58, iron(), "x", 12)
    cylinder("turbine", (1.42, -0.24, 0.11), 0.07, 0.06, iron(), "x", 18)
    cylinder("compressor", (1.51, -0.24, 0.11), 0.078, 0.06, aluminium(), "x", 18)
    tube("oil_line", [(1.46, -0.24, 0.05), (1.47, -0.23, -0.04), (1.5, -0.17, -0.09)], 0.009,
         chrome(), 6)
    # The left: the pump with its lines, filters, the starter.
    box("pump", (1.62, 0.21, 0.09), (0.24, 0.1, 0.12), aluminium(), 0.012, 2)
    for i in range(4):
        x = 1.55 + i * 0.045
        tube("line", [(x, 0.21, 0.15), (x - 0.03, 0.215, 0.24), (1.24 + i * 0.16, 0.14, 0.29)],
             0.006, chrome(), 4)
    for x in (1.29, 1.39):
        cylinder("filter", (x, 0.225, 0.06), 0.042, 0.15, trim(), "z", 14)
        cylinder("filter_top", (x, 0.225, 0.145), 0.046, 0.025, aluminium(), "z", 14)
    cylinder("starter", (1.35, 0.21, -0.08), 0.045, 0.2, frame(), "x", 14)
    # The front: the fan's pulleys and belt, the radiator, the axle's
    # support reaching out to the nose.
    cylinder("pulley", (1.885, 0.0, 0.0), 0.085, 0.04, iron(), "x", 18)
    cylinder("fan_hub", (1.9, 0.0, 0.2), 0.05, 0.05, iron(), "x", 14)
    cylinder("alternator", (1.84, -0.2, 0.14), 0.055, 0.12, aluminium(), "x", 14)
    tube("belt", [(1.888, 0.08, 0.0), (1.888, 0.045, 0.2), (1.888, -0.05, 0.215),
                  (1.888, -0.24, 0.16), (1.888, -0.08, -0.03), (1.888, 0.0, -0.085),
                  (1.888, 0.08, 0.0)], 0.009, frame(), 4)
    box("radiator", (2.07, 0.0, 0.1), (0.09, 0.5, 0.44), frame(), 0.01, 1)
    tube("hose", [(1.8, 0.05, 0.28), (1.95, 0.08, 0.3), (2.04, 0.1, 0.28)], 0.025, frame(), 8)
    for side in (-1.0, 1.0):
        prism("support", [(1.78, -0.16), (2.55, -0.17), (2.55, -0.04), (2.1, -0.04), (1.95, 0.06),
                          (1.78, 0.06)], side * 0.15, side * 0.2, iron())
    box("support_front", (2.53, 0.0, -0.1), (0.05, 0.4, 0.14), iron(), 0.01, 1)
    # Beside the gearbox: the steps up to the cab.
    for side in (-1.0, 1.0):
        for z, y in ((-0.34, 0.5), (-0.08, 0.46)):
            box("step", (0.72, side * y, z), (0.28, 0.2, 0.02), frame(), 0.005, 1)
        for x in (0.59, 0.85):
            tube("hanger", [(x, side * 0.42, 0.33), (x, side * 0.42, -0.05),
                            (x, side * 0.46, -0.34)], 0.012, frame(), 6)
    join("engine")
    # The pads the side weights bolt to, ahead of the rear wheels, out to
    # the engine's width (TractorView's AHEAD_*): a mesh of its own.
    pads = [box("pad", (1.07, side * 0.2, -0.05), (0.28, 0.1, 0.16), iron(), 0.008, 1)
            for side in (-1.0, 1.0)]
    join("WeightMount", pads)
    socket_box((0.5, -0.25, -0.225), (2.5, 0.25, 0.325))
    export("farm_engine", (3.3, -2.2, 0.9), (1.45, 0.0, 0.0), 60.0)


# The cab's own box: its glass from the floor to the roof.
CAB_LENGTH_M = 1.1
CAB_WIDTH_M = 1.2
CAB_HEIGHT_M = 1.4
CAB_POST_M = 0.055
CAB_SILL_M = 0.55              # the back window's, from the floor
CAB_ROOF_M = 0.12
CAB_OVERHANG_M = 0.08


def farm_cab(rounded: bool) -> None:
    """The cab from its floor up, its middle at x = 0: posts, doors with
    rounded frames, glass all round, a roof in the trim. The glass, roof,
    back wall and mirrors are meshes of their own, by name."""
    hx, hy, h = CAB_LENGTH_M / 2.0, CAB_WIDTH_M / 2.0, CAB_HEIGHT_M
    parts = []
    for x in (-hx, hx):
        for side in (-1.0, 1.0):
            parts.append(box("post", (x, side * hy, h / 2), (CAB_POST_M, CAB_POST_M, h), frame(),
                             0.014, 2))
    for side in (-1.0, 1.0):
        # The door: a bent tube frame inside the posts, its sill.
        r, a, b, low, top = 0.09, -hx + 0.2, hx - 0.05, 0.05, h - 0.06
        y = side * (hy + 0.012)
        path = []
        for cx, cz, start in ((b - r, top - r, 0.0), (a + r, top - r, 90.0), (a + r, low + r, 180.0),
                              (b - r, low + r, 270.0)):
            for i in range(5):
                t = math.radians(start + 90.0 * i / 4)
                path.append((cx + r * math.cos(t), y, cz + r * math.sin(t)))
        parts.append(tube("door", path + path[:1], 0.017, frame(), 6))
        parts.append(box("sill", (0.0, side * hy, 0.0), (CAB_LENGTH_M, CAB_POST_M, CAB_POST_M),
                         frame(), 0.012, 1))
        for z in (0.35, 1.05):
            parts.append(box("hinge", (a - 0.02, side * (hy + 0.03), z), (0.07, 0.03, 0.04),
                             frame(), 0.006, 1))
        parts.append(box("handle", (b - 0.04, side * (hy + 0.04), 0.62), (0.13, 0.025, 0.028),
                         chrome(), 0.008, 1))
        parts.append(tube("grab", [(hx + 0.02, side * (hy + 0.03), 0.35),
                                   (hx + 0.055, side * (hy + 0.055), 0.42),
                                   (hx + 0.055, side * (hy + 0.055), 0.9),
                                   (hx + 0.02, side * (hy + 0.03), 0.97)], 0.012, chrome(), 6))
        # Beside the hood, the screen's foot in the paint.
        parts.append(box("shoulder", (hx, side * (hy - 0.14), 0.09), (0.05, 0.28, 0.24), paint(),
                         0.012, 2))
        parts.append(tube("mirror_arm", [(hx, side * hy, h - 0.2),
                                         (hx + 0.03, side * (hy + 0.27), h - 0.2),
                                         (hx + 0.03, side * (hy + 0.3), h - 0.26)], 0.011,
                          frame(), 6))
        box("Mirror", (hx + 0.03, side * (hy + 0.31), h - 0.37), (0.045, 0.17, 0.25), frame(),
            0.018, 2)
        parts.append(box("mirror_glass", (hx + 0.005, side * (hy + 0.31), h - 0.37),
                         (0.006, 0.14, 0.22), chrome(), 0.0))
        parts.append(box("tail", (-hx - 0.035, side * (hy - 0.1), CAB_SILL_M - 0.1),
                         (0.03, 0.12, 0.07), tail_lamp(), 0.008, 1))
    for x, z in ((-hx, CAB_SILL_M), (-hx, h - 0.02), (hx, h - 0.02), (hx, 0.0)):
        parts.append(box("rail", (x, 0.0, z), (CAB_POST_M, CAB_WIDTH_M, CAB_POST_M), frame(),
                         0.012, 1))
    for side in (-1.0, 1.0):
        parts.append(box("roof_rail", (0.0, side * hy, h - 0.02),
                         (CAB_LENGTH_M, CAB_POST_M, CAB_POST_M), frame(), 0.012, 1))
    parts.append(box("lining", (0.0, 0.0, h - 0.005), (CAB_LENGTH_M + 0.03, CAB_WIDTH_M + 0.03,
                                                       0.03), frame(), 0.0))
    # The wiper, parked along the top, out of the driver's sight.
    parts.append(box("wiper", (hx + 0.02, 0.28, h - 0.065), (0.012, 0.4, 0.014), frame(), 0.0))
    parts.append(cylinder("wiper_motor", (hx + 0.02, 0.1, h - 0.03), 0.03, 0.05, frame(), "x", 10))
    parts.append(box("plate", (-hx - 0.03, 0.0, CAB_SILL_M - 0.16), (0.012, 0.32, 0.1), trim(),
                     0.004, 1))
    join("CabFrame", parts)
    box("CabBackWall", (-hx, 0.0, CAB_SILL_M / 2), (0.03, CAB_WIDTH_M - 0.02, CAB_SILL_M), paint(),
        0.004, 1)
    for name, at, size in (
            ("Front", (hx, 0.0, h / 2), (0.012, CAB_WIDTH_M, h)),
            ("Back", (-hx, 0.0, (CAB_SILL_M + h) / 2), (0.012, CAB_WIDTH_M, h - CAB_SILL_M)),
            ("Left", (0.0, hy, h / 2), (CAB_LENGTH_M, 0.012, h)),
            ("Right", (0.0, -hy, h / 2), (CAB_LENGTH_M, 0.012, h))):
        box("CabGlass" + name, at, size, glass(), 0.0)
    # The roof: a pressed lid with a brow over the screen.
    length, width = CAB_LENGTH_M + 2 * CAB_OVERHANG_M, CAB_WIDTH_M + 2 * CAB_OVERHANG_M
    lid = [box("lid", (0.0, 0.0, h + CAB_ROOF_M / 2), (length, width, CAB_ROOF_M), trim(),
               0.055 if rounded else 0.03, 4)]
    if rounded:
        lid.append(box("crown", (-0.02, 0.0, h + CAB_ROOF_M + 0.02), (length - 0.14, width - 0.14,
                                                                     0.11), trim(), 0.05, 4))
    else:
        for y in (-0.3, 0.0, 0.3):
            lid.append(box("rib", (-0.03, y, h + CAB_ROOF_M), (length - 0.3, 0.1, 0.024), trim(),
                           0.01, 1))
    lid.append(box("brow", (length / 2 + 0.01, 0.0, h + 0.03), (0.1, width - 0.12, 0.05), trim(),
                   0.02, 2))
    join("CabRoof", lid)
    socket_box((-hx, -hy, 0.0), (hx, hy, h))
    export("farm_cab_round" if rounded else "farm_cab_flat", (3.0, -3.0, 1.9), (0.0, 0.0, 0.75))


# The tire the fenders are built over; the game scales them to the
# tractor's (TractorView.FARM_FENDER_TIRE_*).
FENDER_TIRE_RADIUS_M = 0.8
FENDER_HALF_WIDTH_M = 0.285


def farm_fender(flat: bool) -> None:
    """The right-hand rear fender, the axle at the origin, its inner wall
    towards +y down to the axle housing, its outer edge turned down; tail
    and side lamps on it."""
    r = FENDER_TIRE_RADIUS_M
    path = []
    if flat:
        # A flat top, rounding down to a short slope at each end.
        top = r + 0.07
        corners = [(-0.93, 0.44), (-0.6, top), (0.36, top), (0.8, 0.5)]
        path.append(corners[0])
        for p, c, n in ((corners[0], corners[1], corners[2]), (corners[1], corners[2],
                                                               corners[3])):
            def toward(q: tuple, reach: float) -> tuple:
                d = math.hypot(q[0] - c[0], q[1] - c[1])
                return (c[0] + (q[0] - c[0]) * reach / d, c[1] + (q[1] - c[1]) * reach / d)
            a, b = toward(p, 0.17), toward(n, 0.17)
            for i in range(7):
                t = i / 6
                path.append(tuple((1 - t) ** 2 * a[k] + 2 * t * (1 - t) * c[k] + t * t * b[k]
                                  for k in (0, 1)))
        path.append(corners[-1])
    else:
        for i in range(25):
            a = math.radians(152.0 - 134.0 * i / 24)
            path.append(((r + 0.11) * math.cos(a), (r + 0.11) * math.sin(a)))
    w = FENDER_HALF_WIDTH_M
    rows = []
    for x, z in path:
        d = math.hypot(x, z)
        ux, uz = x / d, z / d
        # Across: the outer edge turned down, rounded; the inner straight.
        rows.append([(x - ux * drop, y, z - uz * drop) for y, drop in
                     ((-w, 0.07), (-w, 0.03), (-w + 0.012, 0.008), (-w + 0.035, 0.0), (0.0, 0.0),
                      (w, 0.0))])
    sheet("fender", rows, 0.014, paint())
    # The inner wall: from the top's inner edge in to the axle housing.
    wall = []
    for x, z in path:
        d = math.hypot(x, z)
        low = 0.3
        wall.append([(x, w, z), (x * low / d, w, max(0.12, z * low / d))])
    sheet("wall", wall, 0.014, paint(), smooth=False)
    # A pressed bead along the top, inboard of the edge.
    bead = [(x * (1 + 0.004 / math.hypot(x, z)), -w + 0.09, z * (1 + 0.004 / math.hypot(x, z)))
            for x, z in path]
    tube("bead", bead, 0.01, paint(), 6)
    back = path[2] if not flat else path[1]
    front = path[-3]
    box("tail", (back[0] - 0.02, -w + 0.12, back[1] + 0.03), (0.05, 0.13, 0.08), tail_lamp(), 0.012,
        2)
    box("amber", (front[0] + 0.0, -w + 0.1, front[1] + 0.05), (0.06, 0.09, 0.06), amber(), 0.012, 2)
    join("fender")
    socket("socket_axle", (0.0, 0.0, 0.0))
    export("farm_fender_flat" if flat else "farm_fender_round", (1.9, -2.4, 1.5), (0.0, 0.0, 0.5))


def farm_rim(rear: bool) -> None:
    """A steel rim 1 m across and 1 m wide (as tools/models/rims.py's): a
    pressed centre dished in from the face, a closed body as they are. The
    rear's is bolted to lugs in the rim, the front's has round holes."""
    face = 0.2 if rear else 0.28
    lathe("rim", [(0.0, face), (0.2, face), (0.24, face - 0.03), (0.34, face - 0.09),
                  (0.4, face - 0.06), (0.425, face), (0.43, 0.38), (0.455, 0.42), (0.46, 0.49),
                  (0.48, 0.515), (0.5, 0.5), (0.5, 0.44), (0.47, 0.4), (0.47, -0.4), (0.5, -0.44),
                  (0.5, -0.5), (0.45, -0.5), (0.42, face - 0.16), (0.34, face - 0.17),
                  (0.0, face - 0.08)], rim_paint(), 48)
    count = 8
    for i in range(count):
        a = 2.0 * math.pi * (i + 0.5) / count
        c, s = math.cos(a), math.sin(a)
        if rear:
            lug = box("lug", (0.395 * c, face + 0.0, 0.395 * s), (0.08, 0.16, 0.07), rim_paint(),
                      0.012, 1)
            lug.rotation_euler = (0.0, -a, 0.0)
            cylinder("lug_bolt", (0.375 * c, face + 0.09, 0.375 * s), 0.016, 0.04, chrome(), "y", 6)
        else:
            cylinder("hole", (0.3 * c, face - 0.045, 0.3 * s), 0.034, 0.05, frame(), "y", 14)
    for i in range(8 if rear else 6):
        a = 2.0 * math.pi * i / (8 if rear else 6)
        cylinder("bolt", (0.15 * math.cos(a), face + 0.015, 0.15 * math.sin(a)), 0.02, 0.05,
                 chrome(), "y", 6)
    cylinder("hub", (0.0, face + 0.06, 0.0), 0.085, 0.14, rim_paint(), "y", 20)
    cylinder("cap", (0.0, face + 0.14, 0.0), 0.06, 0.05, iron(), "y", 16)
    join("rim")
    socket("socket_axle", (0.0, 0.0, 0.0))
    export("farm_rim_rear" if rear else "farm_rim_front", (0.6, 2.2, 0.5), (0.0, 0.0, 0.0))


def farm_exhaust() -> None:
    """An upright exhaust 1 m long, its foot at z = 0: the silencer's can
    round its lower half, a heat shield on that, a rain flap ajar on top."""
    r = 0.055
    cylinder("pipe", (0.0, 0.0, 0.5), r * 0.72, 1.0, stack(), "z", 16)
    cylinder("can", (0.0, 0.0, 0.37), r * 1.45, 0.42, frame(), "z", 20)
    for z in (0.15, 0.59):
        cylinder("cone", (0.0, 0.0, z), r * 1.15, 0.04, frame(), "z", 20)
    cylinder("clamp", (0.0, 0.0, 0.66), r * 0.86, 0.025, chrome(), "z", 16)
    flap = cylinder("flap", (-0.035, 0.0, 1.03), r * 0.85, 0.008, frame(), "z", 16)
    flap.rotation_euler = (0.0, math.radians(55), 0.0)
    box("hinge", (-0.045, 0.0, 0.985), (0.02, 0.03, 0.04), frame(), 0.004, 1)
    join("exhaust")
    socket_box((-r, -r, 0.0), (r, r, 1.0))
    export("farm_exhaust", (1.4, -1.6, 1.0), (0.0, 0.0, 0.5))


def main() -> None:
    for build in (farm_engine, lambda: farm_cab(False), lambda: farm_cab(True),
                  lambda: farm_fender(False), lambda: farm_fender(True), lambda: farm_rim(True),
                  lambda: farm_rim(False), farm_exhaust):
        reset()
        build()


if __name__ == "__main__":
    main()
