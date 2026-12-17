"""Pro Stock bonnets, built in Blender (bpy), after the owner's photos of
real ones, no make's badges: a modern one (a tall body rounding down in a
big curve to a nose leaning back, the grille and lamps in it, vents in
the sides), a classic one (a flat sheet over the open engine, its visor
over a grille of chrome bars) and a square one (tall and square, a
grille with lamps in its upright face). Each is written as .blend and a
preview to art/models/, and .glb to app/godot/assets/models/.

Run from the repository root: python tools/models/bonnets.py

A bonnet is lofted (parts.loft): cross-sections along its length, from
the back (x = 0, at the dash) to the nose, an upright face closed by
rings shrinking down it; grilles, vents and lamps are its own faces in
their slots, by where they lie. Sizes in metres; x forward, y left, z up
from the bonnet's bottom (on the frame). Material slots by name, for the
game to paint: paint_main, grille, chrome, lamp, aluminium, stainless,
engine. Sockets: socket_back (the back, bottom middle), socket_stack
(where the stack comes through) and socket_nose.
"""
import math

from parts import (aluminium, box, chrome, cylinder, engine, export, grille, lamp, loft,
                   paint, reset, socket, sphere, stainless, tube)

STATIONS = 90
FACE_RINGS = 24
RING_POINTS = 96

PAINT, GRILLE, LAMP, CHROME = 0, 1, 2, 3


def spaced(length_m: float, count: int, bunch: float = 1.6) -> list:
    """Stations along the length, closer together at the nose, where the
    shape turns."""
    return [length_m * (1.0 - (1.0 - i / count) ** bunch) for i in range(count + 1)]


def upright_face(x_m: float, half_w: float, from_top: float, square: float) -> list:
    """Rings at x_m shrinking from from_top down to the bottom: an upright
    face made of strips, so the grille and lamps can be drawn on it."""
    out = []
    for i in range(1, FACE_RINGS + 1):
        share = 1.0 - i / FACE_RINGS
        out.append((x_m, half_w * (0.6 + 0.4 * share), 0.0, max(0.004, from_top * share), square))
    return out


# The modern bonnet [m]: its length, height at the back, width; how far
# its top falls to where the nose starts rounding, and the nose's curve:
# its length and the height it reaches down to, a superellipse quadrant
# (higher squarer) whose lower part is the face leaning back.
MODERN_LENGTH_M = 2.0
MODERN_HEIGHT_M = 0.9
MODERN_WIDTH_M = 0.96
MODERN_FALL_M = 0.05
MODERN_NOSE_M = 0.55
MODERN_NOSE_DOWN_TO_M = 0.1
MODERN_NOSE_CURVE = 2.3


def nose_at(station, length_m: float, y: float, z: float) -> tuple:
    """Where the nose's surface is at (y, z): the frontmost station whose
    cross-section reaches that high there, and how far the surface leans
    back from upright there [m, rad]."""
    def height(x: float) -> float:
        _, half_w, bottom, top, square = station(x)
        u = min(1.0, abs(y) / half_w)
        return (top + bottom) / 2.0 + (top - bottom) / 2.0 * (1.0 - u ** square) ** (1.0 / square)
    x, step = length_m, 0.002
    while x > 0.0 and height(x) < z:
        x -= step
    slope = (height(x - 0.02) - height(x)) / 0.02
    return x, math.atan(1.0 / max(slope, 1e-6))


def modern() -> float:
    length = MODERN_LENGTH_M

    def station(x: float) -> tuple:
        t = x / length
        half_w = MODERN_WIDTH_M / 2.0 * (1.0 - 0.04 * t)
        top = MODERN_HEIGHT_M - MODERN_FALL_M * t
        u = (x - (length - MODERN_NOSE_M)) / MODERN_NOSE_M
        if u > 0.0:
            top = MODERN_NOSE_DOWN_TO_M + (top - MODERN_NOSE_DOWN_TO_M) * (
                1.0 - u ** MODERN_NOSE_CURVE) ** (1.0 / MODERN_NOSE_CURVE)
            half_w *= 1.0 - 0.12 * u * u
        return (x, half_w, 0.0, top, 3.0 - 0.6 * t)

    stations = [station(x) for x in spaced(length, STATIONS)]
    stations += upright_face(length, stations[-1][1], stations[-1][3], 2.4)

    def region(x: float, y: float, z: float, n) -> int:
        # The nose: the grille across it, a dark chin under it.
        if n.x > 0.35 and (z < 0.6 and abs(y) < 0.38 or z < 0.14):
            return GRILLE
        return PAINT

    loft("bonnet", stations, [paint(), grille()], region, RING_POINTS)
    # The lamps: lenses set into the nose's top corners, facing forward and
    # up as the nose does there.
    for side in (-1.0, 1.0):
        x, tilt = nose_at(station, length, side * 0.3, 0.68)
        lens = sphere("lamp", (x, side * 0.3, 0.68), 0.06, lamp())
        lens.scale = (0.45, 1.8, 0.8)
        lens.rotation_euler = (0.0, -tilt, 0.0)
    # Louvres in each side panel, sloping back: a row behind the nose and
    # a shorter one further back.
    for side in (-1.0, 1.0):
        for x0, count in ((length - 1.05, 4), (length - 1.6, 2)):
            for i in range(count):
                x = x0 + i * 0.12
                half_w = station(x)[1]
                vent = box("vent", (x, side * half_w, 0.34), (0.05, 0.03, 0.2), grille(), 0.01)
                vent.rotation_euler = (0.0, math.radians(-14), 0.0)
    return length


# The classic bonnet [m]: a flat sheet over the open engine, coming down
# to the frame at the dash; its visor overhangs the grille block, which
# stands below its front on the frame, chrome bars across it.
CLASSIC_LENGTH_M = 2.05
CLASSIC_HEIGHT_M = 0.9
CLASSIC_SHEET_WIDTH_M = 0.78
CLASSIC_SHEET_DEPTH_M = 0.3
CLASSIC_COWL_M = 0.5
CLASSIC_GRILLE_FROM_M = 1.55
CLASSIC_GRILLE_WIDTH_M = 0.76
CLASSIC_BARS = 4


def classic() -> float:
    length = CLASSIC_LENGTH_M
    sheet_bottom = CLASSIC_HEIGHT_M - CLASSIC_SHEET_DEPTH_M

    def station(x: float) -> tuple:
        # Down to the frame at the dash, the sheet's sides rising off it
        # over the engine.
        rise = min(1.0, max(0.0, (x - 0.2) / (CLASSIC_COWL_M - 0.2)))
        bottom = sheet_bottom * (rise * rise * (3.0 - 2.0 * rise))
        top = CLASSIC_HEIGHT_M - 0.02 * x / length
        # The visor: its underside lifting over the last few centimetres.
        if x > length - 0.1:
            bottom = sheet_bottom + 0.06 * (x - (length - 0.1)) / 0.1
        return (x, CLASSIC_SHEET_WIDTH_M / 2.0, bottom, top, 9.0)

    stations = [station(x) for x in spaced(length, STATIONS, 1.2)]
    last = stations[-1]
    # Its upright front: a dark recess with a chrome strip across.
    for i in range(1, FACE_RINGS + 1):
        share = 1.0 - i / FACE_RINGS
        stations.append((length, last[1] * (0.7 + 0.3 * share), last[2] + (last[3] - last[2])
                         * 0.5 * (1.0 - share), last[2] + (last[3] - last[2]) * (0.5 + 0.5 * share),
                         9.0))

    def region(x: float, y: float, z: float, n) -> int:
        if n.x > 0.5 and x > length - 0.01:
            if abs(z - (sheet_bottom + 0.17)) < 0.025:
                return CHROME
            if abs(y) < CLASSIC_SHEET_WIDTH_M / 2.0 - 0.05:
                return GRILLE
        return PAINT

    loft("bonnet", stations, [paint(), grille(), lamp(), chrome()], region, RING_POINTS)
    # The grille block under the visor: dark behind, chrome bands across
    # its front and round its sides, dark gaps between.
    depth = length - 0.06 - CLASSIC_GRILLE_FROM_M
    middle = CLASSIC_GRILLE_FROM_M + depth / 2.0
    height = sheet_bottom + 0.02
    box("grille_back", (middle, 0.0, height / 2.0), (depth, CLASSIC_GRILLE_WIDTH_M - 0.04, height),
        grille(), 0.005)
    pitch = height / CLASSIC_BARS
    for i in range(CLASSIC_BARS):
        box(f"grille_band_{i}", (middle + 0.02, 0.0, pitch * (i + 0.55)),
            (depth + 0.04, CLASSIC_GRILLE_WIDTH_M, pitch * 0.62), chrome(), 0.015)
    # A stainless plate down each side behind the bands, to the engine.
    for side in (-1.0, 1.0):
        box("grille_side", (CLASSIC_GRILLE_FROM_M - 0.04,
                            side * (CLASSIC_GRILLE_WIDTH_M / 2.0 - 0.01), height / 2.0),
            (0.1, 0.012, height), stainless(), 0.003)
    classic_engine(CLASSIC_COWL_M - 0.05, CLASSIC_GRILLE_FROM_M, sheet_bottom)
    return length


def classic_engine(back_m: float, front_m: float, under_m: float) -> None:
    """The open V8 under the classic sheet: its block, chrome rocker
    covers in a V, an aluminium intake on top with injector stacks, and
    four chrome header pipes a side sweeping down and back."""
    length = front_m - back_m - 0.08
    middle = (back_m + front_m) / 2.0
    box("engine_block", (middle, 0.0, 0.18), (length, 0.46, 0.32), engine(), 0.02)
    box("oil_pan", (middle, 0.0, 0.03), (length * 0.8, 0.36, 0.06), engine(), 0.01)
    for side in (-1.0, 1.0):
        cover = box("rocker_cover", (middle, side * 0.16, 0.39), (length * 0.92, 0.13, 0.07),
                    chrome(), 0.02)
        cover.rotation_euler = (side * math.radians(-38), 0.0, 0.0)
        for i in range(4):
            x = back_m + 0.14 + i * (length - 0.12) / 4.0
            tube("header", [(x, side * 0.2, 0.3), (x, side * 0.31, 0.29),
                            (x - 0.03, side * 0.36, 0.2), (x - 0.1, side * 0.37, 0.09),
                            (back_m + 0.02, side * 0.37, 0.07)], 0.026, chrome())
    box("intake", (middle, 0.0, 0.47), (length * 0.85, 0.2, 0.08), aluminium(), 0.015)
    for i in range(8):
        x = back_m + 0.12 + (i // 2) * (length - 0.1) / 4.0
        cylinder("injector_stack", (x, (0.05 if i % 2 else -0.05), min(under_m - 0.05, 0.56)),
                 0.025, 0.1, chrome(), "z", 12)


# The square bonnet [m]: tall and square with rounded edges, its top
# falling a little to an upright face with its edge rounded, the grille
# and lamps in the face.
SQUARE_LENGTH_M = 1.95
SQUARE_HEIGHT_M = 0.9
SQUARE_WIDTH_M = 0.86
SQUARE_EDGE_M = 0.1


def square() -> float:
    length = SQUARE_LENGTH_M

    def station(x: float) -> tuple:
        top = SQUARE_HEIGHT_M - 0.04 * x / length
        into = x - (length - SQUARE_EDGE_M)
        if into > 0.0:
            top -= SQUARE_EDGE_M * (1.0 - math.sqrt(max(0.0, 1.0 - (into / SQUARE_EDGE_M) ** 2)))
        return (x, SQUARE_WIDTH_M / 2.0, 0.0, top, 7.0)

    stations = [station(x) for x in spaced(length, STATIONS)]
    stations += upright_face(length, stations[-1][1], stations[-1][3], 7.0)

    def region(x: float, y: float, z: float, n) -> int:
        ay = abs(y)
        if n.x > 0.6 and x > length - 0.01:
            if 0.6 < z < 0.7 and 0.2 < ay < 0.33:
                return LAMP
            if 0.1 < z < 0.74 and ay < 0.36:
                return GRILLE
        if abs(n.y) > 0.8 and length - 0.65 < x < length - 0.15 and 0.6 < z < 0.72:
            return GRILLE
        return PAINT

    loft("bonnet", stations, [paint(), grille(), lamp()], region, RING_POINTS)
    return length



def main() -> None:
    # The game's names: the eighties model's bonnet "classic", the low
    # one's "modern" (square), the modern one's "curved".
    builds = {"classic": classic, "modern": square, "curved": modern}
    for name, build in builds.items():
        reset()
        length = build()
        socket("socket_back", (0.0, 0.0, 0.0))
        socket("socket_stack", (length * 0.45, 0.0, 0.9))
        socket("socket_nose", (length, 0.0, 0.0))
        export(f"bonnet_{name}", (length + 1.9, -2.5, 1.5), (length * 0.5, 0.0, 0.4))


if __name__ == "__main__":
    main()
