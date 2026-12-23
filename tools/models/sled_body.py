"""The sled's body, built in Blender (bpy), after the owner's photos of
Dutch transfer sleds: the long beam the weight box rides on, chevrons along
it and a wedge-shaped belly down to the pan under it; the angular steel
cover over each side's tandem; the closed rear section with the engine's
louvres, lamps and steps; the engine's top before the cab; the push-down
cylinder; and the open weight box. Written as .blend and a preview to
art/models/, and .glb to app/godot/assets/models/.

Run from the repository root: python tools/models/sled_body.py

Sizes in metres, as they are on the sled: x ahead of its rear wheels, y
left, z up from the track (the weight box about its own middle, the engine
from the deck). Material slots by name, for the game to paint.
"""
import math

from parts import (aluminium, amber, band, box, chrome, cylinder, engine, export, frame, join,
                   nominal, paint, paint_dark, prism, reflector, reset, rubber, sled_paint,
                   socket_box, steel, tail_lamp, tube)

HALF_WIDTH_M = 1.275
# The body [m]: over the tandem from its back to where the beam gets deep,
# to its nose; its half width; the beam's underside, over the tires' tops,
# its deck.
BACK_M = -1.67
DEEP_FROM_M = 1.72
NOSE_M = 7.2
BODY_HALF_M = 0.85
BEAM_BOTTOM_M = 1.18
OVER_TIRES_M = 1.62
DECK_M = 1.7
# The belly [m]: down to here over the pan; narrower than the beam.
BELLY_BOTTOM_M = 0.2
BELLY_HALF_M = 0.76
# The rails' half gauge, top and width [m].
RAIL_Y_M = 0.6
RAIL_TOP_M = 1.72
# The tandem [m]: half the axles' distance, and the cover's inside
# clear of the tires, as a circle about each axle.
TANDEM_HALF_M = 0.8
AXLE_M = 0.75
COVER_RADIUS_M = 0.87
SHEET_M = 0.035
# The rear section [m].
REAR_M = -4.0
REAR_BOTTOM_M = 0.3
WALL_TOP_M = 2.57
# The weight box's half sizes and its walls' thickness [m].
BOX_HALF = (0.95, 1.18, 0.4)
WALL_M = 0.035
RIB_M = 0.03


def body() -> None:
    h = BODY_HALF_M
    prism("beam", [(BACK_M, OVER_TIRES_M), (1.3, OVER_TIRES_M), (DEEP_FROM_M, BEAM_BOTTOM_M),
                   (NOSE_M, BEAM_BOTTOM_M), (NOSE_M, DECK_M), (BACK_M, DECK_M)], -h, h, paint())
    # The belly: a wedge from the tandem down to the pan and up again
    # behind the transport wheels.
    prism("belly", [(2.05, BEAM_BOTTOM_M), (3.25, BELLY_BOTTOM_M), (5.05, BELLY_BOTTOM_M),
                    (6.1, BEAM_BOTTOM_M)], -BELLY_HALF_M, BELLY_HALF_M, band())
    for side in (-1.0, 1.0):
        y = side * h
        # The beam's flanges and the chevrons on its side, pointing ahead.
        for z in (BEAM_BOTTOM_M + 0.02, DECK_M - 0.03):
            box("flange", ((DEEP_FROM_M + NOSE_M) / 2.0, side * (h + 0.012), z),
                (NOSE_M - DEEP_FROM_M, 0.024, 0.04), paint_dark(), 0.0)
        low, high = BEAM_BOTTOM_M + 0.05, DECK_M - 0.06
        mid = (low + high) / 2.0
        for i in range(6):
            x = 2.35 + 0.62 * i
            prism("chevron", [(x, low), (x + 0.27, low), (x + 0.5, mid), (x + 0.27, high),
                              (x, high), (x + 0.23, mid)], min(y, y + side * 0.004),
                  max(y, y + side * 0.004), frame() if i % 2 else paint_dark())
        # The belly's seams and a hatch with its bolts.
        b = side * BELLY_HALF_M
        for x in (3.25, 4.15, 5.05):
            box("seam", (x, b, 0.69), (0.035, 0.016, 0.94), paint_dark(), 0.0)
        box("hatch", (4.6, b, 0.72), (0.6, 0.02, 0.5), steel(), 0.008, 1)
        for x in (4.36, 4.84):
            for z in (0.52, 0.92):
                cylinder("bolt", (x, side * (BELLY_HALF_M + 0.014), z), 0.018, 0.014, chrome(), "y",
                         6)
        # Hydraulic lines along under the beam to the front.
        for k in range(2):
            z = BEAM_BOTTOM_M - 0.03 - 0.045 * k
            tube("line", [(1.95, side * 0.8, z), (6.7, side * 0.8, z), (6.95, side * 0.7, z - 0.12),
                          (7.1, side * 0.5, z - 0.12)], 0.014, rubber(), 8)
        # The rails the box rides on.
        box("rail", ((BACK_M + NOSE_M - 0.1) / 2.0, side * RAIL_Y_M, RAIL_TOP_M - 0.03),
            (NOSE_M - 0.1 - BACK_M, 0.14, 0.06), steel(), 0.0)
        # The nose's bumpers.
        cylinder("bumper", (NOSE_M + 0.03, side * 0.6, 1.44), 0.1, 0.08, rubber(), "x", 16)
    # The chain that draws the box, between the rails, the box's stop and
    # the drum's housing at the nose.
    box("chain", ((BACK_M + 6.6) / 2.0, 0.0, DECK_M + 0.012), (6.6 - BACK_M, 0.1, 0.024), frame(),
        0.0)
    box("stop", (6.62, 0.0, DECK_M + 0.09), (0.1, 1.4, 0.18), paint_dark(), 0.015, 1)
    prism("drum", [(6.72, DECK_M), (NOSE_M - 0.04, DECK_M), (NOSE_M - 0.04, DECK_M + 0.12),
                   (NOSE_M - 0.14, DECK_M + 0.26), (6.72, DECK_M + 0.26)], -0.5, 0.5, frame())
    box("nose", (NOSE_M + 0.005, 0.0, 1.44), (0.02, 1.5, 0.4), paint_dark(), 0.0)
    nominal(BACK_M, NOSE_M, BODY_HALF_M, BELLY_BOTTOM_M, DECK_M)


def cover() -> None:
    """The left tandem's cover, open below: flat over both axles, cut at
    45 degrees round the tires, down in front and behind."""
    out = COVER_RADIUS_M + SHEET_M

    def half(radius: float) -> list:
        c = radius * math.tan(math.pi / 8.0)
        return [(TANDEM_HALF_M + radius, 0.62), (TANDEM_HALF_M + radius, AXLE_M + c),
                (TANDEM_HALF_M + c, AXLE_M + radius)]

    inner_y, outer_y = BODY_HALF_M - 0.04, HALF_WIDTH_M - 0.008
    outside = half(out) + [(-x, z) for x, z in reversed(half(out))]
    inside = half(COVER_RADIUS_M) + [(-x, z) for x, z in reversed(half(COVER_RADIUS_M))]
    for i in range(len(outside) - 1):
        prism("sheet", [outside[i], outside[i + 1], inside[i + 1], inside[i]], inner_y, outer_y - 0.006,
              paint())
    # The edge beam round its outside, the lamps along its top.
    deep = half(COVER_RADIUS_M - 0.06) + [(-x, z) for x, z in reversed(half(COVER_RADIUS_M - 0.06))]
    for i in range(len(outside) - 1):
        prism("edge", [outside[i], outside[i + 1], deep[i + 1], deep[i]], outer_y - 0.03, outer_y,
              paint_dark())
    for x in (-0.9, -0.3, 0.3, 0.9):
        cylinder("lamp", (x, outer_y + 0.002, AXLE_M + COVER_RADIUS_M - 0.012), 0.03, 0.01, amber(),
                 "y", 12)
    # A box filling the front corner, its plate bolted on, as on the real
    # one; and a mud flap behind.
    front = TANDEM_HALF_M + out
    box("plate", (front + 0.006, (inner_y + outer_y) / 2.0, 0.87), (0.012, 0.36, 0.42), steel(), 0.0)
    for y in (inner_y + 0.08, outer_y - 0.08):
        for z in (0.7, 0.87, 1.04):
            cylinder("bolt", (front + 0.016, y, z), 0.016, 0.014, chrome(), "x", 6)
    box("flap", (-front + 0.02, (inner_y + outer_y) / 2.0, 0.46), (0.015, 0.4, 0.34), rubber(), 0.0)
    # Tread plate along its top to walk on.
    for i in range(9):
        box("tread", (-1.0 + 0.25 * i, (inner_y + outer_y) / 2.0, AXLE_M + out + 0.003),
            (0.03, 0.34, 0.006), steel(), 0.0)
    socket_box((-front, inner_y, 0.62), (front, HALF_WIDTH_M, AXLE_M + out))


def rear() -> None:
    w = HALF_WIDTH_M - 0.016
    front = BACK_M
    # The closed lower part, its back corner cut up, and the walls round
    # the weight box over it, open ahead.
    prism("shell", [(REAR_M + 0.3, REAR_BOTTOM_M), (front, REAR_BOTTOM_M), (front, DECK_M),
                    (REAR_M, DECK_M), (REAR_M, 0.6)], -w, w, paint())
    for side in (-1.0, 1.0):
        y = side * w
        # The wall's front corner leans back up to its top.
        prism("wall", [(REAR_M, DECK_M), (front, DECK_M), (front, 2.2), (front - 0.35, WALL_TOP_M),
                       (REAR_M, WALL_TOP_M)], min(y, y - side * 0.04), max(y, y - side * 0.04),
              paint())
        sheet = (min(y, y + side * 0.006), max(y, y + side * 0.006))
        # A light panel in an aluminium frame on the wall, a chevron on it.
        x0, x1, z0, z1 = REAR_M + 0.12, front - 0.45, 1.5, 2.46
        prism("panel", [(x0, z0), (x1, z0), (x1, z1), (x0, z1)], *sheet, band())
        for x in (x0, x1):
            box("trim", (x, side * (w + 0.004), (z0 + z1) / 2.0), (0.03, 0.012, z1 - z0 + 0.03),
                aluminium(), 0.0)
        for z in (z0, z1):
            box("trim", ((x0 + x1) / 2.0, side * (w + 0.004), z), (x1 - x0, 0.012, 0.03),
                aluminium(), 0.0)
        mark = (min(y, y + side * 0.009), max(y, y + side * 0.009))
        for i, slot in enumerate((paint(), frame(), paint())):
            x = x0 + 0.22 + 0.42 * i
            prism("chevron", [(x, z0 + 0.1), (x + 0.24, z0 + 0.1), (x + 0.6, (z0 + z1) / 2.0),
                              (x + 0.24, z1 - 0.1), (x, z1 - 0.1), (x + 0.36, (z0 + z1) / 2.0)],
                  *mark, slot)
        # The engine's louvres below, and a locker's door beside them.
        box("grille", (-2.35, side * (w + 0.001), 0.98), (1.0, 0.01, 0.62), frame(), 0.0)
        for i in range(7):
            slat = box("slat", (-2.35, side * (w + 0.003), 0.73 + 0.085 * i), (0.96, 0.012, 0.05),
                       paint_dark(), 0.0)
            slat.rotation_euler = (side * 0.25, 0.0, 0.0)
        box("door", (-3.4, side * (w + 0.002), 1.0), (0.8, 0.012, 0.66), paint_dark(), 0.0)
        box("handle", (-3.12, side * (w + 0.007), 1.0), (0.12, 0.008, 0.03), chrome(), 0.0)
        # Lamps and reflector along its foot, as along the pan.
        for i in range(4):
            x = REAR_M + 0.5 + 0.56 * i
            cylinder("lamp", (x, side * (w + 0.004), 0.42), 0.034, 0.012, amber(), "y", 12)
            if i < 3:
                box("strip", (x + 0.28, side * (w + 0.002), 0.42), (0.42, 0.006, 0.05),
                    reflector(), 0.0)
        # The tail lamps, the plate of stripes and the steps at the back.
        for k, slot in enumerate((tail_lamp(), tail_lamp(), amber())):
            cylinder("tail", (REAR_M - 0.004, side * (1.12 - 0.15 * k), 0.75), 0.055, 0.02, slot,
                     "x", 14)
        for k in range(4):
            s = side * (0.35 + 0.16 * k)
            prism("stripe", [(s, 1.2), (s + side * 0.08, 1.2), (s + side * 0.2, 1.42),
                             (s + side * 0.12, 1.42)], REAR_M - 0.006, REAR_M, reflector(), "x")
        box("rail", ((REAR_M + front) / 2.0, side * RAIL_Y_M, RAIL_TOP_M - 0.03),
            (front - REAR_M, 0.14, 0.06), steel(), 0.0)
    box("back", (REAR_M + 0.02, 0.0, (DECK_M + WALL_TOP_M) / 2.0),
        (0.04, 2.0 * w - 0.08, WALL_TOP_M - DECK_M), paint(), 0.0)
    # The deck the cab stands on, over the walls, and tread along its edges.
    box("cab_deck", (REAR_M + 0.78, 0.0, WALL_TOP_M + 0.01), (1.56, 2.0 * w, 0.03), paint_dark(), 0.0)
    for i in range(6):
        for side in (-1.0, 1.0):
            box("tread", (REAR_M + 0.15 + 0.25 * i, side * 1.15, WALL_TOP_M + 0.028),
                (0.03, 0.16, 0.006), steel(), 0.0)
    # The radiator's grille across the back, and the ladder to the cab.
    box("radiator", (REAR_M - 0.002, 0.35, 2.1), (0.012, 1.3, 0.62), frame(), 0.0)
    for i in range(8):
        box("bar", (REAR_M - 0.008, 0.35, 1.84 + 0.075 * i), (0.014, 1.26, 0.02), aluminium(), 0.0)
    for y in (-1.05, -0.65):
        box("ladder", (REAR_M - 0.03, y, 1.6), (0.03, 0.035, 1.9), steel(), 0.0)
    for i in range(6):
        box("rung", (REAR_M - 0.03, -0.85, 0.75 + 0.33 * i), (0.035, 0.4, 0.03), steel(), 0.0)
    box("bumper", (REAR_M + 0.12, 0.0, 0.48), (0.1, 2.3, 0.14), steel(), 0.01, 1)
    nominal(REAR_M, front, HALF_WIDTH_M, REAR_BOTTOM_M, WALL_TOP_M)


def motor() -> None:
    """The engine's top on the deck before the cab: a dark block between
    ribs, the polished air intake standing on it."""
    box("block", (0.35, 0.0, 0.13), (0.7, 1.5, 0.26), engine(), 0.02, 1)
    for i in range(6):
        box("rib", (0.35, -0.65 + 0.26 * i, 0.275), (0.62, 0.05, 0.03), frame(), 0.0)
    prism("intake", [(-0.24, 0.26), (0.24, 0.26), (0.24, 0.55), (0.15, 0.68), (-0.15, 0.68),
                     (-0.24, 0.55)], 0.15, 0.55, aluminium(), "x")
    for y in (-0.5, 0.5):
        tube("pipe", [(0.62, y, 0.2), (0.62, y, 0.42), (0.5, y * 0.8, 0.48), (0.4, y * 0.5, 0.48)],
             0.045, rubber(), 10)
    nominal(0.0, 0.7, 0.75, 0.0, 0.3)


def ram() -> None:
    """A push-down cylinder on the body's side, its rod's end below; the
    rod is the game's, on the pan."""
    cylinder("barrel", (0.0, 0.0, 0.42), 0.075, 0.84, band(), "z", 16)
    for z in (0.02, 0.82):
        cylinder("collar", (0.0, 0.0, z), 0.09, 0.06, frame(), "z", 16)
    tube("hose", [(0.09, 0.0, 0.1), (0.13, 0.0, 0.2), (0.12, -0.05, 0.7), (0.05, -0.13, 0.8)], 0.015,
         rubber(), 8)
    for z in (0.5, 0.76):
        box("bracket", (0.0, -0.1, z), (0.16, 0.16, 0.05), paint_dark(), 0.01, 1)
    nominal(-0.09, 0.09, 0.09, 0.0, 0.84)


def weight_box() -> None:
    x, y, z = BOX_HALF
    box("floor", (0.0, 0.0, -z + 0.04), (2.0 * x, 2.0 * (y - RIB_M), 0.08), paint_dark(), 0.0)
    for side in (-1.0, 1.0):
        box("side", (0.0, side * (y - RIB_M - WALL_M / 2.0), 0.01),
            (2.0 * x - 0.01, WALL_M, 2.0 * z - 0.05),
            paint(), 0.0)
        box("end", (side * (x - 0.01 - WALL_M / 2.0), 0.0, 0.01),
            (WALL_M, 2.0 * (y - RIB_M) - 0.01, 2.0 * z - 0.05),
            paint(), 0.0)
        for i in range(5):
            at = -x + 0.05 + i * (2.0 * x - 0.1) / 4.0
            box("rib", (at, side * (y - RIB_M / 2.0), 0.0), (0.07, RIB_M, 2.0 * z - 0.06),
                paint_dark(), 0.0)
        # The rim round its top, over the walls, and its lifting eyes.
        box("rim", (0.0, side * (y - 0.035), z - 0.02), (2.0 * x, 0.07, 0.04), paint_dark(), 0.008,
            1)
        box("rim", (side * (x - 0.02), 0.0, z - 0.02), (0.04, 2.0 * y - 0.14, 0.04), paint_dark(),
            0.0)
        for at in (-0.75, 0.75):
            cylinder("eye", (at, side * (y - 0.035), z + 0.02), 0.045, 0.03, steel(), "y", 12)
            # The rollers under it, on the rails.
            cylinder("roller", (at, side * RAIL_Y_M, -z - 0.055), 0.055, 0.12, steel(), "y", 14)
    nominal(-x, x, y, -z, z)


def main() -> None:
    for name, build, camera, aim in (
            ("sled_body", body, (11.5, 6.5, 3.4), (3.4, 0.0, 0.9)),
            ("sled_cover", cover, (3.6, 4.2, 2.6), (0.0, 1.0, 1.0)),
            ("sled_rear", rear, (-8.2, 5.0, 3.0), (-2.8, 0.0, 1.4)),
            ("sled_engine", motor, (2.6, 1.8, 1.6), (0.3, 0.0, 0.25)),
            ("sled_ram", ram, (1.6, 1.3, 1.0), (0.0, 0.0, 0.42)),
            ("sled_box", weight_box, (3.6, 3.2, 2.2), (0.0, 0.0, -0.05))):
        reset()
        sled_paint()
        build()
        join(name)
        export(name, camera, aim)


if __name__ == "__main__":
    main()
