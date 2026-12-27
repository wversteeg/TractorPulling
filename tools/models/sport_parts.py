"""The Sport classes' other parts, built in Blender (bpy), after the owner's
photos: the open engine with its headers and turbo, the frame out to the
bumper, the bumper, the smooth deep rims, the fenders low over the tires,
the roll bar, the narrow cage and the straight stack. Each is written as
.blend and a preview to art/models/, and .glb to app/godot/assets/models/.

Run from the repository root: python tools/models/sport_parts.py

Sizes in metres; x forward, y left, z up. Material slots by name, for the
game to paint: paint_main, rail (the frame's finish), rim, cage, iron,
engine, frame, chrome, aluminium, stack, tail_lamp.
"""
import math

import bpy

from parts import (aluminium, arc, box, cage, chrome, cylinder, engine, export, frame, iron, join,
                   lathe, material, paint, reset, rim_paint, sheet, socket, socket_box, stack,
                   tail_lamp, tube)


def rail() -> bpy.types.Material:
    return material("rail", (0.3, 0.3, 0.32), 0.45, 0.4)


def sport_engine() -> None:
    """An inline six 1.35 m long and 0.4 m wide, z up from its sump: on the
    right six polished headers sweeping down and back into the turbo, on
    the left the injection pump, its lines and the intake."""
    box("sump", (0.66, 0.0, 0.07), (1.06, 0.26, 0.14), iron(), 0.03, 2)
    box("block", (0.66, 0.0, 0.25), (1.16, 0.3, 0.26), engine(), 0.02, 2)
    box("head", (0.66, 0.0, 0.42), (1.14, 0.24, 0.1), iron(), 0.012, 1)
    for i in range(6):
        x = 0.2 + i * 0.185
        # Each cylinder's own cover, with its bolt.
        box("cover", (x, 0.0, 0.5), (0.15, 0.17, 0.08), chrome(), 0.02, 2)
        cylinder("cover_bolt", (x, 0.0, 0.548), 0.013, 0.025, frame(), "z", 6)
        box("rib", (x, 0.155, 0.24), (0.03, 0.02, 0.2), engine(), 0.006, 1)
        box("rib", (x, -0.155, 0.24), (0.03, 0.02, 0.2), engine(), 0.006, 1)
        # The header: out of the head, bending down and back.
        tube("header", [(x, -0.11, 0.42), (x, -0.17, 0.425), (x - 0.01, -0.22, 0.41),
                        (x - 0.035, -0.25, 0.37), (x - 0.07, -0.255, 0.32),
                        (x - 0.12, -0.245, 0.275), (x - 0.19, -0.24, 0.25)], 0.024, chrome(), 10)
        box("flange", (x, -0.13, 0.42), (0.075, 0.018, 0.075), iron(), 0.005, 1)
        # The injector's line over from the pump.
        tube("line", [(0.55 + i * 0.03, 0.21, 0.31), (0.55 + i * 0.03, 0.2, 0.4),
                      (x, 0.15, 0.47), (x, 0.09, 0.5)], 0.006, chrome(), 4)
    tube("collector", [(1.0, -0.24, 0.255), (0.6, -0.24, 0.25), (0.2, -0.24, 0.245),
                       (0.02, -0.235, 0.25)], 0.034, chrome(), 12)
    # The turbo at the collector's front end, its intake open ahead.
    cylinder("turbine", (1.06, -0.24, 0.3), 0.085, 0.09, iron(), "x", 22)
    cylinder("bearing", (1.13, -0.24, 0.3), 0.04, 0.07, iron(), "x", 14)
    cylinder("compressor", (1.2, -0.24, 0.3), 0.1, 0.08, aluminium(), "x", 24)
    lathe_x("intake", [(0.055, 1.24), (0.055, 1.29), (0.075, 1.33), (0.085, 1.33), (0.068, 1.285),
                       (0.068, 1.24)], (-0.24, 0.3), aluminium())
    tube("boost", [(1.2, -0.17, 0.36), (1.22, -0.1, 0.4), (1.25, 0.02, 0.41), (1.24, 0.14, 0.4),
                   (1.15, 0.2, 0.4)], 0.035, aluminium(), 12)
    # The left: the intake's log, the pump, two filters.
    cylinder("log", (0.68, 0.2, 0.41), 0.045, 1.0, aluminium(), "x", 16)
    box("pump", (0.62, 0.2, 0.25), (0.3, 0.1, 0.12), aluminium(), 0.012, 2)
    for x in (0.95, 1.06):
        cylinder("filter", (x, 0.2, 0.2), 0.045, 0.16, chrome(), "z", 16)
    # The front: the damper, the belt's pulleys, the fan's shroud and
    # the radiator behind the grille.
    cylinder("damper", (1.27, 0.0, 0.16), 0.09, 0.05, chrome(), "x", 24)
    cylinder("pulley", (1.27, 0.0, 0.36), 0.05, 0.04, iron(), "x", 16)
    join("engine")
    socket_box((0.0, -0.2, 0.0), (1.35, 0.2, 0.6))
    export("sport_engine", (2.6, -2.2, 1.2), (0.65, 0.0, 0.28), 60.0)


def lathe_x(name: str, profile: list, centre: tuple, slot) -> None:
    """A surface of revolution round a line along x through `centre`
    (y, z), its profile (radius, x), from the inside out."""
    turned = lathe(name, [(r, -x) for r, x in profile], slot, 24)
    # lathe() turns about y: a quarter turn puts its axis along x.
    turned.rotation_euler = (0.0, 0.0, math.pi / 2)
    turned.location = (0.0, centre[0], centre[1])


def sport_frame() -> None:
    """Two rails 2 m long and 0.16 m high, 0.5 m over their outsides, with
    the plates and tubes between them. The rails are a mesh of their own:
    the side weights bolt to them (TractorView's AHEAD_*)."""
    rails = []
    for side in (-1.0, 1.0):
        rails.append(box("rail", (1.0, side * 0.225, 0.08), (2.0, 0.05, 0.16), rail(), 0.008, 2))
    join("WeightMount", rails)
    parts = []
    for side in (-1.0, 1.0):
        for x in (0.95, 1.1, 1.25):
            parts.append(cylinder("hole", (x, side * 0.248, 0.08), 0.038, 0.006, frame(), "y", 18))
        for x in (0.06, 0.14, 1.5, 1.58, 1.94):
            for z in (0.045, 0.115):
                parts.append(cylinder("bolt", (x, side * 0.252, z), 0.011, 0.012, chrome(), "y",
                                      6))
    for x in (0.35, 0.9, 1.4, 1.9):
        parts.append(cylinder("cross", (x, 0.0, 0.05), 0.028, 0.42, rail(), "y", 12))
    # Under the nose: the plate the axle's pivot hangs from.
    parts.append(box("axle_plate", (1.54, 0.0, -0.03), (0.3, 0.44, 0.05), rail(), 0.008, 1))
    join("frame", parts)
    socket_box((0.0, -0.25, 0.0), (2.0, 0.25, 0.16))
    export("sport_frame", (3.4, -2.5, 1.4), (1.0, 0.0, 0.0), 50.0)


def sport_bumper() -> None:
    """The heavy bumper across the frame's end, in the paint: a deep beam,
    its ends plated, bolts through its face, a towing eye."""
    box("beam", (0.0, 0.0, 0.0), (0.14, 0.78, 0.18), paint(), 0.012, 2)
    for side in (-1.0, 1.0):
        box("end", (0.0, side * 0.4, 0.0), (0.16, 0.02, 0.2), paint(), 0.006, 1)
        for x in (-0.045, 0.045):
            for z in (-0.06, 0.06):
                cylinder("bolt", (x, side * 0.412, z), 0.011, 0.012, chrome(), "y", 6)
        for y in (0.12, 0.3):
            cylinder("stud", (0.072, side * y, 0.0), 0.016, 0.02, chrome(), "x", 6)
    box("lip", (0.0, 0.0, 0.094), (0.1, 0.6, 0.012), frame(), 0.0)
    join("bumper")
    socket_box((-0.07, -0.41, -0.09), (0.07, 0.41, 0.09))
    export("sport_bumper", (1.3, -1.0, 0.7), (0.0, 0.0, 0.0), 55.0)


def sport_rim(rear: bool) -> None:
    """A smooth spun rim 1 m across and 1 m wide (as tools/models/rims.py's),
    one closed body: from a small bolted hub a shallow cone out to the
    barrel, a rolled lip; the rear's deep."""
    hub_y = -0.02 if rear else 0.2
    foot_y = hub_y + (0.17 if rear else 0.06)
    lathe("rim", [(0.0, hub_y), (0.13, hub_y), (0.16, hub_y + 0.01), (0.4, foot_y),
                  (0.425, foot_y + 0.05), (0.435, 0.44), (0.445, 0.49), (0.47, 0.515), (0.5, 0.5),
                  (0.5, 0.44), (0.47, 0.4), (0.47, -0.4), (0.5, -0.44), (0.5, -0.5), (0.45, -0.5),
                  (0.43, foot_y - 0.08), (0.16, hub_y - 0.07), (0.0, hub_y - 0.07)], rim_paint(),
          56)
    cylinder("plate", (0.0, hub_y + 0.02, 0.0), 0.125, 0.04, paint(), "y", 28)
    cylinder("hub", (0.0, hub_y + 0.08, 0.0), 0.055, 0.12, iron(), "y", 18)
    count = 10 if rear else 6
    for i in range(count):
        a = 2.0 * math.pi * i / count
        cylinder("bolt", (0.095 * math.cos(a), hub_y + 0.05, 0.095 * math.sin(a)), 0.013, 0.04,
                 chrome(), "y", 6)
    if not rear:
        for i in range(8):
            a = 2.0 * math.pi * (i + 0.5) / 8
            cylinder("hole", (0.3 * math.cos(a), hub_y + 0.03, 0.3 * math.sin(a)), 0.03, 0.03,
                     frame(), "y", 14)
    join("rim")
    socket("socket_axle", (0.0, 0.0, 0.0))
    export("sport_rim_rear" if rear else "sport_rim_front", (0.6, 2.2, 0.5), (0.0, 0.0, 0.0))


# The tire the fenders are built over; the game scales them to the
# tractor's (TractorView.SPORT_FENDER_TIRE_*).
FENDER_TIRE_RADIUS_M = 0.8
FENDER_TIRE_WIDTH_M = 0.62


def sport_fender() -> None:
    """The right-hand rear fender, the axle at the origin: low over the
    tire from behind its top down to the platform ahead, over the tire's
    inner three quarters, its edge rolled; a wall on the inner side."""
    r = FENDER_TIRE_RADIUS_M + 0.07
    inner, outer = FENDER_TIRE_WIDTH_M / 2.0 + 0.03, -FENDER_TIRE_WIDTH_M * 0.27
    path = [(r * math.cos(math.radians(a)), r * math.sin(math.radians(a)))
            for a in [118.0 - 96.0 * i / 22 for i in range(23)]]
    # Its front end running straight down to the floor's height.
    rows, wall = [], []
    for i, (x, z) in enumerate(path):
        ux, uz = x / r, z / r
        # Narrower at its back end, a rounded corner.
        out = outer + 0.1 * max(0.0, 1.0 - i / 4.0) ** 2
        rows.append([(x - ux * drop, y, z - uz * drop) for y, drop in
                     ((out, 0.055), (out, 0.025), (out + 0.012, 0.007), (out + 0.035, 0.0),
                      (0.1, 0.0), (inner - 0.02, 0.0), (inner, 0.015))])
        low = max(0.3, 0.12 / max(uz, 0.05))
        wall.append([(x - ux * 0.015, inner, z - uz * 0.015),
                     (ux * low * 1.2, inner, max(0.14, uz * 0.42))])
    sheet("fender", rows, 0.014, paint())
    sheet("wall", wall, 0.014, paint(), smooth=False)
    tube("roll", [(x - (x / r) * 0.055, outer + 0.1 * max(0.0, 1.0 - i / 4.0) ** 2,
                   z - (z / r) * 0.055) for i, (x, z) in enumerate(path)], 0.011, paint(), 6)
    back = path[1]
    box("tail", (back[0] - 0.02, 0.08, back[1] + 0.02), (0.04, 0.12, 0.06), tail_lamp(), 0.012, 2)
    join("fender")
    socket("socket_axle", (0.0, 0.0, 0.0))
    export("sport_fender", (1.9, -2.4, 1.5), (0.1, 0.0, 0.5))


def sport_roll_bar() -> None:
    """The hoop behind the seat, 0.9 m wide and 1.27 m high from the floor,
    x = 0 its posts: leaning in at the shoulders, braced back to the
    fenders, a bar behind the driver's back. The head rest is a mesh of its
    own: the driver looking back does not see it (TractorView.SEAT_LAYER)."""
    r, half, top = 0.035, 0.415, 1.235
    hoop = [(0.0, -half, 0.0), (0.0, -half, 0.72), (0.0, -half + 0.12, top - 0.1)]
    hoop += arc((0.0, -half + 0.22, top - 0.1), 0.1, math.pi, math.pi / 2, 5)[1:]
    hoop += [(x, -y, z) for x, y, z in reversed(hoop)]
    tube("hoop", hoop, r, cage(), 12)
    for side in (-1.0, 1.0):
        tube("brace", [(0.0, side * (half - 0.02), 0.78), (-0.44, side * half, 0.06)], r * 0.75,
             cage(), 10)
        box("foot", (0.0, side * half, 0.01), (0.12, 0.1, 0.02), cage(), 0.004, 1)
        box("foot", (-0.44, side * half, 0.04), (0.1, 0.1, 0.02), cage(), 0.004, 1)
    tube("bar", [(0.0, -half, 0.66), (0.0, half, 0.66)], r * 0.8, cage(), 10)
    join("roll_bar")
    join("HeadRest", [
        box("pad", (0.03, 0.0, 0.98), (0.05, 0.26, 0.16), frame(), 0.02, 2),
        tube("pad_bar", [(0.0, -0.345, 0.98), (0.0, 0.345, 0.98)], r * 0.6, cage(), 8)])
    socket_box((-0.44, -0.45, 0.0), (0.0, 0.45, 1.27))
    export("sport_roll_bar", (2.4, -2.2, 1.9), (-0.15, 0.0, 0.62), 60.0)


def sport_cage() -> None:
    """A narrow cage round the seat, 0.72 m wide, 0.72 m long and 1.5 m high
    over its tubes, x = 0 its middle: two hoops with rounded shoulders, bars
    along the top and the sides, close behind the back, open ahead. The head
    rest is a mesh of its own, as the roll bar's."""
    r, half, long, top = 0.03, 0.33, 0.33, 1.47
    for x in (-long, long):
        # The front hoop's posts lean forward to their feet.
        foot = x + (0.12 if x > 0 else 0.0)
        hoop = [(foot, -half, 0.0 if x < 0 else 0.42), (x, -half, 0.9), (x, -half, top - 0.13)]
        hoop += arc((x, -half + 0.13, top - 0.13), 0.13, math.pi, math.pi / 2, 5)[1:]
        hoop += [(px, -y, z) for px, y, z in reversed(hoop)]
        tube("hoop", hoop, r, cage(), 10)
    for y in (-0.2, 0.0, 0.2):
        tube("top", [(-long, y, top), (long, y, top)], r * 0.85, cage(), 8)
    for side in (-1.0, 1.0):
        for z in (0.5, 0.8, 1.08):
            ahead = long + (0.1 if z < 0.6 else 0.02 if z < 0.9 else 0.0)
            tube("side", [(-long, side * half, z), (ahead, side * half, z)], r * 0.85, cage(), 8)
        tube("sill", [(-long, side * half, 0.03), (long * 0.4, side * half, 0.03),
                      (long + 0.12, side * half, 0.42)], r * 0.85, cage(), 8)
    for z in (0.45, 0.8):
        tube("back", [(-long, -half, z), (-long, half, z)], r * 0.85, cage(), 8)
    join("cage")
    join("HeadRest", [
        box("pad", (-long + 0.04, 0.0, 1.15), (0.05, 0.28, 0.16), frame(), 0.02, 2),
        tube("back", [(-long, -half, 1.15), (-long, half, 1.15)], r * 0.85, cage(), 8)])
    socket_box((-0.36, -0.36, 0.0), (0.36, 0.36, 1.5))
    export("sport_cage", (2.9, -2.9, 2.2), (0.0, 0.0, 0.72), 50.0)


def sport_stack() -> None:
    """A straight open pipe 1 m long and 0.11 m across, its foot at z = 0."""
    r = 0.055
    # lathe() turns about y; stood up after.
    pipe = lathe("pipe", [(r * 0.86, 0.35), (r * 0.86, 1.0), (r, 1.0), (r, 0.0)], stack(), 28)
    plug = lathe("inside", [(0.0, 0.7), (r * 0.9, 0.7)], frame(), 28)
    for part in (pipe, plug):
        part.rotation_euler = (math.pi / 2, 0.0, 0.0)
    join("stack")
    socket_box((-r, -r, 0.0), (r, r, 1.0))
    export("sport_stack", (1.5, -1.8, 1.7), (0.0, 0.0, 0.5), 45.0)


def main() -> None:
    for build in (sport_engine, sport_frame, sport_bumper, lambda: sport_rim(True),
                  lambda: sport_rim(False), sport_fender, sport_roll_bar, sport_cage, sport_stack):
        reset()
        build()


if __name__ == "__main__":
    main()
